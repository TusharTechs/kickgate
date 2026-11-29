/* Kickgate Console — live stations (kgwebd), recorded incidents (data.js), evidence.
 * One renderer draws a station from a view model; live data and recorded runs both
 * produce view models. No dependencies, no build step; opens from file://.
 * SPDX-License-Identifier: Apache-2.0 */
(function () {
  'use strict';
  const D = window.KICKGATE_REPLAY || null;
  const $ = (s, r) => (r || document).querySelector(s);
  const $$ = (s, r) => Array.from((r || document).querySelectorAll(s));
  const esc = s => String(s == null ? '' : s).replace(/[&<>"']/g, c => ({ '&': '&amp;', '<': '&lt;', '>': '&gt;', '"': '&quot;', "'": '&#39;' }[c]));
  const list = a => !a || !a.length ? '' : a.length === 1 ? a[0] : a.slice(0, -1).join(', ') + ' and ' + a[a.length - 1];
  const short = s => String(s || '').split(/[:(]/)[0].trim();
  const store = {
    get(k, d) { try { const v = localStorage.getItem(k); return v == null ? d : JSON.parse(v); } catch (e) { return d; } },
    set(k, v) { try { localStorage.setItem(k, JSON.stringify(v)); } catch (e) { /* private mode */ } },
  };
  const reduceMotion = () => window.matchMedia && matchMedia('(prefers-reduced-motion: reduce)').matches;

  /* ------------------------------------------------------------ icons */
  const P = {
    ok: '<path d="M5 12.5l4.2 4.2L19 7"/>',
    warn: '<path d="M12 4l9 16H3z"/><path d="M12 10v4M12 17.5v.01"/>',
    bad: '<path d="M12 3v6M5.6 7.6a8 8 0 1 0 12.8 0"/>',
    info: '<circle cx="12" cy="12" r="8.5"/><path d="M12 11v5M12 8v.01"/>',
    scn: '<path d="M6 4h12M6 20h12M8 4c0 5 8 5 8 8s-8 3-8 8"/>',
    gate: '<path d="M4 20V5M20 20V5M4 9h16"/>',
    cpu: '<rect x="6" y="6" width="12" height="12" rx="2"/><path d="M9 2v4M15 2v4M9 18v4M15 18v4M2 9h4M2 15h4M18 9h4M18 15h4"/>',
    down: '<path d="M12 4v15M6 13l6 6 6-6"/>',
    dot: '<circle cx="12" cy="12" r="4"/>',
    loop: '<path d="M20 12a8 8 0 1 1-2.3-5.6M20 4v5h-5"/>',
    pause: '<path d="M9 5v14M15 5v14"/>',
    chip: '<rect x="4" y="7" width="16" height="10" rx="2"/><path d="M8 7V4M16 7V4M8 20v-3M16 20v-3"/>',
  };
  const svg = (name, cls) => `<svg class="${cls || 'ic'}" viewBox="0 0 24 24" aria-hidden="true">${P[name] || P.dot}</svg>`;

  /* ------------------------------------------------------------ theme */
  const root = document.documentElement;
  const savedTheme = store.get('kg.theme', null);
  if (savedTheme) root.setAttribute('data-theme', savedTheme);
  $('#theme').addEventListener('click', () => {
    const dark = root.getAttribute('data-theme') ? root.getAttribute('data-theme') === 'dark'
      : !(window.matchMedia && matchMedia('(prefers-color-scheme: light)').matches);
    const next = dark ? 'light' : 'dark';
    root.setAttribute('data-theme', next);
    store.set('kg.theme', next);
  });

  /* ------------------------------------------------------------ narration
   * kickgated history records and guest markers in plain English (as kgctl why). */
  function say(h) {
    const c = h.culprit;
    switch (h.event) {
      case 'boot': return h.previous_reset === 'watchdog'
        ? ['info', 'kickgated started after a watchdog reset and read the saved reason' + (h.previous_cause && h.previous_cause.stalled ? `: ${list(h.previous_cause.stalled)} had stopped doing work.` : '.') + (h.degraded ? ' Degraded mode: no more resets.' : '')]
        : ['info', 'kickgated started; the previous reset was not the watchdog.'];
      case 'simultaneous-stall':
        if (h.action === 'stopped' && c) return ['warn', `${list(h.stalled)} stalled again: ${c.name} (pid ${c.pid}) had raised its priority after being lowered, so Kickgate paused it (SIGSTOP).`];
        if (h.action === 'demoted' && c && c.via_server) return ['warn', `${list(h.stalled)} stopped doing work at the same time. The server ${c.via_server.name} was taking the CPU for ${c.name} (pid ${c.pid}, priority ${c.priority}); Kickgate lowered the client to ${c.demoted_to}, not the server.`];
        if (h.action === 'demoted' && c) return ['warn', `${list(h.stalled)} stopped doing work at the same time. ${c.name} (pid ${c.pid}) was taking the CPU at priority ${c.priority}; Kickgate lowered it to priority ${c.demoted_to}.`];
        return ['warn', `${list(h.stalled)} stopped doing work at the same time. Nothing above them was using the CPU, so Kickgate went on to restart them.`];
      case 'simultaneous-stall-cleared': return ['ok', `${list(h.services)} are doing work again.`];
      case 'restart-service': return ['warn', `${h.service} had stopped doing work; Kickgate restarted it (attempt ${h.attempt}).`];
      case 'restart-group': return ['warn', `${h.service} still was not doing work; Kickgate restarted its group (${h.group}).`];
      case 'recovered': return ['ok', `${h.service} is doing work again.`];
      case 'stop-kicking': return ['bad', `${list(h.stalled || [h.service])} still did no work after the restarts. Kickgate saved the reason and stopped kicking the hardware watchdog.`];
      case 'watchdog-driver-unreachable': return ['warn', 'The watchdog driver stopped answering; Kickgate keeps trying to reach it.'];
      case 'watchdog-driver-reconnected': return ['ok', h.adopted_running_timer ? 'The watchdog driver was restarted by slm and adopted the running hardware timer; kicking continued.' : 'The watchdog driver is answering again; kicks resumed.'];
      case 'cause-recorded': return ['warn', 'Kickgate saved the reason before the hardware timer could expire.'];
      case 'daemon-restart': return ['info', 'kickgated itself was restarted; supervision continued.'];
      case 'stable': return ['ok', 'The station ran healthy long enough after the resets: the reset loop is over.'];
      case 'register-refused': return ['warn', `Refused a registration as "${h.service}": that name is not in the configuration.`];
      default: return null;
    }
  }

  /* ------------------------------------------------------------ view models */
  const RUNG = { healthy: 0, 'service-restart': 1, 'group-restart': 2, 'hardware-reset': 3 };
  /* plain names for the campaigns' arm and fault codes */
  const ARM_NAME = { A: 'Conventional kicker (low priority)', A40: 'Conventional watchdog kicker', B: 'Kickgate', B0: 'Kickgate without the culprit scan',
    C1: 'Kickgate, heartbeat only', C2: 'Kickgate below the services', S: 'Kickgate with the security policy' };
  const FAULT_NAME = { H: 'Healthy (no fault)', F1: 'A service crashes', F2: 'One service livelocks', F3: 'Runaway job (30 s)',
    F3p: 'Runaway job that never stops', F4: 'Watchdog driver killed', F5: 'One service wedges', F6: 'Two services wedge, no hog',
    F7: 'Three-thread runaway job', F8: 'Server hogging for a client', F9: 'Job that re-raises its priority', F10: 'Busy but fair job (control)',
    F11: 'Fault that survives reboots' };
  const ARM_DESC = { A: 'hbkick at priority 10: kicks the watchdog while its own thread runs',
    A40: 'hbkick at priority 40, the same as Kickgate: kicks the watchdog while its own thread runs',
    B: 'Lowers the CPU hog before restarting anything', B0: 'The same supervisor with the culprit scan switched off: restarts, then resets',
    C1: 'Kickgate trusting heartbeats instead of work counters', C2: 'Kickgate running below the services (priority 9)',
    S: 'Kickgate on an image that enforces the QNX security policy' };
  const armName = (c, a) => ARM_NAME[a] || short(c.arms[a]) || a;
  const armDesc = (c, a) => ARM_DESC[a] || c.arms[a].replace(/^[^:]*:\s*/, '');
  const faultName = (c, f) => FAULT_NAME[f] || short(c.faults[f]) || f;
  const SVC_PRIO = { sampler: 12, uplink: 11, writer: 10 };

  function headline(vm) {
    if (vm.offline) return { tone: 'bad', icon: 'bad', title: 'Station not reachable', sub: vm.offline };
    const stalled = vm.services.filter(s => s.state === 'stalled' || s.state === 'reset').map(s => s.name);
    const restarting = vm.services.filter(s => s.state === 'restarting').map(s => s.name);
    const conv = vm.supervisor && vm.supervisor.conventional;
    if (vm.resetting) return { tone: 'bad', icon: 'loop', title: 'Hardware watchdog reset', sub: `The machine is restarting (boot ${vm.boot}).` };
    if (!vm.kicking) return { tone: 'bad', icon: 'bad', title: 'Watchdog no longer kicked: reset coming', sub: `${list(stalled) || 'Services'} did not recover after restarts. The reason is saved first.` };
    if (stalled.length && conv) return { tone: 'bad', icon: 'warn', title: `${list(stalled)} not working, and the watchdog is still kicked`, sub: 'The conventional kicker only knows its own thread is alive. Nothing will recover this station.' };
    if (vm.degraded) return { tone: 'warn', icon: 'warn', title: 'Degraded mode: keeping the station up', sub: 'Watchdog resets in a row reached the limit. Healthy services keep running; only the failing one is retried.' };
    if (stalled.length && vm.culprit && vm.culprit.demoted) return { tone: 'info', icon: 'down', title: `${vm.culprit.name} lowered: services resuming`, sub: 'Nothing was restarted.' };
    if (stalled.length) return { tone: 'warn', icon: 'warn', title: `${list(stalled)} not doing work`, sub: vm.supervisor ? 'Kickgate is acting.' : '' };
    if (restarting.length) return { tone: 'warn', icon: 'loop', title: `Restarting ${list(restarting)}`, sub: 'The services made no progress; Kickgate restarts them through slm.' };
    if (vm.services.some(s => s.state === 'unknown')) return { tone: 'info', icon: 'info', title: 'Waiting for the services to report', sub: '' };
    if (vm.culprit && vm.culprit.demoted) return { tone: 'ok', icon: 'ok', title: 'All services working: the CPU hog is contained', sub: `${vm.culprit.name} runs at priority ${vm.culprit.prio}, below everything that matters.` };
    return { tone: 'ok', icon: 'ok', title: 'All services working', sub: vm.supervisor && !conv ? 'The hardware watchdog is kicked only on proof of progress.' : 'The watchdog is being kicked.' };
  }

  function entitiesOf(vm) {
    const e = [];
    (vm.others || []).forEach(o => e.push({ id: 'o-' + o.name, kind: 'other', label: o.name, prio: o.prio, icon: 'chip', note: o.note }));
    if (vm.supervisor) e.push({ id: 'sup', kind: 'sup', label: vm.supervisor.name, prio: vm.supervisor.prio, icon: 'gate', note: vm.supervisor.conventional ? 'conventional kicker' : 'supervisor' });
    vm.services.forEach(s => e.push({ id: 's-' + s.name, kind: 'svc', label: s.name, prio: s.prio, icon: null, state: s.state, rung: s.rung }));
    if (vm.culprit) e.push({ id: 'cul', kind: 'cul', label: vm.culprit.name, prio: vm.culprit.prio, icon: vm.culprit.demoted ? 'down' : 'cpu', demoted: vm.culprit.demoted });
    return e.filter(x => typeof x.prio === 'number');
  }

  /* ------------------------------------------------------------ priority map
   * A ranked ladder: one row per distinct QNX priority, highest (runs first) at the
   * top. Rows are keyed, so when a thread's priority changes it slides to its new row
   * and the others close up around it. */
  function priorityMap(el, vm) {
    if (!el._chips) {
      el._chips = new Map(); el._labels = new Map();
      el.setAttribute('role', 'list');
      el.setAttribute('aria-label', 'Processes by QNX priority; higher rows run first');
      el.insertAdjacentHTML('beforeend', '<div class="zone" aria-hidden="true"></div><span class="axis axis-top" aria-hidden="true">runs first</span><span class="axis" aria-hidden="true">runs last</span><div class="flash"></div>');
      el._zone = $('.zone', el); el._flash = $('.flash', el);
    }
    const ents = entitiesOf(vm).sort((a, b) => b.prio - a.prio || a.label.localeCompare(b.label));
    const prios = [...new Set(ents.map(e => e.prio))];
    const top = 26, bot = 26, rowH = 38, ch = 30;
    el.style.height = Math.max(200, top + bot + prios.length * rowH) + 'px';
    const yOf = p => top + prios.indexOf(p) * rowH + (rowH - ch) / 2;
    /* row labels (priority numbers) */
    const seenL = new Set();
    prios.forEach(p => {
      let l = el._labels.get(p);
      if (!l) { l = document.createElement('span'); l.className = 'rowp enter'; l.textContent = p; el.appendChild(l); el._labels.set(p, l); requestAnimationFrame(() => requestAnimationFrame(() => l.classList.remove('enter'))); }
      l.style.transform = `translateY(${yOf(p) + 7}px)`;
      seenL.add(p);
    });
    for (const [p, l] of el._labels) if (!seenL.has(p)) { l.classList.add('enter'); el._labels.delete(p); setTimeout(() => l.remove(), 450); }
    /* starvation zone: from an active culprit down to the highest service */
    const svcTop = Math.max(-1, ...vm.services.map(x => (typeof x.prio === 'number' ? x.prio : -1)));
    if (vm.culprit && !vm.culprit.demoted && svcTop >= 0 && vm.culprit.prio > svcTop) {
      const z0 = yOf(vm.culprit.prio) + ch / 2, z1 = yOf(svcTop) + ch / 2;
      el._zone.style.top = z0 + 'px'; el._zone.style.height = Math.max(0, z1 - z0 + ch / 2) + 'px'; el._zone.classList.add('on');
    } else el._zone.classList.remove('on');
    const seen = new Set(), rowX = {};
    ents.forEach(e => {
      seen.add(e.id);
      let c = el._chips.get(e.id);
      const fresh = !c;
      if (fresh) { c = document.createElement('div'); c.setAttribute('role', 'listitem'); el.appendChild(c); el._chips.set(e.id, c); }
      const stateWord = e.kind === 'svc' ? ({ ok: 'working', stalled: 'not doing work', restarting: 'restarting', reset: 'stopped', unknown: 'not yet reported' }[e.state] || '') : '';
      c.className = `chip ${e.kind}` + (e.kind === 'svc' ? ' ' + e.state : '') +
        (e.kind === 'cul' ? (e.demoted ? ' demoted' : (reduceMotion() ? '' : ' hot')) : '') + (fresh ? ' enter' : '');
      const label = `${e.label}, priority ${e.prio}` + (stateWord ? `, ${stateWord}` : '') +
        (e.kind === 'cul' ? (e.demoted ? ', lowered by Kickgate' : ', taking the CPU') : '') + (e.note ? `, ${e.note}` : '');
      c.setAttribute('aria-label', label); c.title = label;
      c.innerHTML = (e.icon ? svg(e.icon) : '') + `<span>${esc(e.label)}</span>` + (e.kind === 'svc' ? '<span class="flow" aria-hidden="true"></span>' : '') +
        (e.note && e.kind !== 'other' ? `<span class="note">${esc(e.note)}</span>` : '');
      const x = 44 + (rowX[e.prio] || 0);
      rowX[e.prio] = (rowX[e.prio] || 0) + (c.offsetWidth || 120) + 8;
      const yy = yOf(e.prio), prevY = c._y;
      c.style.transform = `translate(${x}px, ${yy}px)`;
      c._y = yy;
      if (e.kind === 'cul' && prevY != null && yy - prevY > rowH && !reduceMotion()) {
        const tr = document.createElement('div');
        tr.className = 'trail';
        tr.style.left = (x + 14) + 'px'; tr.style.top = (prevY + ch) + 'px'; tr.style.height = (yy - prevY - ch) + 'px';
        el.appendChild(tr);
        requestAnimationFrame(() => tr.classList.add('show'));
        setTimeout(() => { tr.classList.remove('show'); setTimeout(() => tr.remove(), 500); }, 1100);
      }
      if (fresh) requestAnimationFrame(() => requestAnimationFrame(() => c.classList.remove('enter')));
    });
    for (const [id, c] of el._chips) if (!seen.has(id)) { c.classList.add('enter'); el._chips.delete(id); setTimeout(() => c.remove(), 450); }
    if (vm.resetFlash && !reduceMotion()) { el._flash.classList.remove('go'); void el._flash.offsetWidth; el._flash.classList.add('go'); }
  }

  /* ------------------------------------------------------------ station panel */
  function watchdogStrip(vm) {
    const open = vm.kicking && !vm.offline;
    const who = vm.supervisor ? (vm.supervisor.conventional ? 'the conventional kicker' : 'Kickgate') : '—';
    return `<div class="wd ${open ? 'open' : 'closed'}">
      <svg class="gate" viewBox="0 0 34 34" aria-hidden="true"><rect class="post" x="6" y="6" width="5" height="24" rx="2"/><rect class="post" x="26" y="6" width="5" height="24" rx="2"/><line class="bar" x1="9" y1="17" x2="28" y2="17"/></svg>
      <div class="txt"><b>${open ? 'Hardware watchdog kicked' : vm.offline ? 'No contact' : 'Hardware watchdog not kicked'}</b>
      <span class="small muted">${open ? `by ${who}` + (vm.supervisor && !vm.supervisor.conventional ? (vm.degraded ? ' in degraded mode: the station stays up while the failing service is retried' : ', only while every service proves progress') : ', while its own thread runs') : vm.offline ? '' : 'the timer will reset the machine'}${vm.kicks != null ? ` · ${vm.kicks.toLocaleString()} kicks this boot` : ''}</span></div>
      <span class="pulse" aria-hidden="true"></span></div>`;
  }

  function spark(vals) {
    if (!vals || vals.length < 2) return '<span class="muted small">—</span>';
    const max = Math.max(1, ...vals), w = 96, h = 24;
    const pts = vals.map((v, i) => `${(i / (vals.length - 1) * w).toFixed(1)},${(h - 2 - v / max * (h - 4)).toFixed(1)}`).join(' ');
    return `<svg class="spark" viewBox="0 0 ${w} ${h}" role="img" aria-label="work rate, last ${vals.length} samples"><polyline points="${pts}"/></svg>`;
  }

  const STATE_BADGE = {
    ok: ['ok', 'ok', 'Working'], stalled: ['warn', 'pause', 'No progress'], restarting: ['info', 'loop', 'Restarting'],
    reset: ['bad', 'bad', 'Reset pending'], unknown: ['dim', 'dot', 'Not reported'],
  };
  function servicesTable(vm) {
    const hasWork = vm.services.some(s => s.work != null);
    const rows = vm.services.map(s => {
      const b = STATE_BADGE[s.state] || STATE_BADGE.unknown;
      const r = [0, 1, 2, 3].map(i => `<i class="${i <= (s.rung || 0) ? 'on' + (s.rung || 0) : ''}"></i>`).join('');
      return `<tr><th scope="row">${esc(s.name)} <span class="muted small mono">p${s.prio == null ? '?' : s.prio}</span></th>
        <td><span class="badge ${b[0]}">${svg(b[1], '')}${b[2]}</span></td>
        ${hasWork ? `<td class="hide-sm mono">${s.work == null ? '—' : Number(s.work).toLocaleString()}</td>
        <td class="hide-sm">${spark(s.rates)}</td>` : ''}
        <td><span class="rungs" role="img" aria-label="escalation rung ${s.rung || 0} of 3">${r}</span></td></tr>`;
    }).join('');
    return `<table class="svc-table"><thead><tr><th>Service</th><th>State</th>${hasWork ? '<th class="hide-sm">Work done</th><th class="hide-sm">Rate</th>' : ''}<th>Ladder</th></tr></thead><tbody>${rows}</tbody></table>`;
  }

  function eventsList(evts, current, onPick) {
    const items = evts.map((ev, i) => {
      const cls = [ev.tone, i === current ? 'current' : '', current != null && i > current ? 'future' : ''].join(' ');
      const inner = `<span>${svg(ev.tone === 'scn' ? 'scn' : ev.tone)}</span><span>${ev.boot ? `<span class="b">boot ${ev.boot} · </span>` : ''}${esc(ev.text)}</span>`;
      return `<li class="${cls}" ${onPick ? `data-i="${i}" tabindex="0"` : ''} ${i === current ? 'aria-current="step"' : ''}>${inner}</li>`;
    }).join('');
    return `<ol class="events">${items}</ol>`;
  }

  function renderStation(el, vm, opt) {
    opt = opt || {};
    const h = headline(vm);
    if (!el._built) {
      el.innerHTML = `<div class="banner"></div>
        <div class="grid2">
          <div class="card"><div class="card-h"><h2>Who runs first</h2><span class="small muted pmap-note">QNX priorities</span></div><div class="wdx"></div><div class="pmap"></div></div>
          <div class="card"><div class="card-h"><h2>Services</h2><span class="small muted svc-note"></span></div><div class="svcs"></div>
            <div class="card-h" style="margin-top:18px"><h2>What happened</h2><span class="small muted ev-note"></span></div><div class="evs"></div></div>
        </div>
        <div class="card whycard" hidden><div class="card-h"><h2>kgctl why</h2><span class="small muted">plain English, from the station itself</span></div><pre class="why"></pre></div>`;
      el._built = true;
    }
    const kv = [];
    if (vm.boot != null) kv.push(['boot', vm.boot]);
    if (vm.consec != null) kv.push(['resets in a row', vm.consec]);
    if (vm.resets != null) kv.push(['hardware resets', vm.resets]);
    $('.banner', el).className = `banner tone-${h.tone}`;
    $('.banner', el).innerHTML = `<div class="orb">${svg(h.icon, '')}</div>
      <div><h2>${esc(h.title)}</h2><p class="sub">${esc(h.sub)}</p></div>
      <div class="kv">${kv.map(([k, v]) => `<div><b>${esc(v)}</b><span>${esc(k)}</span></div>`).join('')}</div>`;
    const wdx = $('.wdx', el);
    const beat = vm.kickBeat && !reduceMotion();
    wdx.innerHTML = watchdogStrip(vm);
    if (beat) { const p = $('.pulse', wdx); p && p.classList.add('beat'); }
    priorityMap($('.pmap', el), vm);
    $('.svcs', el).innerHTML = servicesTable(vm);
    $('.pmap-note', el).textContent = opt.current != null ? 'QNX priorities, as recorded' : 'QNX priorities, live';
    $('.svc-note', el).textContent = vm.supervisor ? `supervised by ${vm.supervisor.name}` : '';
    const evs = $('.evs', el);
    const evKey = JSON.stringify([vm.events, opt.current]);
    const ol = evs._key === evKey ? null : (evs._key = evKey, evs.innerHTML = vm.events.length ? eventsList(vm.events, opt.current, opt.onPick) : '<p class="muted small">No incidents this boot.</p>', $('.events', evs));
    if (ol) {
      if (opt.current != null) { const cur = $('.current', ol); if (cur) ol.scrollTop = Math.max(0, cur.offsetTop - ol.clientHeight / 2); }
      else ol.scrollTop = ol.scrollHeight;
      if (opt.onPick) ol.addEventListener('click', ev => { const li = ev.target.closest('li[data-i]'); if (li) opt.onPick(+li.dataset.i); });
      if (opt.onPick) ol.addEventListener('keydown', ev => { if (ev.key === 'Enter' || ev.key === ' ') { const li = ev.target.closest('li[data-i]'); if (li) { ev.preventDefault(); opt.onPick(+li.dataset.i); } } });
    }
    $('.ev-note', el).textContent = opt.evNote || '';
    const wc = $('.whycard', el);
    wc.hidden = !vm.why;
    if (vm.why) $('.why', wc).textContent = vm.why;
  }

  /* ============================================================ LIVE */
  const live = { stations: [], selected: 0, timer: null, tick: 0 };
  function stationList() {
    const q = new URLSearchParams(location.search).get('stations');
    if (q) return q.split(',').map(s => s.trim()).filter(Boolean);
    return store.get('kg.stations', ['http://127.0.0.1:8177']);
  }
  function initLive() {
    live.stations = stationList().map(url => ({ url: url.replace(/\/+$/, ''), name: url.replace(/^https?:\/\//, ''), ok: null, rates: {}, prevWork: {}, kicks: null }));
    $('#add-form').addEventListener('submit', ev => {
      ev.preventDefault();
      const v = $('#add-url').value.trim().replace(/\/+$/, '');
      if (!/^https?:\/\//.test(v)) { $('#add-msg').textContent = 'Use an http:// or https:// address.'; return; }
      if (live.stations.some(s => s.url === v)) { $('#add-msg').textContent = 'That station is already in the list.'; return; }
      $('#add-msg').textContent = `Added ${v}.`;
      live.stations.push({ url: v, name: v.replace(/^https?:\/\//, ''), ok: null, rates: {}, prevWork: {}, kicks: null });
      store.set('kg.stations', live.stations.map(s => s.url));
      $('#add-url').value = '';
      renderFleet();
    });
  }
  async function getJSON(url, ms) {
    const ctl = new AbortController();
    const t = setTimeout(() => ctl.abort(), ms || 2500);
    try { const r = await fetch(url, { cache: 'no-store', signal: ctl.signal }); if (!r.ok) throw new Error('HTTP ' + r.status); return await r.json(); }
    finally { clearTimeout(t); }
  }
  async function getText(url, ms) {
    const ctl = new AbortController();
    const t = setTimeout(() => ctl.abort(), ms || 2500);
    try { const r = await fetch(url, { cache: 'no-store', signal: ctl.signal }); if (!r.ok) throw new Error('HTTP ' + r.status); return await r.text(); }
    finally { clearTimeout(t); }
  }
  async function poll(st, withWhy) {
    try {
      const s = await getJSON(st.url + '/v1/status');
      const h = await getJSON(st.url + '/v1/history?limit=60');
      const now = performance.now();
      st.name = s.station || st.name;
      st.culpritAlive = s.culprit_alive;
      st.status = s.kickgated; st.history = h.records || []; st.ok = true; st.err = null;
      if (st.status) {
        st.kickBeat = st.kicks != null && st.status.kicks > st.kicks;
        st.kicks = st.status.kicks;
        for (const sv of st.status.services || []) {
          const p = st.prevWork[sv.name];
          if (p && now > p.t) {
            const r = Math.max(0, (sv.work - p.w) / ((now - p.t) / 1000));
            (st.rates[sv.name] = st.rates[sv.name] || []).push(r);
            if (st.rates[sv.name].length > 40) st.rates[sv.name].shift();
          }
          st.prevWork[sv.name] = { w: sv.work, t: now };
        }
      }
      if (withWhy) st.why = await getText(st.url + '/v1/why');
    } catch (e) {
      st.ok = false; st.err = e.name === 'AbortError' ? 'no answer within 2.5 s' : String(e.message || e);
    }
  }
  function vmLive(st) {
    const k = st.status;
    if (!st.ok || !k) return { offline: st.ok === null ? 'Connecting…' : `${st.url}: ${st.err || 'kickgated not running'}`, services: [], events: [], kicking: false };
    const services = (k.services || []).map(s => {
      const rung = RUNG[s.rung] || 0;
      const working = s.connected && rung === 0 && s.since_progress_ms <= s.window_ms;
      return { name: s.name, prio: s.priority || SVC_PRIO[s.name] || null, rung, work: s.work, rates: st.rates[s.name],
        state: working ? 'ok' : rung === 3 ? 'reset' : !s.connected ? 'restarting' : 'stalled' };
    });
    const c = k.culprit;
    return {
      name: st.name, boot: k.boot, consec: k.consecutive_watchdog_resets, kicks: k.kicks, kicking: k.kicking, degraded: k.degraded,
      kickBeat: st.kickBeat,
      supervisor: { name: 'kickgated', prio: k.priority || 40 },
      others: [{ name: 'qwdtd', prio: 50, note: 'watchdog driver (configured)' }, { name: 'kgwebd', prio: 5, note: 'telemetry (configured)' }],
      services, culprit: c && st.culpritAlive !== false ? { name: c.name, pid: c.pid, prio: c.demoted_to || c.priority, demoted: !!c.demoted_to } : null,
      events: (st.history || []).map(r => { const s = say(r); return s ? { tone: s[0], text: s[1], boot: r.boot } : null; }).filter(Boolean).slice(-40),
      why: st.why || '',
    };
  }
  function renderFleet() {
    $('#fleet-count').textContent = `${live.stations.length} configured`;
    const ul = $('#fleet-list');
    ul.innerHTML = live.stations.map((st, i) => {
      const vm = vmLive(st), h = headline(vm);
      const dots = (vm.services || []).map(s => `<i class="${s.state === 'ok' ? 'ok' : s.state === 'reset' ? 'reset' : 'bad'}" title="${esc(s.name)}"></i>`).join('');
      return `<li><button type="button" class="st-card tone-${h.tone}" data-i="${i}" ${i === live.selected ? 'aria-current="true"' : ''}>
        <span class="badge ${h.tone === 'ok' ? 'ok' : h.tone === 'bad' ? 'bad' : h.tone === 'warn' ? 'warn' : 'info'}">${svg(h.icon, '')}</span>
        <span class="st-name">${esc(st.name)}</span><span class="small muted">${vm.boot != null ? 'boot ' + vm.boot : ''}</span>
        <span class="st-sub">${esc(h.title)}</span><span class="dots" aria-hidden="true">${dots}</span>
        <span class="sr-only">${esc((vm.services || []).map(s => `${s.name} ${s.state === 'ok' ? 'working' : 'not working'}`).join(', '))}</span></button></li>`;
    }).join('');
    $$('.st-card', ul).forEach(b => b.addEventListener('click', () => { live.selected = +b.dataset.i; renderFleet(); renderLiveStation(); }));
  }
  function announce(text) {
    const lr = $('#announce');
    if (lr && lr.textContent !== text) lr.textContent = text;
  }
  function renderLiveStation() {
    const el = $('#live-station');
    const st = live.stations[live.selected];
    if (!st) { el.innerHTML = ''; el._built = false; return; }
    if (st.ok === false && !st.status) {
      el._built = false;
      el.innerHTML = `<div class="card empty"><h2>${esc(st.url)} is not answering</h2>
        <p class="muted">Start a station (QNX 8.0 in QEMU) with kgwebd, then this page polls it every second:</p>
        <pre><code>tools/build-image.sh
scripts/run-qemu.sh run/image-kg/output/disk-qemu demo
# or a fleet of three: scripts/fleet.sh start 3</code></pre>
        <p class="small muted">No station? <a href="#replay">Watch recorded incidents</a>.</p></div>`;
      return;
    }
    const vm = vmLive(st);
    renderStation(el, vm, { evNote: 'newest last' });
    announce(`${st.name}: ${headline(vm).title}`);
    const up = $('#live-updated'); if (up) up.textContent = `updated ${new Date().toLocaleTimeString()}`;
  }
  async function liveLoop() {
    if (state.mode !== 'live') return;
    live.tick++;
    await Promise.all(live.stations.map((st, i) => poll(st, i === live.selected && live.tick % 3 === 1)));
    if (state.mode !== 'live') return;
    renderFleet();
    renderLiveStation();
    live.timer = setTimeout(liveLoop, 1000);
  }

  /* ============================================================ REPLAY */
  const ARM_SUP = {
    A: { name: 'hbkick', prio: 10, conventional: true }, A40: { name: 'hbkick', prio: 40, conventional: true },
    B: { name: 'kickgated', prio: 40 }, B0: { name: 'kickgated', prio: 40, note: 'scan off' },
    C1: { name: 'kickgated', prio: 40, note: 'heartbeat mode' }, C2: { name: 'kickgated', prio: 9 },
  };
  const FAULT_TEXT = {
    H: 'No fault is injected: the healthy control.',
    F1: 'uplink crashes (SIGSEGV).',
    F2: 'uplink livelocks: its work thread spins without completing work.',
    F3: 'A runaway job starts at priority 20, above all three services, for 30 seconds.',
    F3p: 'A runaway job starts at priority 20, above all three services, and never stops.',
    F4: 'The watchdog driver is killed (SIGKILL to qwdtd).',
    F5: 'uplink wedges: its work thread blocks forever.',
    F6: 'uplink and writer wedge at the same time; nothing is hogging the CPU.',
    F7: 'A runaway job with three threads starts at priority 20, above all three services, for 30 seconds.',
    F8: 'A client (confq) polls a configuration server (confd) at priority 20: the server burns the CPU on its behalf.',
    F9: 'An unprivileged runaway job starts at priority 20 and puts its priority back every second.',
    F10: 'A legitimate job runs at priority 25, busy 30% of the time: it leaves the services enough CPU.',
    F11: 'uplink livelocks, and the fault survives reboots.',
  };

  function orderedRecords(s) {
    const out = [];
    const boots = Math.max(1, ...s.markers.map(m => m.boot), ...s.history.map(h => h.boot || 1));
    for (let b = 1; b <= boots; b++) {
      s.markers.filter(m => m.boot === b && m.event === 'guest-boot').forEach(m => out.push(m));
      const hs = s.history.filter(h => (h.boot || 1) === b);
      const ms = s.markers.filter(m => m.boot === b && m.event === 'scenario');
      const inj = ms.findIndex(m => /^inject/.test(m.text));
      const ROUT = ['boot', 'register', 'disconnect', 'daemon-restart'];
      let k = 0; while (k < hs.length && ROUT.includes(hs[k].event)) k++;
      if (inj < 0) {
        /* a boot after a reset: kickgated's records come first; the observer looks later */
        hs.forEach(h => out.push(h));
        ms.forEach(m => out.push(m));
        continue;
      }
      ms.slice(0, inj).forEach(m => out.push(m));
      hs.slice(0, k).forEach(h => out.push(h));
      out.push(ms[inj]);
      hs.slice(k).forEach(h => out.push(h));
      ms.slice(inj + 1).forEach(m => out.push(m));
    }
    return out;
  }

  function deriveSteps(camp, s) {
    const sup = Object.assign({}, ARM_SUP[s.arm] || { name: 'supervisor', prio: 40 });
    const st = {
      boot: 1, resets: 0, kicking: true, degraded: false, supervisor: sup,
      others: [{ name: 'qwdtd', prio: 50, note: 'watchdog driver' }],
      services: ['sampler', 'uplink', 'writer'].map(n => ({ name: n, prio: SVC_PRIO[n], state: 'ok', rung: 0, work: null })),
      culprit: null, events: [],
    };
    const steps = [];
    const svc = n => st.services.find(x => x.name === n);
    const push = (tone, caption, extra, anchor) => {
      st.events.push({ tone, text: caption, boot: st.boot });
      const snap = JSON.parse(JSON.stringify(st));
      Object.assign(snap, extra || {});
      steps.push({ vm: snap, caption, tone, anchor: anchor || null });
    };
    let mid0 = null, w0 = null;
    const fault = s.fault;
    for (const r of orderedRecords(s)) {
      if (r.event === 'guest-boot') {
        if (r.boot > 1) {
          st.boot = r.boot; st.resets++; st.kicking = true; st.culprit = null;
          st.services.forEach(x => { x.state = 'unknown'; x.rung = 0; });
          if (st.supervisor && !st.supervisor.conventional) st.supervisor.prio = sup.prio;
          push('bad', `The hardware watchdog resets the machine. Boot ${r.boot} begins.`, { resetFlash: true });
        }
        continue;
      }
      if (r.event === 'scenario') {
        const t = r.text;
        if (/^start /.test(t)) { push('info', `The station is running: sampler, uplink and writer are doing work under ${sup.conventional ? 'a conventional watchdog kicker (hbkick)' : 'Kickgate'}${sup.note ? ' (' + sup.note + ')' : ''}.`, null, 'start'); continue; }
        const inj = /^inject (\w+)/.exec(t);
        if (inj) {
          let extra = '';
          if (fault === 'F3' || fault === 'F3p' || fault === 'F7' || fault === 'F9' || fault === 'F8') {
            st.culprit = { name: fault === 'F8' ? 'confq' : 'runaway job', prio: 20, demoted: false };
            st.services.forEach(x => { x.state = 'stalled'; });
            extra = ' With strict priority scheduling on one CPU, nothing below it gets to run.';
          }
          if (fault === 'F4') st.others = [];
          push('warn', (FAULT_TEXT[fault] || `Fault ${fault} injected.`) + extra, null, 'inject');
          continue;
        }
        let m;
        if ((m = /^(mid0|work0) (\{.*\})$/.exec(t))) { if (m[1] === 'mid0') mid0 = JSON.parse(m[2]); else w0 = JSON.parse(m[2]); continue; }
        if ((m = /^(mid1|work1) (\{.*\})$/.exec(t))) {
          const a = m[1] === 'mid1' ? mid0 : w0, b = JSON.parse(m[2]);
          if (!a) continue;
          const stalled = [];
          st.services.forEach(x => {
            const ok = b[x.name] > a[x.name] && a[x.name] >= 0;
            x.state = ok ? 'ok' : (st.kicking ? 'stalled' : 'reset');
            x.work = b[x.name];
            if (ok) x.rung = 0; else stalled.push(x.name);
          });
          const when = m[1] === 'mid1' ? 'during the fault' : 'at the end of the run';
          if (m[1] === 'work1' && fault === 'F3' && !stalled.length && st.culprit && !st.culprit.demoted) st.culprit = null;
          let cap = stalled.length ? `Measured ${when}: ${list(stalled)} ${stalled.length > 1 ? 'are' : 'is'} not doing work.` : `Measured ${when}: all three services are doing work.`;
          if (stalled.length && sup.conventional && st.kicking) cap += ' The conventional kicker is still kicking the watchdog, so nothing will reset this station.';
          if (m[1] === 'work1' && fault === 'F3' && !stalled.length && st.boot === 1 && sup.conventional) cap += ' The runaway job has ended by itself after 30 seconds.';
          push(stalled.length ? (sup.conventional ? 'bad' : 'warn') : 'ok', cap, null, m[1] === 'mid1' ? 'mid' : 'end');
          continue;
        }
        if (/^done/.test(t)) {
          const o = s.outcome || {};
          const parts = [];
          if (o.working_during != null && (fault === 'F3' || fault === 'F3p')) parts.push(`working during the fault: ${o.working_during ? 'yes' : 'no'}`);
          if (o.working_end != null) parts.push(o.working_end ? 'working at the end: yes'
            : (o.stalled_end && o.stalled_end.length && o.stalled_end.length < 3 ? `at the end every service works except ${list(o.stalled_end)}` : 'working at the end: no'));
          else if (o.station_working != null) parts.push(`working at the end: ${o.station_working ? 'yes' : 'no'}`);
          parts.push(`hardware resets: ${o.hw_resets != null ? o.hw_resets : st.resets}`);
          if (o.degraded) parts.push('degraded mode: yes');
          if (o.demoted_culprit) parts.push('hog named and demoted: yes');
          push((o.working_end || o.station_working) && !(o.hw_resets > 0) ? 'ok' : (o.working_end || o.station_working) ? 'warn' : 'bad', `Outcome — ${parts.join(', ')}.`, null, 'done');
        }
        continue;
      }
      /* kickgated history */
      switch (r.event) {
        case 'boot':
          if (r.previous_reset === 'watchdog') {
            st.degraded = !!r.degraded;
            const pc = r.previous_cause || {};
            push('info', `Kickgate reads the reason it saved before the reset: ${list(pc.stalled || [pc.service]) || 'the services'} had stopped doing work${pc.culprit === null ? ', and no culprit had been named' : ''}.` + (r.degraded ? ' Degraded mode: no more resets.' : ''));
          }
          break;
        case 'simultaneous-stall': {
          (r.stalled || []).forEach(n => { const x = svc(n); if (x) x.state = 'stalled'; });
          /* the injected job keeps the name the other lanes show; its process name follows */
          const c = r.culprit ? Object.assign({}, r.culprit, /^F3|^F7|^F9/.test(fault) ? { name: `runaway job (${r.culprit.name})` } : {}) : null;
          if (r.action === 'demoted' && c) {
            st.culprit = { name: c.name, pid: c.pid, prio: c.priority, demoted: false };
            const via = c.via_server ? ` through the server ${c.via_server.name}, which was running at its priority` : '';
            push('warn', `${list(r.stalled)} stop at the same time. Kickgate samples every thread in /proc: ${c.name} (pid ${c.pid}) at priority ${c.priority}${via} used almost all of the CPU.`);
            st.culprit = { name: c.name, pid: c.pid, prio: c.demoted_to, demoted: true };
            push('ok', `Kickgate lowers ${c.name}${c.threads > 1 ? ` (all ${c.threads} threads)` : ''} to priority ${c.demoted_to}, below everything that matters. Nothing is restarted.`);
          } else if (r.action === 'stopped' && c) {
            st.culprit = { name: c.name, pid: c.pid, prio: c.priority, demoted: false };
            push('warn', `${c.name} raised its priority again after being lowered, and the services stalled again.`);
            st.culprit = { name: c.name + ' (paused)', pid: c.pid, prio: c.demoted_to || 1, demoted: true };
            push('ok', `Kickgate pauses ${c.name} (SIGSTOP); an operator can resume it with SIGCONT. Nothing is restarted.`);
          } else {
            push('warn', `${list(r.stalled)} stop at the same time. Kickgate finds no thread above them using the CPU, so it moves on to restarts.`);
          }
          break;
        }
        case 'simultaneous-stall-cleared':
          (r.services || []).forEach(n => { const x = svc(n); if (x) { x.state = 'ok'; x.rung = 0; } });
          push('ok', `${list(r.services)} are doing work again. No restart, no reset.`);
          break;
        case 'restart-service': { const x = svc(r.service); if (x) { x.state = 'restarting'; x.rung = Math.max(x.rung, 1); } push('warn', `${r.service} made no progress: Kickgate restarts it (attempt ${r.attempt}).`); break; }
        case 'restart-group': st.services.forEach(x => { x.state = 'restarting'; }); { const x = svc(r.service); if (x) x.rung = 2; } push('warn', `${r.service} is still stuck: Kickgate restarts the whole ${r.group} group.`); break;
        case 'recovered': { const x = svc(r.service); if (x) { x.state = 'ok'; x.rung = 0; } push('ok', `${r.service} is doing work again.`); break; }
        case 'register': { const x = svc(r.service); if (x && x.state === 'restarting') x.state = 'unknown'; break; }
        case 'stop-kicking':
          st.kicking = false;
          (r.stalled || [r.service]).forEach(n => { const x = svc(n); if (x) { x.state = 'reset'; x.rung = 3; } });
          push('bad', `Restarts did not help. Kickgate saves the reason (${list(r.stalled || [r.service])} stalled), then stops kicking the hardware watchdog.`);
          break;
        case 'watchdog-driver-unreachable': push('warn', 'The watchdog driver stopped answering; Kickgate keeps trying to reach it.'); break;
        case 'watchdog-driver-reconnected': st.others = [{ name: 'qwdtd', prio: 50, note: 'restarted by slm; adopted the running timer' }]; push('ok', 'slm restarted the watchdog driver; it adopted the running hardware timer and kicks resumed.'); break;
        case 'stable': st.degraded = false; push('ok', 'The station ran healthy long enough: the reset loop is over.'); break;
        default: break;
      }
    }
    return steps;
  }

  const rp = { camp: null, fault: null, layout: 'compare', arm: 'B', runs: [], step: 0, playing: false, timer: null };
  function campaigns() { return D ? D.campaigns : []; }
  function initReplay() {
    if (!D) { $('#replay-stage').innerHTML = '<div class="card empty"><h2>No recorded data</h2><p class="muted">Run <code>tools/make-replay.py campaign1 campaign2</code> to create <code>data.js</code>.</p></div>'; return; }
    const pc = $('#pick-campaign');
    pc.innerHTML = campaigns().map((c, i) => `<option value="${i}">${esc(c.name.replace('campaign', 'Campaign '))}</option>`).join('');
    pc.value = String(campaigns().length - 1);
    pc.addEventListener('change', () => { setCampaign(+pc.value); });
    $('#pick-fault').addEventListener('change', () => { rp.fault = $('#pick-fault').value; loadRuns(); });
    $('#pick-arm').addEventListener('change', () => { rp.arm = $('#pick-arm').value; loadRuns(); });
    $$('.seg [data-layout]').forEach(b => b.addEventListener('click', () => {
      rp.layout = b.dataset.layout;
      $$('.seg [data-layout]').forEach(x => x.setAttribute('aria-pressed', String(x === b)));
      $('#pick-arm-wrap').hidden = rp.layout !== 'single';
      loadRuns();
    }));
    $('#t-play').addEventListener('click', () => setPlaying(!rp.playing));
    $('#t-prev').addEventListener('click', () => go(rp.step - 1));
    $('#t-next').addEventListener('click', () => go(rp.step + 1));
    $('#t-first').addEventListener('click', () => go(0));
    $('#t-scrub').addEventListener('input', e => go(+e.target.value));
    document.addEventListener('keydown', e => {
      if (state.mode !== 'replay' || /INPUT|SELECT|TEXTAREA/.test((e.target.tagName || ''))) return;
      if (e.key === ' ' || e.key === 'k') { e.preventDefault(); setPlaying(!rp.playing); }
      else if (e.key === 'ArrowRight') { e.preventDefault(); go(rp.step + 1); }
      else if (e.key === 'ArrowLeft') { e.preventDefault(); go(rp.step - 1); }
      else if (e.key === 'Home') { e.preventDefault(); go(0); }
      else if (e.key === 'End') { e.preventDefault(); go(total() - 1); }
    });
    const want = parseHash();
    setCampaign(want.camp != null ? want.camp : campaigns().length - 1, want);
  }
  function setCampaign(i, want) {
    rp.camp = campaigns()[i];
    if (want && want.step) rp.wantStep = want.step;
    $('#pick-campaign').value = String(i);
    const faults = [...new Set(rp.camp.scenarios.map(s => s.fault))];
    const order = ['F3p', 'F3', 'F7', 'F8', 'F9', 'F11', 'F2', 'F5', 'F6', 'F1', 'F4', 'F10', 'H'];
    faults.sort((a, b) => order.indexOf(a) - order.indexOf(b));
    $('#pick-fault').innerHTML = faults.map(f => `<option value="${f}">${esc(faultName(rp.camp, f))}</option>`).join('');
    rp.fault = want && want.fault && faults.includes(want.fault) ? want.fault : faults[0];
    $('#pick-fault').value = rp.fault;
    if (want && want.layout) { rp.layout = want.layout; $$('.seg [data-layout]').forEach(x => x.setAttribute('aria-pressed', String(x.dataset.layout === rp.layout))); $('#pick-arm-wrap').hidden = rp.layout !== 'single'; }
    loadRuns();
  }
  function loadRuns() {
    const scen = rp.camp.scenarios.filter(s => s.fault === rp.fault);
    const ARM_ORDER = ['A', 'A40', 'C1', 'C2', 'B0', 'B', 'S'];
    scen.sort((a, b) => ARM_ORDER.indexOf(a.arm) - ARM_ORDER.indexOf(b.arm));
    $('#pick-arm').innerHTML = scen.map(s => `<option value="${s.arm}">${esc(armName(rp.camp, s.arm))}</option>`).join('');
    if (!scen.some(s => s.arm === rp.arm)) rp.arm = (scen.find(s => s.arm === 'B') || scen[0]).arm;
    $('#pick-arm').value = rp.arm;
    const chosen = rp.layout === 'single' ? scen.filter(s => s.arm === rp.arm) : scen;
    rp.runs = chosen.map(s => ({ s, steps: deriveSteps(rp.camp, s) }));
    const stage = $('#replay-stage');
    stage.innerHTML = '';
    if (rp.layout === 'single' || rp.runs.length === 1) {
      const el = document.createElement('div'); el.className = 'station'; stage.appendChild(el);
      rp.runs[0].el = el; rp.runs[0].full = true;
    } else {
      const wrap = document.createElement('div'); wrap.className = 'compare';
      wrap.style.setProperty('--lanes', String(Math.min(rp.runs.length, 3)));
      rp.runs.forEach(r => {
        const lane = document.createElement('section'); lane.className = 'lane card';
        lane.setAttribute('aria-label', armName(rp.camp, r.s.arm));
        lane.innerHTML = `<div class="lane-h"><div class="lane-t"><b>${esc(armName(rp.camp, r.s.arm))}</b><span class="wdb"></span></div><span class="small muted">${esc(armDesc(rp.camp, r.s.arm))}</span></div>
          <div class="pmap"></div><p class="lane-status"></p><p class="small lane-cap"></p><div class="outcome"></div>`;
        wrap.appendChild(lane); r.el = lane;
      });
      stage.appendChild(wrap);
    }
    buildFrames();
    setHash();
    go(rp.wantStep || 0);
    rp.wantStep = 0;
  }
  /* Align the runs on shared moments (start, fault injected, measured during the fault,
   * measured at the end, outcome) so the same moment is shown side by side. */
  const KEYS = ['pre', 'start', 'inject', 'mid', 'end', 'done'];
  function buildFrames() {
    rp.runs.forEach(r => {
      r.segs = Object.fromEntries(KEYS.map(k => [k, []]));
      let cur = 'pre';
      r.steps.forEach((st, i) => { if (st.anchor) cur = st.anchor; r.segs[cur].push(i); });
    });
    rp.frames = [];
    const last = rp.runs.map(() => 0);
    for (const k of KEYS) {
      const len = Math.max(0, ...rp.runs.map(r => r.segs[k].length));
      for (let f = 0; f < len; f++) {
        rp.frames.push(rp.runs.map((r, j) => {
          const seg = r.segs[k];
          if (seg.length) last[j] = seg[Math.min(f, seg.length - 1)];
          return last[j];
        }));
      }
    }
    if (!rp.frames.length) rp.frames.push(rp.runs.map(() => 0));
  }
  const total = () => rp.frames ? rp.frames.length : 1;
  function go(k) {
    const n = total();
    rp.step = Math.max(0, Math.min(n - 1, k));
    $('#t-scrub').max = String(n - 1); $('#t-scrub').value = String(rp.step);
    $('#t-count').textContent = `step ${rp.step + 1} / ${n}`;
    let lead = null;
    rp.runs.forEach((r, j) => {
      const i = rp.frames[rp.step][j];
      const step = r.steps[i];
      if (!step) return;
      const prev = r.shown;
      const vm = Object.assign({}, step.vm, { kickBeat: step.vm.kicking, resetFlash: step.vm.resetFlash && prev !== i });
      r.shown = i;
      if (r.full) {
        vm.events = r.steps.map(x => ({ tone: x.tone, text: x.caption, boot: x.vm.boot }));
        renderStation(r.el, vm, { current: i, onPick: go, evNote: 'click a step to jump' });
      } else {
        const h = headline(vm);
        const ls = $('.lane-status', r.el);
        ls.className = `lane-status tone-${h.tone}`;
        ls.innerHTML = `${svg(h.icon, 'ic')}<span>${esc(h.title)}</span>`;
        $('.wdb', r.el).innerHTML = vm.kicking ? `<span class="badge ${vm.supervisor && vm.supervisor.conventional ? 'info' : 'ok'}" title="hardware watchdog">${svg('gate', '')}kicked</span>` : `<span class="badge bad">${svg('gate', '')}not kicked</span>`;
        priorityMap($('.pmap', r.el), vm);
        $('.lane-cap', r.el).textContent = step.caption;
        const o = r.s.outcome || {};
        const done = i === r.steps.length - 1;
        $('.outcome', r.el).innerHTML = done ? [
          (o.working_during != null && /F3/.test(r.s.fault)) ? `<span class="badge ${o.working_during ? 'ok' : 'bad'}">${o.working_during ? 'worked through the hog' : 'stalled during the hog'}</span>` : '',
          `<span class="badge ${(o.working_end != null ? o.working_end : o.station_working) ? 'ok' : 'bad'}">${(o.working_end != null ? o.working_end : o.station_working) ? 'working at the end' : 'not working at the end'}</span>`,
          `<span class="badge ${o.hw_resets ? 'bad' : 'ok'}">${o.hw_resets ? o.hw_resets + ' hardware reset' : 'no reset'}</span>`,
        ].join('') : '';
      }
      if (r.s.arm === 'B' || !lead) lead = step.caption;
    });
    $('#caption').textContent = rp.runs.length > 1 && rp.layout === 'compare'
      ? (rp.step === 0 ? `Same fault, ${rp.runs.length} supervisors. ${FAULT_TEXT[rp.fault] || ''}` : `Kickgate: ${lead || ''}`)
      : (lead || '');
    if (rp.step >= n - 1 && rp.playing) setPlaying(false);
  }
  function setPlaying(on) {
    rp.playing = on;
    $('#t-play').setAttribute('aria-pressed', String(on));
    $('#t-play').setAttribute('aria-label', on ? 'Pause' : 'Play');
    clearTimeout(rp.timer);
    if (on) {
      if (rp.step >= total() - 1) go(0);
      const tick = () => { if (!rp.playing) return; go(rp.step + 1); if (rp.playing) rp.timer = setTimeout(tick, +$('#t-speed').value); };
      rp.timer = setTimeout(tick, +$('#t-speed').value);
    }
  }

  /* ============================================================ EVIDENCE */
  function frac(k, n, good) { const cls = good == null ? '' : (k === n) === good ? 'ok' : k === 0 ? (good ? 'bad' : 'ok') : 'warn'; return `<span class="frac ${cls}">${k}/${n}</span>`; }
  function renderEvidence() {
    if (!D) { $('#evidence').innerHTML = '<p class="muted">No recorded data.</p>'; return; }
    const c2 = campaigns().find(c => c.version === 2), c1 = campaigns().find(c => c.version !== 2), o = D.oracle1;
    const totalRuns = campaigns().reduce((a, c) => a + c.runs, 0);
    const fr = campaigns().reduce((a, c) => a + c.false_resets_in_healthy_runs, 0);
    let h = `<div class="big-stats">
      <div class="card"><b>${totalRuns}</b><span class="muted small">recorded runs on QNX 8.0, ${campaigns().length} pre-registered campaigns</span></div>
      <div class="card"><b>${fr}</b><span class="muted small">false resets in healthy runs</span></div>
      ${(() => {
        let pass = 0, total = 0, untested = 0;
        campaigns().filter(c => c.version >= 2).forEach(c => Object.values(c.verdicts || { B: c.arm_B_verdict }).forEach(vs =>
          Object.values(vs).forEach(v => { if (v.not_tested) untested++; else { total++; if (v.pass) pass++; } })));
        return `<div class="card"><b>${pass}/${total}</b><span class="muted small">pre-registered rules passed by Kickgate in campaigns 2–4${untested ? ` (${untested} cell not tested, disclosed)` : ''}</span></div>`;
      })()}
      ${o ? `<div class="card"><b>${o.mutants_rejected}/${o.mutants.length}</b><span class="muted small">broken drivers rejected by the oracle</span></div>` : ''}
    </div><div class="ev-grid">`;
    for (const c of campaigns().slice().reverse()) {
      const v2 = c.version >= 2, v4 = c.version === 4;
      h += `<section class="card"><div class="card-h"><h2>${esc(c.name.replace('campaign', 'Campaign '))} · ${c.runs} runs</h2><a class="small" href="#replay/${campaigns().indexOf(c)}">replay these runs</a></div><div class="tbl-wrap"><table class="data"><thead><tr><th>Supervisor</th><th>Fault</th><th>Runs</th>` +
        (v4 ? '<th>Working during</th><th>Working at the end</th><th>Hardware reset</th><th>Culprit lowered or paused</th><th>Degraded mode</th><th>Meets its rule</th>'
          : v2 ? '<th>Working during the fault</th><th>Working at the end</th><th>Hardware reset</th><th>Hog named and demoted</th>' : '<th>Working at the end</th><th>Hardware reset</th><th>Cause recorded</th><th>Cause names the origin</th>') + '</tr></thead><tbody>' +
        c.table.map(r => `<tr><td>${esc(armName(c, r.arm))}</td><td>${esc(faultName(c, r.fault))}</td><td>${r.runs}</td>` +
          (v4 ? `<td>${r.fault === 'F11' ? '<span class="muted">–</span>' : frac(r.working_during, r.runs, true)}</td><td>${r.fault === 'F11' ? '<span class="muted">only the faulty service down</span>' : frac(r.working_end, r.runs, true)}</td><td>${frac(r.hw_reset, r.runs, r.fault === 'F11' ? true : false)}</td><td>${frac(r.demoted_culprit, r.runs)}</td><td>${frac(r.degraded, r.runs)}</td><td>${frac(r.meets_rule, r.runs, true)}</td>`
            : v2 ? `<td>${/F3/.test(r.fault) ? frac(r.working_during, r.runs, true) : '<span class="muted">–</span>'}</td><td>${frac(r.working_end, r.runs, true)}</td><td>${frac(r.hw_reset, r.runs, false)}</td><td>${frac(r.demoted_culprit, r.runs)}</td>`
              : `<td>${frac(r.station_working, r.runs, true)}</td><td>${frac(r.hw_reset, r.runs)}</td><td>${frac(r.cause_recorded, r.runs)}</td><td>${frac(r.cause_names_origin || 0, r.runs)}</td>`) + '</tr>').join('') +
        '</tbody></table></div><ul class="small">' + Object.entries(c.arm_B_verdict).sort().map(([f, v]) => {
          const n = v.pass_literal !== undefined ? v.pass_runs_literal : v.pass_runs, ok = v.pass_literal !== undefined ? v.pass_literal : v.pass;
          return `<li>Kickgate, ${esc(faultName(c, f))}: ${n}/${v.runs} against the pre-registered rule — <b class="${ok ? 'frac ok' : 'frac bad'}">${ok ? 'pass' : 'fail'}</b></li>`;
        }).join('') + (c.verdicts && c.verdicts.S ? Object.entries(c.verdicts.S).sort().map(([f, v]) => (v.not_tested ? `<li>Kickgate with the security policy, ${esc(faultName(c, f))}: <b class="frac warn">not tested</b> — the fault was not injected (disclosed)</li>`
          : `<li>Kickgate with the security policy, ${esc(faultName(c, f))}: ${v.pass_runs}/${v.runs} — <b class="${v.pass ? 'frac ok' : 'frac bad'}">${v.pass ? 'pass' : 'fail'}</b></li>`)).join('') : '') + '</ul></section>';
    }
    if (o) {
      h += `<section class="card"><div class="card-h"><h2>Driver oracle · qdrv-oracle</h2><span class="small muted">judged from QEMU's trace, never from the driver's code</span></div>
        <p>The clean-room driver is accepted in <b>${o.reference_accepted}/${o.reference_runs}</b> runs; <b>${o.mutants_rejected}/${o.mutants.length}</b> frozen broken drivers are rejected.${D.oracle1_linux_reference ? ` Linux's in-tree driver on the same emulated device is ${D.oracle1_linux_reference.accepted ? 'accepted' : 'rejected'} under the same spec.` : ''}</p>
        <div class="tbl-wrap"><table class="data"><thead><tr><th>Broken driver</th><th>Bug</th><th>Rejected</th><th>Rules that caught it</th></tr></thead><tbody>${o.mutants.map(m => `<tr><td class="mono">${m.id}</td><td>${esc(m.bug)}</td><td>${m.rejected ? '<span class="frac ok">yes</span>' : '<span class="frac bad">no</span>'}</td><td class="mono">${esc(m.rules.join(', '))}</td></tr>`).join('')}</tbody></table></div></section>`;
    }
    $('#evidence').innerHTML = h + '</div>';
  }

  /* ============================================================ routing */
  const state = { mode: null };
  function parseHash() {
    const p = location.hash.replace(/^#/, '').split('/');
    const out = { mode: ['live', 'replay', 'evidence'].includes(p[0]) ? p[0] : null };
    if (out.mode === 'live' && p[1] != null && p[1] !== '' && !isNaN(+p[1])) live.selected = +p[1];
    if (out.mode === 'replay') {
      if (p[1] != null && p[1] !== '' && !isNaN(+p[1])) out.camp = Math.min(campaigns().length - 1, +p[1]);
      if (p[2]) out.fault = p[2];
      if (p[3] === 'single' || p[3] === 'compare') out.layout = p[3];
      if (p[4] != null && p[4] !== '' && !isNaN(+p[4])) out.step = +p[4];
    }
    return out;
  }
  function setHash() {
    if (state.mode !== 'replay' || !rp.camp) return;
    const h = `#replay/${campaigns().indexOf(rp.camp)}/${rp.fault}/${rp.layout}`;
    if (location.hash !== h) history.replaceState(null, '', h);
  }
  function setMode(m, fromHash) {
    if (state.mode === m) return;
    state.mode = m;
    $$('.modes [data-mode]').forEach(b => b.setAttribute('aria-pressed', String(b.dataset.mode === m)));
    ['live', 'replay', 'evidence'].forEach(v => { $('#view-' + v).hidden = v !== m; });
    clearTimeout(live.timer);
    if (m !== 'replay') setPlaying(false);
    if (m === 'live') { renderFleet(); renderLiveStation(); liveLoop(); }
    if (m === 'evidence') renderEvidence();
    if (m === 'replay' && rp.camp) { setHash(); go(rp.step); }
    if (!fromHash && m !== 'replay') history.replaceState(null, '', '#' + m);
    $('#foot-note').textContent = m === 'live' ? 'Live data: polled from each station\'s kgwebd every second.' : '';
  }
  $$('.modes [data-mode]').forEach(b => b.addEventListener('click', () => setMode(b.dataset.mode)));
  window.addEventListener('hashchange', () => {
    const h = parseHash();
    if (h.mode) setMode(h.mode, true);
    if (h.mode === 'replay' && h.camp != null && campaigns()[h.camp] !== rp.camp) setCampaign(h.camp, h);
  });
  // Input modality: a mouse or touch click on a dropdown should not draw the keyboard focus ring.
  const htmlEl = document.documentElement;
  addEventListener('pointerdown', () => { htmlEl.dataset.input = 'pointer'; }, true);
  addEventListener('keydown', e => { if (!e.metaKey && !e.ctrlKey && !e.altKey) htmlEl.dataset.input = 'keyboard'; }, true);
  window.addEventListener('resize', () => { if (state.mode === 'replay') go(rp.step); else if (state.mode === 'live') renderLiveStation(); });

  if (new URLSearchParams(location.search).get('kiosk')) document.body.classList.add('kiosk');
  initLive();
  initReplay();
  const h0 = parseHash();
  setMode(h0.mode || (new URLSearchParams(location.search).get('stations') ? 'live' : (D ? 'replay' : 'live')), true);
})();
