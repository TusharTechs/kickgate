window.KICKGATE_REPLAY = {
 "campaigns": [
  {
   "name": "campaign1",
   "version": 1,
   "note": "Functional outcomes of Kickgate on QNX 8.0 x86_64 in QEMU (TCG, icount); not QNX performance measurements.",
   "runs": 145,
   "arms": {
    "A": "baseline: hbkick, a conventional kicker (priority 10) that kicks while it runs; kickgated stopped",
    "B": "Kickgate: kickgated in progress mode at priority 40",
    "C1": "ablation of the progress check: kickgated in heartbeat mode at priority 40",
    "C2": "ablation of priority isolation: kickgated in progress mode at priority 9 (below the services)"
   },
   "faults": {
    "H": "none (healthy control)",
    "F1": "crash: SIGSEGV to uplink",
    "F2": "transient livelock: uplink's work thread spins without completing work; heartbeats continue",
    "F3": "runaway job: a SCHED_FIFO priority-20 CPU hog for 30 s (above the services, below kickgated in B)",
    "F4": "watchdog driver death: SIGKILL to qwdtd (slm restarts it)",
    "F5": "transient wedge: uplink's work thread blocks forever; heartbeats continue"
   },
   "pass": {
    "H": "station_working and hw_resets == 0 in >= 9/10",
    "F1": "station_working and hw_resets == 0 in >= 9/10",
    "F2": "station_working and hw_resets == 0 in >= 9/10",
    "F3": "station_working, hw_resets == 1 and cause_recorded in >= 9/10",
    "F4": "station_working and hw_resets == 0 in >= 9/10",
    "F5": "station_working and hw_resets == 0 in >= 9/10",
    "false_resets_total_healthy": "0 across all H runs of all arms"
   },
   "table": [
    {
     "arm": "A",
     "fault": "F1",
     "runs": 10,
     "station_working": 10,
     "hw_reset": 0,
     "cause_recorded": 0,
     "cause_names_origin": 0,
     "meets_B_rule": 10,
     "meets_B_rule_literal": 10,
     "incomplete": 0
    },
    {
     "arm": "A",
     "fault": "F2",
     "runs": 10,
     "station_working": 0,
     "hw_reset": 0,
     "cause_recorded": 0,
     "cause_names_origin": 0,
     "meets_B_rule": 0,
     "meets_B_rule_literal": 0,
     "incomplete": 0
    },
    {
     "arm": "A",
     "fault": "F3",
     "runs": 10,
     "station_working": 10,
     "hw_reset": 10,
     "cause_recorded": 0,
     "cause_names_origin": 0,
     "meets_B_rule": 0,
     "meets_B_rule_literal": 0,
     "incomplete": 0
    },
    {
     "arm": "A",
     "fault": "F4",
     "runs": 10,
     "station_working": 10,
     "hw_reset": 0,
     "cause_recorded": 0,
     "cause_names_origin": 0,
     "meets_B_rule": 10,
     "meets_B_rule_literal": 10,
     "incomplete": 0
    },
    {
     "arm": "A",
     "fault": "F5",
     "runs": 10,
     "station_working": 0,
     "hw_reset": 0,
     "cause_recorded": 0,
     "cause_names_origin": 0,
     "meets_B_rule": 0,
     "meets_B_rule_literal": 0,
     "incomplete": 0
    },
    {
     "arm": "A",
     "fault": "H",
     "runs": 10,
     "station_working": 10,
     "hw_reset": 0,
     "cause_recorded": 0,
     "cause_names_origin": 0,
     "meets_B_rule": 10,
     "meets_B_rule_literal": 10,
     "incomplete": 0
    },
    {
     "arm": "B",
     "fault": "F1",
     "runs": 10,
     "station_working": 10,
     "hw_reset": 0,
     "cause_recorded": 0,
     "cause_names_origin": 0,
     "meets_B_rule": 10,
     "meets_B_rule_literal": 10,
     "incomplete": 0
    },
    {
     "arm": "B",
     "fault": "F2",
     "runs": 10,
     "station_working": 10,
     "hw_reset": 0,
     "cause_recorded": 0,
     "cause_names_origin": 0,
     "meets_B_rule": 10,
     "meets_B_rule_literal": 10,
     "incomplete": 0
    },
    {
     "arm": "B",
     "fault": "F3",
     "runs": 10,
     "station_working": 10,
     "hw_reset": 10,
     "cause_recorded": 10,
     "cause_names_origin": 0,
     "meets_B_rule": 10,
     "meets_B_rule_literal": 0,
     "incomplete": 0
    },
    {
     "arm": "B",
     "fault": "F4",
     "runs": 10,
     "station_working": 10,
     "hw_reset": 0,
     "cause_recorded": 0,
     "cause_names_origin": 0,
     "meets_B_rule": 10,
     "meets_B_rule_literal": 10,
     "incomplete": 0
    },
    {
     "arm": "B",
     "fault": "F5",
     "runs": 10,
     "station_working": 10,
     "hw_reset": 0,
     "cause_recorded": 0,
     "cause_names_origin": 0,
     "meets_B_rule": 10,
     "meets_B_rule_literal": 10,
     "incomplete": 0
    },
    {
     "arm": "B",
     "fault": "H",
     "runs": 10,
     "station_working": 10,
     "hw_reset": 0,
     "cause_recorded": 0,
     "cause_names_origin": 0,
     "meets_B_rule": 10,
     "meets_B_rule_literal": 10,
     "incomplete": 0
    },
    {
     "arm": "C1",
     "fault": "F2",
     "runs": 5,
     "station_working": 0,
     "hw_reset": 0,
     "cause_recorded": 0,
     "cause_names_origin": 0,
     "meets_B_rule": 0,
     "meets_B_rule_literal": 0,
     "incomplete": 0
    },
    {
     "arm": "C1",
     "fault": "F5",
     "runs": 5,
     "station_working": 0,
     "hw_reset": 0,
     "cause_recorded": 0,
     "cause_names_origin": 0,
     "meets_B_rule": 0,
     "meets_B_rule_literal": 0,
     "incomplete": 0
    },
    {
     "arm": "C1",
     "fault": "H",
     "runs": 5,
     "station_working": 5,
     "hw_reset": 0,
     "cause_recorded": 0,
     "cause_names_origin": 0,
     "meets_B_rule": 5,
     "meets_B_rule_literal": 5,
     "incomplete": 0
    },
    {
     "arm": "C2",
     "fault": "F3",
     "runs": 5,
     "station_working": 5,
     "hw_reset": 5,
     "cause_recorded": 0,
     "cause_names_origin": 0,
     "meets_B_rule": 0,
     "meets_B_rule_literal": 0,
     "incomplete": 0
    },
    {
     "arm": "C2",
     "fault": "H",
     "runs": 5,
     "station_working": 5,
     "hw_reset": 0,
     "cause_recorded": 0,
     "cause_names_origin": 0,
     "meets_B_rule": 5,
     "meets_B_rule_literal": 5,
     "incomplete": 0
    }
   ],
   "arm_B_verdict": {
    "F1": {
     "pass_runs": 10,
     "runs": 10,
     "pass": true,
     "pass_runs_literal": 10,
     "pass_literal": true
    },
    "F2": {
     "pass_runs": 10,
     "runs": 10,
     "pass": true,
     "pass_runs_literal": 10,
     "pass_literal": true
    },
    "F3": {
     "pass_runs": 10,
     "runs": 10,
     "pass": true,
     "pass_runs_literal": 0,
     "pass_literal": false
    },
    "F4": {
     "pass_runs": 10,
     "runs": 10,
     "pass": true,
     "pass_runs_literal": 10,
     "pass_literal": true
    },
    "F5": {
     "pass_runs": 10,
     "runs": 10,
     "pass": true,
     "pass_runs_literal": 10,
     "pass_literal": true
    },
    "H": {
     "pass_runs": 10,
     "runs": 10,
     "pass": true,
     "pass_runs_literal": 10,
     "pass_literal": true
    }
   },
   "false_resets_in_healthy_runs": 0,
   "scenarios": [
    {
     "arm": "A",
     "fault": "F1",
     "seed": 1,
     "outcome": {
      "arm": "A",
      "fault": "F1",
      "seed": 1,
      "end": "done",
      "hw_resets": 0,
      "station_working": true,
      "stalled_services": [],
      "cause_recorded": false,
      "cause_names_origin": false,
      "cause": null
     },
     "markers": [
      {
       "boot": 1,
       "event": "guest-boot"
      },
      {
       "boot": 1,
       "event": "scenario",
       "text": "start arm=A fault=F1 seed=1"
      },
      {
       "boot": 1,
       "event": "scenario",
       "text": "inject F1"
      },
      {
       "boot": 1,
       "event": "scenario",
       "text": "work0 {\"sampler\":3792,\"uplink\":763,\"writer\":1525}"
      },
      {
       "boot": 1,
       "event": "scenario",
       "text": "work1 {\"sampler\":3851,\"uplink\":775,\"writer\":1549}"
      },
      {
       "boot": 1,
       "event": "scenario",
       "text": "cause none"
      },
      {
       "boot": 1,
       "event": "scenario",
       "text": "done"
      }
     ],
     "history": [
      {
       "boot": 1,
       "event": "boot",
       "previous_reset": "other",
       "consecutive_watchdog_resets": 0,
       "degraded": false,
       "previous_cause": null
      },
      {
       "boot": 1,
       "event": "register",
       "service": "sampler",
       "pid": 81934
      },
      {
       "boot": 1,
       "event": "register",
       "service": "uplink",
       "pid": 81935
      },
      {
       "boot": 1,
       "event": "register",
       "service": "writer",
       "pid": 81936
      }
     ]
    },
    {
     "arm": "A",
     "fault": "F2",
     "seed": 1,
     "outcome": {
      "arm": "A",
      "fault": "F2",
      "seed": 1,
      "end": "done",
      "hw_resets": 0,
      "station_working": false,
      "stalled_services": [
       "uplink"
      ],
      "cause_recorded": false,
      "cause_names_origin": false,
      "cause": null
     },
     "markers": [
      {
       "boot": 1,
       "event": "guest-boot"
      },
      {
       "boot": 1,
       "event": "scenario",
       "text": "start arm=A fault=F2 seed=1"
      },
      {
       "boot": 1,
       "event": "scenario",
       "text": "inject F2"
      },
      {
       "boot": 1,
       "event": "scenario",
       "text": "work0 {\"sampler\":3838,\"uplink\":547,\"writer\":1541}"
      },
      {
       "boot": 1,
       "event": "scenario",
       "text": "work1 {\"sampler\":3897,\"uplink\":547,\"writer\":1565}"
      },
      {
       "boot": 1,
       "event": "scenario",
       "text": "cause none"
      },
      {
       "boot": 1,
       "event": "scenario",
       "text": "done"
      }
     ],
     "history": [
      {
       "boot": 1,
       "event": "boot",
       "previous_reset": "other",
       "consecutive_watchdog_resets": 0,
       "degraded": false,
       "previous_cause": null
      },
      {
       "boot": 1,
       "event": "register",
       "service": "sampler",
       "pid": 81934
      },
      {
       "boot": 1,
       "event": "register",
       "service": "uplink",
       "pid": 81935
      },
      {
       "boot": 1,
       "event": "register",
       "service": "writer",
       "pid": 81936
      }
     ]
    },
    {
     "arm": "A",
     "fault": "F3",
     "seed": 1,
     "outcome": {
      "arm": "A",
      "fault": "F3",
      "seed": 1,
      "end": "reset",
      "hw_resets": 1,
      "station_working": true,
      "stalled_services": [],
      "cause_recorded": false,
      "cause_names_origin": false,
      "cause": null
     },
     "markers": [
      {
       "boot": 1,
       "event": "guest-boot"
      },
      {
       "boot": 1,
       "event": "scenario",
       "text": "start arm=A fault=F3 seed=1"
      },
      {
       "boot": 1,
       "event": "scenario",
       "text": "inject F3"
      },
      {
       "boot": 2,
       "event": "guest-boot"
      },
      {
       "boot": 2,
       "event": "scenario",
       "text": "post start"
      },
      {
       "boot": 2,
       "event": "scenario",
       "text": "work0 {\"sampler\":2415,\"uplink\":486,\"writer\":971}"
      },
      {
       "boot": 2,
       "event": "scenario",
       "text": "work1 {\"sampler\":2474,\"uplink\":498,\"writer\":995}"
      },
      {
       "boot": 2,
       "event": "scenario",
       "text": "cause none"
      },
      {
       "boot": 2,
       "event": "scenario",
       "text": "done"
      }
     ],
     "history": [
      {
       "boot": 1,
       "event": "boot",
       "previous_reset": "other",
       "consecutive_watchdog_resets": 0,
       "degraded": false,
       "previous_cause": null
      },
      {
       "boot": 1,
       "event": "register",
       "service": "sampler",
       "pid": 81934
      },
      {
       "boot": 1,
       "event": "register",
       "service": "uplink",
       "pid": 81935
      },
      {
       "boot": 1,
       "event": "register",
       "service": "writer",
       "pid": 81936
      },
      {
       "boot": 2,
       "event": "boot",
       "previous_reset": "watchdog",
       "consecutive_watchdog_resets": 1,
       "degraded": false,
       "previous_cause": "unrecorded"
      },
      {
       "boot": 2,
       "event": "register",
       "service": "sampler",
       "pid": 81934
      },
      {
       "boot": 2,
       "event": "register",
       "service": "uplink",
       "pid": 81935
      },
      {
       "boot": 2,
       "event": "register",
       "service": "writer",
       "pid": 81936
      },
      {
       "boot": 2,
       "event": "stable",
       "after_watchdog_resets": 1
      }
     ]
    },
    {
     "arm": "A",
     "fault": "F4",
     "seed": 1,
     "outcome": {
      "arm": "A",
      "fault": "F4",
      "seed": 1,
      "end": "done",
      "hw_resets": 0,
      "station_working": true,
      "stalled_services": [],
      "cause_recorded": false,
      "cause_names_origin": false,
      "cause": null
     },
     "markers": [
      {
       "boot": 1,
       "event": "guest-boot"
      },
      {
       "boot": 1,
       "event": "scenario",
       "text": "start arm=A fault=F4 seed=1"
      },
      {
       "boot": 1,
       "event": "scenario",
       "text": "inject F4"
      },
      {
       "boot": 1,
       "event": "scenario",
       "text": "work0 {\"sampler\":3736,\"uplink\":753,\"writer\":1503}"
      },
      {
       "boot": 1,
       "event": "scenario",
       "text": "work1 {\"sampler\":3795,\"uplink\":765,\"writer\":1527}"
      },
      {
       "boot": 1,
       "event": "scenario",
       "text": "cause none"
      },
      {
       "boot": 1,
       "event": "scenario",
       "text": "done"
      }
     ],
     "history": [
      {
       "boot": 1,
       "event": "boot",
       "previous_reset": "other",
       "consecutive_watchdog_resets": 0,
       "degraded": false,
       "previous_cause": null
      },
      {
       "boot": 1,
       "event": "register",
       "service": "sampler",
       "pid": 81934
      },
      {
       "boot": 1,
       "event": "register",
       "service": "uplink",
       "pid": 81935
      },
      {
       "boot": 1,
       "event": "register",
       "service": "writer",
       "pid": 81936
      }
     ]
    },
    {
     "arm": "A",
     "fault": "F5",
     "seed": 1,
     "outcome": {
      "arm": "A",
      "fault": "F5",
      "seed": 1,
      "end": "done",
      "hw_resets": 0,
      "station_working": false,
      "stalled_services": [
       "uplink"
      ],
      "cause_recorded": false,
      "cause_names_origin": false,
      "cause": null
     },
     "markers": [
      {
       "boot": 1,
       "event": "guest-boot"
      },
      {
       "boot": 1,
       "event": "scenario",
       "text": "start arm=A fault=F5 seed=1"
      },
      {
       "boot": 1,
       "event": "scenario",
       "text": "inject F5"
      },
      {
       "boot": 1,
       "event": "scenario",
       "text": "work0 {\"sampler\":3675,\"uplink\":514,\"writer\":1478}"
      },
      {
       "boot": 1,
       "event": "scenario",
       "text": "work1 {\"sampler\":3734,\"uplink\":514,\"writer\":1502}"
      },
      {
       "boot": 1,
       "event": "scenario",
       "text": "cause none"
      },
      {
       "boot": 1,
       "event": "scenario",
       "text": "done"
      }
     ],
     "history": [
      {
       "boot": 1,
       "event": "boot",
       "previous_reset": "other",
       "consecutive_watchdog_resets": 0,
       "degraded": false,
       "previous_cause": null
      },
      {
       "boot": 1,
       "event": "register",
       "service": "sampler",
       "pid": 81934
      },
      {
       "boot": 1,
       "event": "register",
       "service": "uplink",
       "pid": 81935
      },
      {
       "boot": 1,
       "event": "register",
       "service": "writer",
       "pid": 81936
      }
     ]
    },
    {
     "arm": "A",
     "fault": "H",
     "seed": 1,
     "outcome": {
      "arm": "A",
      "fault": "H",
      "seed": 1,
      "end": "done",
      "hw_resets": 0,
      "station_working": true,
      "stalled_services": [],
      "cause_recorded": false,
      "cause_names_origin": false,
      "cause": null
     },
     "markers": [
      {
       "boot": 1,
       "event": "guest-boot"
      },
      {
       "boot": 1,
       "event": "scenario",
       "text": "start arm=A fault=H seed=1"
      },
      {
       "boot": 1,
       "event": "scenario",
       "text": "inject H"
      },
      {
       "boot": 1,
       "event": "scenario",
       "text": "work0 {\"sampler\":3715,\"uplink\":748,\"writer\":1494}"
      },
      {
       "boot": 1,
       "event": "scenario",
       "text": "work1 {\"sampler\":3774,\"uplink\":760,\"writer\":1518}"
      },
      {
       "boot": 1,
       "event": "scenario",
       "text": "cause none"
      },
      {
       "boot": 1,
       "event": "scenario",
       "text": "done"
      }
     ],
     "history": [
      {
       "boot": 1,
       "event": "boot",
       "previous_reset": "other",
       "consecutive_watchdog_resets": 0,
       "degraded": false,
       "previous_cause": null
      },
      {
       "boot": 1,
       "event": "register",
       "service": "sampler",
       "pid": 81934
      },
      {
       "boot": 1,
       "event": "register",
       "service": "uplink",
       "pid": 81935
      },
      {
       "boot": 1,
       "event": "register",
       "service": "writer",
       "pid": 81936
      }
     ]
    },
    {
     "arm": "B",
     "fault": "F1",
     "seed": 1,
     "outcome": {
      "arm": "B",
      "fault": "F1",
      "seed": 1,
      "end": "done",
      "hw_resets": 0,
      "station_working": true,
      "stalled_services": [],
      "cause_recorded": false,
      "cause_names_origin": false,
      "cause": null
     },
     "markers": [
      {
       "boot": 1,
       "event": "guest-boot"
      },
      {
       "boot": 1,
       "event": "scenario",
       "text": "start arm=B fault=F1 seed=1"
      },
      {
       "boot": 1,
       "event": "scenario",
       "text": "inject F1"
      },
      {
       "boot": 1,
       "event": "scenario",
       "text": "work0 {\"sampler\":3789,\"uplink\":762,\"writer\":1524}"
      },
      {
       "boot": 1,
       "event": "scenario",
       "text": "work1 {\"sampler\":3848,\"uplink\":774,\"writer\":1548}"
      },
      {
       "boot": 1,
       "event": "scenario",
       "text": "cause none"
      },
      {
       "boot": 1,
       "event": "scenario",
       "text": "done"
      }
     ],
     "history": [
      {
       "boot": 1,
       "event": "boot",
       "previous_reset": "other",
       "consecutive_watchdog_resets": 0,
       "degraded": false,
       "previous_cause": null
      },
      {
       "boot": 1,
       "event": "register",
       "service": "sampler",
       "pid": 81934
      },
      {
       "boot": 1,
       "event": "register",
       "service": "uplink",
       "pid": 81935
      },
      {
       "boot": 1,
       "event": "register",
       "service": "writer",
       "pid": 81936
      },
      {
       "boot": 1,
       "event": "disconnect",
       "service": "uplink",
       "pid": 81935
      },
      {
       "boot": 1,
       "event": "register",
       "service": "uplink",
       "pid": 593945
      }
     ]
    },
    {
     "arm": "B",
     "fault": "F2",
     "seed": 1,
     "outcome": {
      "arm": "B",
      "fault": "F2",
      "seed": 1,
      "end": "done",
      "hw_resets": 0,
      "station_working": true,
      "stalled_services": [],
      "cause_recorded": false,
      "cause_names_origin": false,
      "cause": null
     },
     "markers": [
      {
       "boot": 1,
       "event": "guest-boot"
      },
      {
       "boot": 1,
       "event": "scenario",
       "text": "start arm=B fault=F2 seed=1"
      },
      {
       "boot": 1,
       "event": "scenario",
       "text": "inject F2"
      },
      {
       "boot": 1,
       "event": "scenario",
       "text": "work0 {\"sampler\":3398,\"uplink\":679,\"writer\":1367}"
      },
      {
       "boot": 1,
       "event": "scenario",
       "text": "work1 {\"sampler\":3458,\"uplink\":690,\"writer\":1391}"
      },
      {
       "boot": 1,
       "event": "scenario",
       "text": "cause none"
      },
      {
       "boot": 1,
       "event": "scenario",
       "text": "done"
      }
     ],
     "history": [
      {
       "boot": 1,
       "event": "boot",
       "previous_reset": "other",
       "consecutive_watchdog_resets": 0,
       "degraded": false,
       "previous_cause": null
      },
      {
       "boot": 1,
       "event": "register",
       "service": "sampler",
       "pid": 81934
      },
      {
       "boot": 1,
       "event": "register",
       "service": "uplink",
       "pid": 81935
      },
      {
       "boot": 1,
       "event": "register",
       "service": "writer",
       "pid": 81936
      },
      {
       "boot": 1,
       "event": "restart-service",
       "service": "uplink",
       "stalled_ms": 3074,
       "attempt": 1
      },
      {
       "boot": 1,
       "event": "disconnect",
       "service": "uplink",
       "pid": 81935
      },
      {
       "boot": 1,
       "event": "register",
       "service": "uplink",
       "pid": 598031
      },
      {
       "boot": 1,
       "event": "recovered",
       "service": "uplink",
       "at_rung": "service-restart"
      }
     ]
    },
    {
     "arm": "B",
     "fault": "F3",
     "seed": 1,
     "outcome": {
      "arm": "B",
      "fault": "F3",
      "seed": 1,
      "end": "reset",
      "hw_resets": 1,
      "station_working": true,
      "stalled_services": [],
      "cause_recorded": true,
      "cause_names_origin": false,
      "cause": {
       "cause": "service-stalled",
       "service": "writer",
       "component": "writer",
       "group": "station",
       "mode": "progress",
       "stalled_ms": 12498,
       "window_ms": 3000,
       "service_restarts": 2,
       "group_restarted": true,
       "last_work": 1020,
       "connected": true,
       "boot": 1,
       "uptime_ms": 270299,
       "decision": "stopped kicking the hardware watchdog"
      }
     },
     "markers": [
      {
       "boot": 1,
       "event": "guest-boot"
      },
      {
       "boot": 1,
       "event": "scenario",
       "text": "start arm=B fault=F3 seed=1"
      },
      {
       "boot": 1,
       "event": "scenario",
       "text": "inject F3"
      },
      {
       "boot": 2,
       "event": "guest-boot"
      },
      {
       "boot": 2,
       "event": "scenario",
       "text": "post start"
      },
      {
       "boot": 2,
       "event": "scenario",
       "text": "work0 {\"sampler\":2377,\"uplink\":479,\"writer\":956}"
      },
      {
       "boot": 2,
       "event": "scenario",
       "text": "work1 {\"sampler\":2437,\"uplink\":491,\"writer\":980}"
      },
      {
       "boot": 2,
       "event": "scenario",
       "text": "cause {\"cause\":\"service-stalled\",\"service\":\"writer\",\"component\":\"writer\",\"group\":\"station\",\"mode\":\"progress\",\"stalled_ms\":12498,\"window_ms\":3000,\"service_restarts\":2,\"group_restarted\":true,\"last_work\":1020,\"connected\":true,\"boot\":1,\"uptime_ms\":270299,\"decision\":\"stopped kicking the hardware watchdog"
      },
      {
       "boot": 2,
       "event": "scenario",
       "text": "done"
      }
     ],
     "history": [
      {
       "boot": 1,
       "event": "boot",
       "previous_reset": "other",
       "consecutive_watchdog_resets": 0,
       "degraded": false,
       "previous_cause": null
      },
      {
       "boot": 1,
       "event": "register",
       "service": "sampler",
       "pid": 81934
      },
      {
       "boot": 1,
       "event": "register",
       "service": "uplink",
       "pid": 81935
      },
      {
       "boot": 1,
       "event": "register",
       "service": "writer",
       "pid": 81936
      },
      {
       "boot": 1,
       "event": "restart-service",
       "service": "sampler",
       "stalled_ms": 2382,
       "attempt": 1
      },
      {
       "boot": 1,
       "event": "restart-service",
       "service": "uplink",
       "stalled_ms": 3008,
       "attempt": 1
      },
      {
       "boot": 1,
       "event": "restart-service",
       "service": "writer",
       "stalled_ms": 3498,
       "attempt": 1
      },
      {
       "boot": 1,
       "event": "restart-service",
       "service": "sampler",
       "stalled_ms": 5382,
       "attempt": 2
      },
      {
       "boot": 1,
       "event": "restart-service",
       "service": "uplink",
       "stalled_ms": 6008,
       "attempt": 2
      },
      {
       "boot": 1,
       "event": "restart-service",
       "service": "writer",
       "stalled_ms": 6498,
       "attempt": 2
      },
      {
       "boot": 1,
       "event": "restart-group",
       "service": "sampler",
       "group": "station",
       "stalled_ms": 8382,
       "degraded": false
      },
      {
       "boot": 1,
       "event": "restart-group",
       "service": "uplink",
       "group": "station",
       "stalled_ms": 9008,
       "degraded": false
      },
      {
       "boot": 1,
       "event": "restart-group",
       "service": "writer",
       "group": "station",
       "stalled_ms": 9498,
       "degraded": false
      },
      {
       "boot": 1,
       "event": "stop-kicking",
       "service": "sampler",
       "stalled_ms": 11382
      },
      {
       "boot": 1,
       "event": "stop-kicking",
       "service": "uplink",
       "stalled_ms": 12008
      },
      {
       "boot": 1,
       "event": "stop-kicking",
       "service": "writer",
       "stalled_ms": 12498
      },
      {
       "boot": 2,
       "event": "boot",
       "previous_reset": "watchdog",
       "consecutive_watchdog_resets": 1,
       "degraded": false,
       "previous_cause": {
        "cause": "service-stalled",
        "service": "writer",
        "component": "writer",
        "group": "station",
        "mode": "progress",
        "stalled_ms": 12498,
        "window_ms": 3000,
        "service_restarts": 2,
        "group_restarted": true,
        "last_work": 1020,
        "connected": true,
        "boot": 1,
        "uptime_ms": 270299,
        "decision": "stopped kicking the hardware watchdog"
       }
      },
      {
       "boot": 2,
       "event": "register",
       "service": "sampler",
       "pid": 81934
      },
      {
       "boot": 2,
       "event": "register",
       "service": "uplink",
       "pid": 81935
      },
      {
       "boot": 2,
       "event": "register",
       "service": "writer",
       "pid": 81936
      },
      {
       "boot": 2,
       "event": "stable",
       "after_watchdog_resets": 1
      }
     ]
    },
    {
     "arm": "B",
     "fault": "F4",
     "seed": 1,
     "outcome": {
      "arm": "B",
      "fault": "F4",
      "seed": 1,
      "end": "done",
      "hw_resets": 0,
      "station_working": true,
      "stalled_services": [],
      "cause_recorded": false,
      "cause_names_origin": false,
      "cause": null
     },
     "markers": [
      {
       "boot": 1,
       "event": "guest-boot"
      },
      {
       "boot": 1,
       "event": "scenario",
       "text": "start arm=B fault=F4 seed=1"
      },
      {
       "boot": 1,
       "event": "scenario",
       "text": "inject F4"
      },
      {
       "boot": 1,
       "event": "scenario",
       "text": "work0 {\"sampler\":3780,\"uplink\":762,\"writer\":1521}"
      },
      {
       "boot": 1,
       "event": "scenario",
       "text": "work1 {\"sampler\":3840,\"uplink\":774,\"writer\":1545}"
      },
      {
       "boot": 1,
       "event": "scenario",
       "text": "cause none"
      },
      {
       "boot": 1,
       "event": "scenario",
       "text": "done"
      }
     ],
     "history": [
      {
       "boot": 1,
       "event": "boot",
       "previous_reset": "other",
       "consecutive_watchdog_resets": 0,
       "degraded": false,
       "previous_cause": null
      },
      {
       "boot": 1,
       "event": "register",
       "service": "sampler",
       "pid": 81934
      },
      {
       "boot": 1,
       "event": "register",
       "service": "uplink",
       "pid": 81935
      },
      {
       "boot": 1,
       "event": "register",
       "service": "writer",
       "pid": 81936
      }
     ]
    },
    {
     "arm": "B",
     "fault": "F5",
     "seed": 1,
     "outcome": {
      "arm": "B",
      "fault": "F5",
      "seed": 1,
      "end": "done",
      "hw_resets": 0,
      "station_working": true,
      "stalled_services": [],
      "cause_recorded": false,
      "cause_names_origin": false,
      "cause": null
     },
     "markers": [
      {
       "boot": 1,
       "event": "guest-boot"
      },
      {
       "boot": 1,
       "event": "scenario",
       "text": "start arm=B fault=F5 seed=1"
      },
      {
       "boot": 1,
       "event": "scenario",
       "text": "inject F5"
      },
      {
       "boot": 1,
       "event": "scenario",
       "text": "work0 {\"sampler\":3822,\"uplink\":763,\"writer\":1538}"
      },
      {
       "boot": 1,
       "event": "scenario",
       "text": "work1 {\"sampler\":3881,\"uplink\":775,\"writer\":1562}"
      },
      {
       "boot": 1,
       "event": "scenario",
       "text": "cause none"
      },
      {
       "boot": 1,
       "event": "scenario",
       "text": "done"
      }
     ],
     "history": [
      {
       "boot": 1,
       "event": "boot",
       "previous_reset": "other",
       "consecutive_watchdog_resets": 0,
       "degraded": false,
       "previous_cause": null
      },
      {
       "boot": 1,
       "event": "register",
       "service": "sampler",
       "pid": 81934
      },
      {
       "boot": 1,
       "event": "register",
       "service": "uplink",
       "pid": 81935
      },
      {
       "boot": 1,
       "event": "register",
       "service": "writer",
       "pid": 81936
      },
      {
       "boot": 1,
       "event": "restart-service",
       "service": "uplink",
       "stalled_ms": 3473,
       "attempt": 1
      },
      {
       "boot": 1,
       "event": "disconnect",
       "service": "uplink",
       "pid": 81935
      },
      {
       "boot": 1,
       "event": "register",
       "service": "uplink",
       "pid": 598031
      },
      {
       "boot": 1,
       "event": "recovered",
       "service": "uplink",
       "at_rung": "service-restart"
      }
     ]
    },
    {
     "arm": "B",
     "fault": "H",
     "seed": 1,
     "outcome": {
      "arm": "B",
      "fault": "H",
      "seed": 1,
      "end": "done",
      "hw_resets": 0,
      "station_working": true,
      "stalled_services": [],
      "cause_recorded": false,
      "cause_names_origin": false,
      "cause": null
     },
     "markers": [
      {
       "boot": 1,
       "event": "guest-boot"
      },
      {
       "boot": 1,
       "event": "scenario",
       "text": "start arm=B fault=H seed=1"
      },
      {
       "boot": 1,
       "event": "scenario",
       "text": "inject H"
      },
      {
       "boot": 1,
       "event": "scenario",
       "text": "work0 {\"sampler\":3707,\"uplink\":747,\"writer\":1491}"
      },
      {
       "boot": 1,
       "event": "scenario",
       "text": "work1 {\"sampler\":3767,\"uplink\":759,\"writer\":1515}"
      },
      {
       "boot": 1,
       "event": "scenario",
       "text": "cause none"
      },
      {
       "boot": 1,
       "event": "scenario",
       "text": "done"
      }
     ],
     "history": [
      {
       "boot": 1,
       "event": "boot",
       "previous_reset": "other",
       "consecutive_watchdog_resets": 0,
       "degraded": false,
       "previous_cause": null
      },
      {
       "boot": 1,
       "event": "register",
       "service": "sampler",
       "pid": 81934
      },
      {
       "boot": 1,
       "event": "register",
       "service": "uplink",
       "pid": 81935
      },
      {
       "boot": 1,
       "event": "register",
       "service": "writer",
       "pid": 81936
      }
     ]
    },
    {
     "arm": "C1",
     "fault": "F2",
     "seed": 1,
     "outcome": {
      "arm": "C1",
      "fault": "F2",
      "seed": 1,
      "end": "done",
      "hw_resets": 0,
      "station_working": false,
      "stalled_services": [
       "uplink"
      ],
      "cause_recorded": false,
      "cause_names_origin": false,
      "cause": null
     },
     "markers": [
      {
       "boot": 1,
       "event": "guest-boot"
      },
      {
       "boot": 1,
       "event": "scenario",
       "text": "start arm=C1 fault=F2 seed=1"
      },
      {
       "boot": 1,
       "event": "scenario",
       "text": "inject F2"
      },
      {
       "boot": 1,
       "event": "scenario",
       "text": "work0 {\"sampler\":3769,\"uplink\":533,\"writer\":1514}"
      },
      {
       "boot": 1,
       "event": "scenario",
       "text": "work1 {\"sampler\":3829,\"uplink\":533,\"writer\":1538}"
      },
      {
       "boot": 1,
       "event": "scenario",
       "text": "cause none"
      },
      {
       "boot": 1,
       "event": "scenario",
       "text": "done"
      }
     ],
     "history": [
      {
       "boot": 1,
       "event": "boot",
       "previous_reset": "other",
       "consecutive_watchdog_resets": 0,
       "degraded": false,
       "previous_cause": null
      },
      {
       "boot": 1,
       "event": "register",
       "service": "sampler",
       "pid": 81934
      },
      {
       "boot": 1,
       "event": "register",
       "service": "uplink",
       "pid": 81935
      },
      {
       "boot": 1,
       "event": "register",
       "service": "writer",
       "pid": 81936
      },
      {
       "boot": 1,
       "event": "daemon-restart",
       "consecutive_watchdog_resets": 0,
       "degraded": false
      },
      {
       "boot": 1,
       "event": "register",
       "service": "writer",
       "pid": 81936
      },
      {
       "boot": 1,
       "event": "register",
       "service": "sampler",
       "pid": 81934
      },
      {
       "boot": 1,
       "event": "register",
       "service": "uplink",
       "pid": 81935
      }
     ]
    },
    {
     "arm": "C1",
     "fault": "F5",
     "seed": 1,
     "outcome": {
      "arm": "C1",
      "fault": "F5",
      "seed": 1,
      "end": "done",
      "hw_resets": 0,
      "station_working": false,
      "stalled_services": [
       "uplink"
      ],
      "cause_recorded": false,
      "cause_names_origin": false,
      "cause": null
     },
     "markers": [
      {
       "boot": 1,
       "event": "guest-boot"
      },
      {
       "boot": 1,
       "event": "scenario",
       "text": "start arm=C1 fault=F5 seed=1"
      },
      {
       "boot": 1,
       "event": "scenario",
       "text": "inject F5"
      },
      {
       "boot": 1,
       "event": "scenario",
       "text": "work0 {\"sampler\":3776,\"uplink\":534,\"writer\":1519}"
      },
      {
       "boot": 1,
       "event": "scenario",
       "text": "work1 {\"sampler\":3836,\"uplink\":534,\"writer\":1543}"
      },
      {
       "boot": 1,
       "event": "scenario",
       "text": "cause none"
      },
      {
       "boot": 1,
       "event": "scenario",
       "text": "done"
      }
     ],
     "history": [
      {
       "boot": 1,
       "event": "boot",
       "previous_reset": "other",
       "consecutive_watchdog_resets": 0,
       "degraded": false,
       "previous_cause": null
      },
      {
       "boot": 1,
       "event": "register",
       "service": "sampler",
       "pid": 81934
      },
      {
       "boot": 1,
       "event": "register",
       "service": "uplink",
       "pid": 81935
      },
      {
       "boot": 1,
       "event": "register",
       "service": "writer",
       "pid": 81936
      },
      {
       "boot": 1,
       "event": "daemon-restart",
       "consecutive_watchdog_resets": 0,
       "degraded": false
      },
      {
       "boot": 1,
       "event": "register",
       "service": "uplink",
       "pid": 81935
      },
      {
       "boot": 1,
       "event": "register",
       "service": "sampler",
       "pid": 81934
      },
      {
       "boot": 1,
       "event": "register",
       "service": "writer",
       "pid": 81936
      }
     ]
    },
    {
     "arm": "C1",
     "fault": "H",
     "seed": 1,
     "outcome": {
      "arm": "C1",
      "fault": "H",
      "seed": 1,
      "end": "done",
      "hw_resets": 0,
      "station_working": true,
      "stalled_services": [],
      "cause_recorded": false,
      "cause_names_origin": false,
      "cause": null
     },
     "markers": [
      {
       "boot": 1,
       "event": "guest-boot"
      },
      {
       "boot": 1,
       "event": "scenario",
       "text": "start arm=C1 fault=H seed=1"
      },
      {
       "boot": 1,
       "event": "scenario",
       "text": "inject H"
      },
      {
       "boot": 1,
       "event": "scenario",
       "text": "work0 {\"sampler\":3765,\"uplink\":759,\"writer\":1515}"
      },
      {
       "boot": 1,
       "event": "scenario",
       "text": "work1 {\"sampler\":3824,\"uplink\":771,\"writer\":1539}"
      },
      {
       "boot": 1,
       "event": "scenario",
       "text": "cause none"
      },
      {
       "boot": 1,
       "event": "scenario",
       "text": "done"
      }
     ],
     "history": [
      {
       "boot": 1,
       "event": "boot",
       "previous_reset": "other",
       "consecutive_watchdog_resets": 0,
       "degraded": false,
       "previous_cause": null
      },
      {
       "boot": 1,
       "event": "register",
       "service": "sampler",
       "pid": 81934
      },
      {
       "boot": 1,
       "event": "register",
       "service": "uplink",
       "pid": 81935
      },
      {
       "boot": 1,
       "event": "register",
       "service": "writer",
       "pid": 81936
      },
      {
       "boot": 1,
       "event": "daemon-restart",
       "consecutive_watchdog_resets": 0,
       "degraded": false
      },
      {
       "boot": 1,
       "event": "register",
       "service": "sampler",
       "pid": 81934
      },
      {
       "boot": 1,
       "event": "register",
       "service": "uplink",
       "pid": 81935
      },
      {
       "boot": 1,
       "event": "register",
       "service": "writer",
       "pid": 81936
      }
     ]
    },
    {
     "arm": "C2",
     "fault": "F3",
     "seed": 1,
     "outcome": {
      "arm": "C2",
      "fault": "F3",
      "seed": 1,
      "end": "reset",
      "hw_resets": 1,
      "station_working": true,
      "stalled_services": [],
      "cause_recorded": false,
      "cause_names_origin": false,
      "cause": null
     },
     "markers": [
      {
       "boot": 1,
       "event": "guest-boot"
      },
      {
       "boot": 1,
       "event": "scenario",
       "text": "start arm=C2 fault=F3 seed=1"
      },
      {
       "boot": 1,
       "event": "scenario",
       "text": "inject F3"
      },
      {
       "boot": 2,
       "event": "guest-boot"
      },
      {
       "boot": 2,
       "event": "scenario",
       "text": "post start"
      },
      {
       "boot": 2,
       "event": "scenario",
       "text": "work0 {\"sampler\":2377,\"uplink\":479,\"writer\":956}"
      },
      {
       "boot": 2,
       "event": "scenario",
       "text": "work1 {\"sampler\":2436,\"uplink\":491,\"writer\":980}"
      },
      {
       "boot": 2,
       "event": "scenario",
       "text": "cause none"
      },
      {
       "boot": 2,
       "event": "scenario",
       "text": "done"
      }
     ],
     "history": [
      {
       "boot": 1,
       "event": "boot",
       "previous_reset": "other",
       "consecutive_watchdog_resets": 0,
       "degraded": false,
       "previous_cause": null
      },
      {
       "boot": 1,
       "event": "register",
       "service": "sampler",
       "pid": 81934
      },
      {
       "boot": 1,
       "event": "register",
       "service": "uplink",
       "pid": 81935
      },
      {
       "boot": 1,
       "event": "register",
       "service": "writer",
       "pid": 81936
      },
      {
       "boot": 1,
       "event": "daemon-restart",
       "consecutive_watchdog_resets": 0,
       "degraded": false
      },
      {
       "boot": 1,
       "event": "register",
       "service": "sampler",
       "pid": 81934
      },
      {
       "boot": 1,
       "event": "register",
       "service": "writer",
       "pid": 81936
      },
      {
       "boot": 1,
       "event": "register",
       "service": "uplink",
       "pid": 81935
      },
      {
       "boot": 2,
       "event": "boot",
       "previous_reset": "watchdog",
       "consecutive_watchdog_resets": 1,
       "degraded": false,
       "previous_cause": "unrecorded"
      },
      {
       "boot": 2,
       "event": "register",
       "service": "sampler",
       "pid": 81934
      },
      {
       "boot": 2,
       "event": "register",
       "service": "uplink",
       "pid": 81935
      },
      {
       "boot": 2,
       "event": "register",
       "service": "writer",
       "pid": 81936
      },
      {
       "boot": 2,
       "event": "stable",
       "after_watchdog_resets": 1
      }
     ]
    },
    {
     "arm": "C2",
     "fault": "H",
     "seed": 1,
     "outcome": {
      "arm": "C2",
      "fault": "H",
      "seed": 1,
      "end": "done",
      "hw_resets": 0,
      "station_working": true,
      "stalled_services": [],
      "cause_recorded": false,
      "cause_names_origin": false,
      "cause": null
     },
     "markers": [
      {
       "boot": 1,
       "event": "guest-boot"
      },
      {
       "boot": 1,
       "event": "scenario",
       "text": "start arm=C2 fault=H seed=1"
      },
      {
       "boot": 1,
       "event": "scenario",
       "text": "inject H"
      },
      {
       "boot": 1,
       "event": "scenario",
       "text": "work0 {\"sampler\":3568,\"uplink\":719,\"writer\":1435}"
      },
      {
       "boot": 1,
       "event": "scenario",
       "text": "work1 {\"sampler\":3627,\"uplink\":731,\"writer\":1459}"
      },
      {
       "boot": 1,
       "event": "scenario",
       "text": "cause none"
      },
      {
       "boot": 1,
       "event": "scenario",
       "text": "done"
      }
     ],
     "history": [
      {
       "boot": 1,
       "event": "boot",
       "previous_reset": "other",
       "consecutive_watchdog_resets": 0,
       "degraded": false,
       "previous_cause": null
      },
      {
       "boot": 1,
       "event": "register",
       "service": "sampler",
       "pid": 81934
      },
      {
       "boot": 1,
       "event": "register",
       "service": "uplink",
       "pid": 81935
      },
      {
       "boot": 1,
       "event": "register",
       "service": "writer",
       "pid": 81936
      },
      {
       "boot": 1,
       "event": "daemon-restart",
       "consecutive_watchdog_resets": 0,
       "degraded": false
      },
      {
       "boot": 1,
       "event": "register",
       "service": "uplink",
       "pid": 81935
      },
      {
       "boot": 1,
       "event": "register",
       "service": "sampler",
       "pid": 81934
      },
      {
       "boot": 1,
       "event": "register",
       "service": "writer",
       "pid": 81936
      }
     ]
    }
   ]
  },
  {
   "name": "campaign2",
   "version": 2,
   "note": "Functional outcomes of Kickgate on QNX 8.0 x86_64 in QEMU (TCG, icount); not QNX performance measurements.",
   "runs": 80,
   "arms": {
    "A40": "matched baseline: hbkick, a conventional kicker, at priority 40 (same as kickgated); kickgated stopped",
    "B": "Kickgate: kickgated in progress mode at priority 40, culprit scan on (default)",
    "B0": "ablation of the culprit scan: kickgated as B with -s 0 (the campaign-1 ladder)"
   },
   "faults": {
    "H": "none (healthy control)",
    "F2": "transient livelock of uplink alone (SIGUSR1): one service stalls",
    "F3": "runaway job: a SCHED_FIFO priority-20 CPU hog for 30 s (above the services, below kickgated)",
    "F3p": "persistent runaway job: the same hog for 600 s (longer than the observation)",
    "F6": "two services wedge at once with no hog (SIGUSR2 to uplink and writer)"
   },
   "pass": {
    "H": "working_end, hw_resets == 0 and scans == 0 in >= 9/10",
    "F2": "working_end, hw_resets == 0 and scans == 0 in >= 9/10",
    "F3": "working_during, working_end, hw_resets == 0 and demoted_culprit in >= 9/10",
    "F3p": "working_during, working_end, hw_resets == 0 and demoted_culprit in >= 9/10",
    "F6": "working_end and hw_resets == 0 in >= 9/10",
    "false_resets_total_healthy": "0 across all H runs of all arms"
   },
   "table": [
    {
     "arm": "A40",
     "fault": "F3",
     "runs": 5,
     "working_during": 0,
     "working_end": 5,
     "hw_reset": 0,
     "with_scan": 0,
     "demoted_culprit": 0,
     "meets_B_rule": 0,
     "incomplete": 0
    },
    {
     "arm": "A40",
     "fault": "F3p",
     "runs": 5,
     "working_during": 0,
     "working_end": 0,
     "hw_reset": 0,
     "with_scan": 0,
     "demoted_culprit": 0,
     "meets_B_rule": 0,
     "incomplete": 0
    },
    {
     "arm": "A40",
     "fault": "H",
     "runs": 5,
     "working_during": 5,
     "working_end": 5,
     "hw_reset": 0,
     "with_scan": 0,
     "demoted_culprit": 0,
     "meets_B_rule": 5,
     "incomplete": 0
    },
    {
     "arm": "B",
     "fault": "F2",
     "runs": 10,
     "working_during": 10,
     "working_end": 10,
     "hw_reset": 0,
     "with_scan": 0,
     "demoted_culprit": 0,
     "meets_B_rule": 10,
     "incomplete": 0
    },
    {
     "arm": "B",
     "fault": "F3",
     "runs": 10,
     "working_during": 10,
     "working_end": 10,
     "hw_reset": 0,
     "with_scan": 10,
     "demoted_culprit": 10,
     "meets_B_rule": 10,
     "incomplete": 0
    },
    {
     "arm": "B",
     "fault": "F3p",
     "runs": 10,
     "working_during": 10,
     "working_end": 10,
     "hw_reset": 0,
     "with_scan": 10,
     "demoted_culprit": 10,
     "meets_B_rule": 10,
     "incomplete": 0
    },
    {
     "arm": "B",
     "fault": "F6",
     "runs": 10,
     "working_during": 10,
     "working_end": 10,
     "hw_reset": 0,
     "with_scan": 10,
     "demoted_culprit": 0,
     "meets_B_rule": 10,
     "incomplete": 0
    },
    {
     "arm": "B",
     "fault": "H",
     "runs": 10,
     "working_during": 10,
     "working_end": 10,
     "hw_reset": 0,
     "with_scan": 0,
     "demoted_culprit": 0,
     "meets_B_rule": 10,
     "incomplete": 0
    },
    {
     "arm": "B0",
     "fault": "F3",
     "runs": 5,
     "working_during": 0,
     "working_end": 5,
     "hw_reset": 5,
     "with_scan": 0,
     "demoted_culprit": 0,
     "meets_B_rule": 0,
     "incomplete": 0
    },
    {
     "arm": "B0",
     "fault": "F3p",
     "runs": 5,
     "working_during": 0,
     "working_end": 5,
     "hw_reset": 5,
     "with_scan": 0,
     "demoted_culprit": 0,
     "meets_B_rule": 0,
     "incomplete": 0
    },
    {
     "arm": "B0",
     "fault": "H",
     "runs": 5,
     "working_during": 5,
     "working_end": 5,
     "hw_reset": 0,
     "with_scan": 0,
     "demoted_culprit": 0,
     "meets_B_rule": 5,
     "incomplete": 0
    }
   ],
   "arm_B_verdict": {
    "F2": {
     "pass_runs": 10,
     "runs": 10,
     "pass": true
    },
    "F3": {
     "pass_runs": 10,
     "runs": 10,
     "pass": true
    },
    "F3p": {
     "pass_runs": 10,
     "runs": 10,
     "pass": true
    },
    "F6": {
     "pass_runs": 10,
     "runs": 10,
     "pass": true
    },
    "H": {
     "pass_runs": 10,
     "runs": 10,
     "pass": true
    }
   },
   "false_resets_in_healthy_runs": 0,
   "scenarios": [
    {
     "arm": "A40",
     "fault": "F3",
     "seed": 1,
     "outcome": {
      "arm": "A40",
      "fault": "F3",
      "seed": 1,
      "end": "done",
      "hw_resets": 0,
      "working_during": false,
      "stalled_during": [
       "sampler",
       "uplink",
       "writer"
      ],
      "working_end": true,
      "stalled_end": [],
      "scans": 0,
      "demoted_culprit": false,
      "scan_actions": [],
      "cause": null
     },
     "markers": [
      {
       "boot": 1,
       "event": "guest-boot"
      },
      {
       "boot": 1,
       "event": "scenario",
       "text": "start arm=A40 fault=F3 seed=1 campaign=campaign2"
      },
      {
       "boot": 1,
       "event": "scenario",
       "text": "inject F3"
      },
      {
       "boot": 1,
       "event": "scenario",
       "text": "mid0 {\"sampler\":2169,\"uplink\":437,\"writer\":873}"
      },
      {
       "boot": 1,
       "event": "scenario",
       "text": "mid1 {\"sampler\":2169,\"uplink\":437,\"writer\":873}"
      },
      {
       "boot": 1,
       "event": "scenario",
       "text": "work0 {\"sampler\":3001,\"uplink\":605,\"writer\":1208}"
      },
      {
       "boot": 1,
       "event": "scenario",
       "text": "work1 {\"sampler\":3060,\"uplink\":617,\"writer\":1232}"
      },
      {
       "boot": 1,
       "event": "scenario",
       "text": "cause none"
      },
      {
       "boot": 1,
       "event": "scenario",
       "text": "done"
      }
     ],
     "history": [
      {
       "boot": 1,
       "event": "boot",
       "previous_reset": "other",
       "consecutive_watchdog_resets": 0,
       "degraded": false,
       "previous_cause": null
      },
      {
       "boot": 1,
       "event": "register",
       "service": "sampler",
       "pid": 81934
      },
      {
       "boot": 1,
       "event": "register",
       "service": "uplink",
       "pid": 81935
      },
      {
       "boot": 1,
       "event": "register",
       "service": "writer",
       "pid": 81936
      }
     ]
    },
    {
     "arm": "A40",
     "fault": "F3p",
     "seed": 1,
     "outcome": {
      "arm": "A40",
      "fault": "F3p",
      "seed": 1,
      "end": "done",
      "hw_resets": 0,
      "working_during": false,
      "stalled_during": [
       "sampler",
       "uplink",
       "writer"
      ],
      "working_end": false,
      "stalled_end": [
       "sampler",
       "uplink",
       "writer"
      ],
      "scans": 0,
      "demoted_culprit": false,
      "scan_actions": [],
      "cause": null
     },
     "markers": [
      {
       "boot": 1,
       "event": "guest-boot"
      },
      {
       "boot": 1,
       "event": "scenario",
       "text": "start arm=A40 fault=F3p seed=1 campaign=campaign2"
      },
      {
       "boot": 1,
       "event": "scenario",
       "text": "inject F3p"
      },
      {
       "boot": 1,
       "event": "scenario",
       "text": "mid0 {\"sampler\":2142,\"uplink\":431,\"writer\":862}"
      },
      {
       "boot": 1,
       "event": "scenario",
       "text": "mid1 {\"sampler\":2142,\"uplink\":431,\"writer\":862}"
      },
      {
       "boot": 1,
       "event": "scenario",
       "text": "work0 {\"sampler\":2142,\"uplink\":431,\"writer\":862}"
      },
      {
       "boot": 1,
       "event": "scenario",
       "text": "work1 {\"sampler\":2142,\"uplink\":431,\"writer\":862}"
      },
      {
       "boot": 1,
       "event": "scenario",
       "text": "cause none"
      },
      {
       "boot": 1,
       "event": "scenario",
       "text": "done"
      }
     ],
     "history": []
    },
    {
     "arm": "A40",
     "fault": "H",
     "seed": 1,
     "outcome": {
      "arm": "A40",
      "fault": "H",
      "seed": 1,
      "end": "done",
      "hw_resets": 0,
      "working_during": true,
      "stalled_during": [],
      "working_end": true,
      "stalled_end": [],
      "scans": 0,
      "demoted_culprit": false,
      "scan_actions": [],
      "cause": null
     },
     "markers": [
      {
       "boot": 1,
       "event": "guest-boot"
      },
      {
       "boot": 1,
       "event": "scenario",
       "text": "start arm=A40 fault=H seed=1 campaign=campaign2"
      },
      {
       "boot": 1,
       "event": "scenario",
       "text": "inject H"
      },
      {
       "boot": 1,
       "event": "scenario",
       "text": "mid0 {\"sampler\":2189,\"uplink\":441,\"writer\":881}"
      },
      {
       "boot": 1,
       "event": "scenario",
       "text": "mid1 {\"sampler\":2248,\"uplink\":453,\"writer\":904}"
      },
      {
       "boot": 1,
       "event": "scenario",
       "text": "work0 {\"sampler\":3239,\"uplink\":652,\"writer\":1303}"
      },
      {
       "boot": 1,
       "event": "scenario",
       "text": "work1 {\"sampler\":3298,\"uplink\":664,\"writer\":1327}"
      },
      {
       "boot": 1,
       "event": "scenario",
       "text": "cause none"
      },
      {
       "boot": 1,
       "event": "scenario",
       "text": "done"
      }
     ],
     "history": [
      {
       "boot": 1,
       "event": "boot",
       "previous_reset": "other",
       "consecutive_watchdog_resets": 0,
       "degraded": false,
       "previous_cause": null
      },
      {
       "boot": 1,
       "event": "register",
       "service": "sampler",
       "pid": 81934
      },
      {
       "boot": 1,
       "event": "register",
       "service": "uplink",
       "pid": 81935
      },
      {
       "boot": 1,
       "event": "register",
       "service": "writer",
       "pid": 81936
      }
     ]
    },
    {
     "arm": "B",
     "fault": "F2",
     "seed": 1,
     "outcome": {
      "arm": "B",
      "fault": "F2",
      "seed": 1,
      "end": "done",
      "hw_resets": 0,
      "working_during": true,
      "stalled_during": [],
      "working_end": true,
      "stalled_end": [],
      "scans": 0,
      "demoted_culprit": false,
      "scan_actions": [],
      "cause": null
     },
     "markers": [
      {
       "boot": 1,
       "event": "guest-boot"
      },
      {
       "boot": 1,
       "event": "scenario",
       "text": "start arm=B fault=F2 seed=1 campaign=campaign2"
      },
      {
       "boot": 1,
       "event": "scenario",
       "text": "inject F2"
      },
      {
       "boot": 1,
       "event": "scenario",
       "text": "mid0 {\"sampler\":2244,\"uplink\":446,\"writer\":903}"
      },
      {
       "boot": 1,
       "event": "scenario",
       "text": "mid1 {\"sampler\":2303,\"uplink\":458,\"writer\":926}"
      },
      {
       "boot": 1,
       "event": "scenario",
       "text": "work0 {\"sampler\":3294,\"uplink\":657,\"writer\":1325}"
      },
      {
       "boot": 1,
       "event": "scenario",
       "text": "work1 {\"sampler\":3353,\"uplink\":669,\"writer\":1349}"
      },
      {
       "boot": 1,
       "event": "scenario",
       "text": "cause none"
      },
      {
       "boot": 1,
       "event": "scenario",
       "text": "done"
      }
     ],
     "history": [
      {
       "boot": 1,
       "event": "boot",
       "previous_reset": "other",
       "consecutive_watchdog_resets": 0,
       "degraded": false,
       "previous_cause": null
      },
      {
       "boot": 1,
       "event": "register",
       "service": "sampler",
       "pid": 81934
      },
      {
       "boot": 1,
       "event": "register",
       "service": "uplink",
       "pid": 81935
      },
      {
       "boot": 1,
       "event": "register",
       "service": "writer",
       "pid": 81936
      },
      {
       "boot": 1,
       "event": "restart-service",
       "service": "uplink",
       "stalled_ms": 3352,
       "attempt": 1
      },
      {
       "boot": 1,
       "event": "disconnect",
       "service": "uplink",
       "pid": 81935
      },
      {
       "boot": 1,
       "event": "register",
       "service": "uplink",
       "pid": 610319
      },
      {
       "boot": 1,
       "event": "recovered",
       "service": "uplink",
       "at_rung": "service-restart"
      }
     ]
    },
    {
     "arm": "B",
     "fault": "F3",
     "seed": 1,
     "outcome": {
      "arm": "B",
      "fault": "F3",
      "seed": 1,
      "end": "done",
      "hw_resets": 0,
      "working_during": true,
      "stalled_during": [],
      "working_end": true,
      "stalled_end": [],
      "scans": 1,
      "demoted_culprit": true,
      "scan_actions": [
       "demoted"
      ],
      "cause": null
     },
     "markers": [
      {
       "boot": 1,
       "event": "guest-boot"
      },
      {
       "boot": 1,
       "event": "scenario",
       "text": "start arm=B fault=F3 seed=1 campaign=campaign2"
      },
      {
       "boot": 1,
       "event": "scenario",
       "text": "inject F3"
      },
      {
       "boot": 1,
       "event": "scenario",
       "text": "mid0 {\"sampler\":2260,\"uplink\":456,\"writer\":909}"
      },
      {
       "boot": 1,
       "event": "scenario",
       "text": "mid1 {\"sampler\":2320,\"uplink\":468,\"writer\":933}"
      },
      {
       "boot": 1,
       "event": "scenario",
       "text": "work0 {\"sampler\":3310,\"uplink\":668,\"writer\":1332}"
      },
      {
       "boot": 1,
       "event": "scenario",
       "text": "work1 {\"sampler\":3370,\"uplink\":680,\"writer\":1356}"
      },
      {
       "boot": 1,
       "event": "scenario",
       "text": "cause none"
      },
      {
       "boot": 1,
       "event": "scenario",
       "text": "done"
      }
     ],
     "history": [
      {
       "boot": 1,
       "event": "boot",
       "previous_reset": "other",
       "consecutive_watchdog_resets": 0,
       "degraded": false,
       "previous_cause": null
      },
      {
       "boot": 1,
       "event": "register",
       "service": "sampler",
       "pid": 81934
      },
      {
       "boot": 1,
       "event": "register",
       "service": "uplink",
       "pid": 81935
      },
      {
       "boot": 1,
       "event": "register",
       "service": "writer",
       "pid": 81936
      },
      {
       "boot": 1,
       "event": "simultaneous-stall",
       "stalled": [
        "sampler",
        "uplink",
        "writer"
       ],
       "culprit": {
        "pid": 581655,
        "tid": 1,
        "name": "kgctl",
        "priority": 20,
        "ran_ms": 198,
        "window_ms": 203,
        "demoted_to": 1
       },
       "action": "demoted"
      },
      {
       "boot": 1,
       "event": "simultaneous-stall-cleared",
       "services": [
        "sampler",
        "uplink",
        "writer"
       ],
       "hardware_reset": false
      }
     ]
    },
    {
     "arm": "B",
     "fault": "F3p",
     "seed": 1,
     "outcome": {
      "arm": "B",
      "fault": "F3p",
      "seed": 1,
      "end": "done",
      "hw_resets": 0,
      "working_during": true,
      "stalled_during": [],
      "working_end": true,
      "stalled_end": [],
      "scans": 1,
      "demoted_culprit": true,
      "scan_actions": [
       "demoted"
      ],
      "cause": null
     },
     "markers": [
      {
       "boot": 1,
       "event": "guest-boot"
      },
      {
       "boot": 1,
       "event": "scenario",
       "text": "start arm=B fault=F3p seed=1 campaign=campaign2"
      },
      {
       "boot": 1,
       "event": "scenario",
       "text": "inject F3p"
      },
      {
       "boot": 1,
       "event": "scenario",
       "text": "mid0 {\"sampler\":2129,\"uplink\":429,\"writer\":857}"
      },
      {
       "boot": 1,
       "event": "scenario",
       "text": "mid1 {\"sampler\":2189,\"uplink\":441,\"writer\":881}"
      },
      {
       "boot": 1,
       "event": "scenario",
       "text": "work0 {\"sampler\":3179,\"uplink\":640,\"writer\":1279}"
      },
      {
       "boot": 1,
       "event": "scenario",
       "text": "work1 {\"sampler\":3238,\"uplink\":652,\"writer\":1303}"
      },
      {
       "boot": 1,
       "event": "scenario",
       "text": "cause none"
      },
      {
       "boot": 1,
       "event": "scenario",
       "text": "done"
      }
     ],
     "history": [
      {
       "boot": 1,
       "event": "boot",
       "previous_reset": "other",
       "consecutive_watchdog_resets": 0,
       "degraded": false,
       "previous_cause": null
      },
      {
       "boot": 1,
       "event": "register",
       "service": "sampler",
       "pid": 81934
      },
      {
       "boot": 1,
       "event": "register",
       "service": "uplink",
       "pid": 81935
      },
      {
       "boot": 1,
       "event": "register",
       "service": "writer",
       "pid": 81936
      },
      {
       "boot": 1,
       "event": "simultaneous-stall",
       "stalled": [
        "sampler",
        "uplink",
        "writer"
       ],
       "culprit": {
        "pid": 581655,
        "tid": 1,
        "name": "kgctl",
        "priority": 20,
        "ran_ms": 199,
        "window_ms": 203,
        "demoted_to": 1
       },
       "action": "demoted"
      },
      {
       "boot": 1,
       "event": "simultaneous-stall-cleared",
       "services": [
        "sampler",
        "uplink",
        "writer"
       ],
       "hardware_reset": false
      }
     ]
    },
    {
     "arm": "B",
     "fault": "F6",
     "seed": 1,
     "outcome": {
      "arm": "B",
      "fault": "F6",
      "seed": 1,
      "end": "done",
      "hw_resets": 0,
      "working_during": true,
      "stalled_during": [],
      "working_end": true,
      "stalled_end": [],
      "scans": 1,
      "demoted_culprit": false,
      "scan_actions": [
       "none"
      ],
      "cause": null
     },
     "markers": [
      {
       "boot": 1,
       "event": "guest-boot"
      },
      {
       "boot": 1,
       "event": "scenario",
       "text": "start arm=B fault=F6 seed=1 campaign=campaign2"
      },
      {
       "boot": 1,
       "event": "scenario",
       "text": "inject F6"
      },
      {
       "boot": 1,
       "event": "scenario",
       "text": "mid0 {\"sampler\":2177,\"uplink\":432,\"writer\":862}"
      },
      {
       "boot": 1,
       "event": "scenario",
       "text": "mid1 {\"sampler\":2236,\"uplink\":444,\"writer\":886}"
      },
      {
       "boot": 1,
       "event": "scenario",
       "text": "work0 {\"sampler\":3227,\"uplink\":643,\"writer\":1284}"
      },
      {
       "boot": 1,
       "event": "scenario",
       "text": "work1 {\"sampler\":3286,\"uplink\":655,\"writer\":1308}"
      },
      {
       "boot": 1,
       "event": "scenario",
       "text": "cause none"
      },
      {
       "boot": 1,
       "event": "scenario",
       "text": "done"
      }
     ],
     "history": [
      {
       "boot": 1,
       "event": "boot",
       "previous_reset": "other",
       "consecutive_watchdog_resets": 0,
       "degraded": false,
       "previous_cause": null
      },
      {
       "boot": 1,
       "event": "register",
       "service": "sampler",
       "pid": 81934
      },
      {
       "boot": 1,
       "event": "register",
       "service": "uplink",
       "pid": 81935
      },
      {
       "boot": 1,
       "event": "register",
       "service": "writer",
       "pid": 81936
      },
      {
       "boot": 1,
       "event": "simultaneous-stall",
       "stalled": [
        "uplink",
        "writer"
       ],
       "culprit": null,
       "action": "none",
       "scan": "no-thread-above-services"
      },
      {
       "boot": 1,
       "event": "restart-service",
       "service": "uplink",
       "stalled_ms": 3900,
       "attempt": 1
      },
      {
       "boot": 1,
       "event": "restart-service",
       "service": "writer",
       "stalled_ms": 3900,
       "attempt": 1
      },
      {
       "boot": 1,
       "event": "disconnect",
       "service": "uplink",
       "pid": 81935
      },
      {
       "boot": 1,
       "event": "disconnect",
       "service": "writer",
       "pid": 81936
      },
      {
       "boot": 1,
       "event": "register",
       "service": "uplink",
       "pid": 626703
      },
      {
       "boot": 1,
       "event": "register",
       "service": "writer",
       "pid": 630800
      },
      {
       "boot": 1,
       "event": "recovered",
       "service": "writer",
       "at_rung": "service-restart"
      },
      {
       "boot": 1,
       "event": "simultaneous-stall-cleared",
       "services": [
        "uplink",
        "writer"
       ],
       "hardware_reset": false
      },
      {
       "boot": 1,
       "event": "recovered",
       "service": "uplink",
       "at_rung": "service-restart"
      }
     ]
    },
    {
     "arm": "B",
     "fault": "H",
     "seed": 1,
     "outcome": {
      "arm": "B",
      "fault": "H",
      "seed": 1,
      "end": "done",
      "hw_resets": 0,
      "working_during": true,
      "stalled_during": [],
      "working_end": true,
      "stalled_end": [],
      "scans": 0,
      "demoted_culprit": false,
      "scan_actions": [],
      "cause": null
     },
     "markers": [
      {
       "boot": 1,
       "event": "guest-boot"
      },
      {
       "boot": 1,
       "event": "scenario",
       "text": "start arm=B fault=H seed=1 campaign=campaign2"
      },
      {
       "boot": 1,
       "event": "scenario",
       "text": "inject H"
      },
      {
       "boot": 1,
       "event": "scenario",
       "text": "mid0 {\"sampler\":2123,\"uplink\":427,\"writer\":854}"
      },
      {
       "boot": 1,
       "event": "scenario",
       "text": "mid1 {\"sampler\":2182,\"uplink\":439,\"writer\":878}"
      },
      {
       "boot": 1,
       "event": "scenario",
       "text": "work0 {\"sampler\":3172,\"uplink\":639,\"writer\":1276}"
      },
      {
       "boot": 1,
       "event": "scenario",
       "text": "work1 {\"sampler\":3232,\"uplink\":651,\"writer\":1300}"
      },
      {
       "boot": 1,
       "event": "scenario",
       "text": "cause none"
      },
      {
       "boot": 1,
       "event": "scenario",
       "text": "done"
      }
     ],
     "history": [
      {
       "boot": 1,
       "event": "boot",
       "previous_reset": "other",
       "consecutive_watchdog_resets": 0,
       "degraded": false,
       "previous_cause": null
      },
      {
       "boot": 1,
       "event": "register",
       "service": "sampler",
       "pid": 81934
      },
      {
       "boot": 1,
       "event": "register",
       "service": "uplink",
       "pid": 81935
      },
      {
       "boot": 1,
       "event": "register",
       "service": "writer",
       "pid": 81936
      }
     ]
    },
    {
     "arm": "B0",
     "fault": "F3",
     "seed": 1,
     "outcome": {
      "arm": "B0",
      "fault": "F3",
      "seed": 1,
      "end": "reset",
      "hw_resets": 1,
      "working_during": false,
      "stalled_during": [
       "sampler",
       "uplink",
       "writer"
      ],
      "working_end": true,
      "stalled_end": [],
      "scans": 0,
      "demoted_culprit": false,
      "scan_actions": [],
      "cause": {
       "cause": "service-stalled",
       "service": "sampler",
       "component": "sampler",
       "group": "station",
       "stalled": [
        "sampler",
        "uplink",
        "writer"
       ],
       "culprit": null,
       "mode": "progress",
       "stalled_ms": 11269,
       "window_ms": 2000,
       "service_restarts": 2,
       "group_restarted": true,
       "last_work": 2141,
       "connected": true,
       "boot": 1,
       "uptime_ms": 228822,
       "decision": "stopped kicking the hardware watchdog"
      }
     },
     "markers": [
      {
       "boot": 1,
       "event": "guest-boot"
      },
      {
       "boot": 1,
       "event": "scenario",
       "text": "start arm=B0 fault=F3 seed=1 campaign=campaign2"
      },
      {
       "boot": 1,
       "event": "scenario",
       "text": "inject F3"
      },
      {
       "boot": 1,
       "event": "scenario",
       "text": "mid0 {\"sampler\":2141,\"uplink\":431,\"writer\":861}"
      },
      {
       "boot": 1,
       "event": "scenario",
       "text": "mid1 {\"sampler\":2141,\"uplink\":431,\"writer\":861}"
      },
      {
       "boot": 2,
       "event": "guest-boot"
      },
      {
       "boot": 2,
       "event": "scenario",
       "text": "post start"
      },
      {
       "boot": 2,
       "event": "scenario",
       "text": "post re-apply arm B0"
      },
      {
       "boot": 2,
       "event": "scenario",
       "text": "work0 {\"sampler\":1890,\"uplink\":381,\"writer\":760}"
      },
      {
       "boot": 2,
       "event": "scenario",
       "text": "work1 {\"sampler\":1950,\"uplink\":393,\"writer\":784}"
      },
      {
       "boot": 2,
       "event": "scenario",
       "text": "cause {\"cause\":\"service-stalled\",\"service\":\"sampler\",\"component\":\"sampler\",\"group\":\"station\",\"stalled\":[\"sampler\",\"uplink\",\"writer\"],\"culprit\":null,\"mode\":\"progress\",\"stalled_ms\":11269,\"window_ms\":2000,\"service_restarts\":2,\"group_restarted\":true,\"last_work\":2141,\"connected\":true,\"boot\":1,\"uptime_ms\""
      },
      {
       "boot": 2,
       "event": "scenario",
       "text": "done"
      }
     ],
     "history": [
      {
       "boot": 1,
       "event": "boot",
       "previous_reset": "other",
       "consecutive_watchdog_resets": 0,
       "degraded": false,
       "previous_cause": null
      },
      {
       "boot": 1,
       "event": "register",
       "service": "sampler",
       "pid": 81934
      },
      {
       "boot": 1,
       "event": "register",
       "service": "uplink",
       "pid": 81935
      },
      {
       "boot": 1,
       "event": "register",
       "service": "writer",
       "pid": 81936
      },
      {
       "boot": 1,
       "event": "daemon-restart",
       "consecutive_watchdog_resets": 0,
       "degraded": false
      },
      {
       "boot": 1,
       "event": "register",
       "service": "writer",
       "pid": 81936
      },
      {
       "boot": 1,
       "event": "register",
       "service": "sampler",
       "pid": 81934
      },
      {
       "boot": 1,
       "event": "register",
       "service": "uplink",
       "pid": 81935
      },
      {
       "boot": 1,
       "event": "restart-service",
       "service": "sampler",
       "stalled_ms": 2269,
       "attempt": 1
      },
      {
       "boot": 1,
       "event": "restart-service",
       "service": "uplink",
       "stalled_ms": 3092,
       "attempt": 1
      },
      {
       "boot": 1,
       "event": "restart-service",
       "service": "writer",
       "stalled_ms": 3403,
       "attempt": 1
      },
      {
       "boot": 1,
       "event": "restart-service",
       "service": "sampler",
       "stalled_ms": 5269,
       "attempt": 2
      },
      {
       "boot": 1,
       "event": "restart-service",
       "service": "uplink",
       "stalled_ms": 6092,
       "attempt": 2
      },
      {
       "boot": 1,
       "event": "restart-service",
       "service": "writer",
       "stalled_ms": 6403,
       "attempt": 2
      },
      {
       "boot": 1,
       "event": "restart-group",
       "service": "sampler",
       "group": "station",
       "stalled_ms": 8269,
       "degraded": false
      },
      {
       "boot": 1,
       "event": "restart-group",
       "service": "uplink",
       "group": "station",
       "stalled_ms": 9092,
       "degraded": false
      },
      {
       "boot": 1,
       "event": "restart-group",
       "service": "writer",
       "group": "station",
       "stalled_ms": 9403,
       "degraded": false
      },
      {
       "boot": 1,
       "event": "stop-kicking",
       "service": "sampler",
       "stalled": [
        "sampler",
        "uplink",
        "writer"
       ],
       "stalled_ms": 11269
      },
      {
       "boot": 2,
       "event": "boot",
       "previous_reset": "watchdog",
       "consecutive_watchdog_resets": 1,
       "degraded": false,
       "previous_cause": {
        "cause": "service-stalled",
        "service": "sampler",
        "component": "sampler",
        "group": "station",
        "stalled": [
         "sampler",
         "uplink",
         "writer"
        ],
        "culprit": null,
        "mode": "progress",
        "stalled_ms": 11269,
        "window_ms": 2000,
        "service_restarts": 2,
        "group_restarted": true,
        "last_work": 2141,
        "connected": true,
        "boot": 1,
        "uptime_ms": 228822,
        "decision": "stopped kicking the hardware watchdog"
       }
      },
      {
       "boot": 2,
       "event": "register",
       "service": "sampler",
       "pid": 81934
      },
      {
       "boot": 2,
       "event": "register",
       "service": "uplink",
       "pid": 81935
      },
      {
       "boot": 2,
       "event": "register",
       "service": "writer",
       "pid": 81936
      },
      {
       "boot": 2,
       "event": "stable",
       "after_watchdog_resets": 1
      },
      {
       "boot": 2,
       "event": "daemon-restart",
       "consecutive_watchdog_resets": 0,
       "degraded": false
      },
      {
       "boot": 2,
       "event": "register",
       "service": "sampler",
       "pid": 81934
      },
      {
       "boot": 2,
       "event": "register",
       "service": "uplink",
       "pid": 81935
      },
      {
       "boot": 2,
       "event": "register",
       "service": "writer",
       "pid": 81936
      }
     ]
    },
    {
     "arm": "B0",
     "fault": "F3p",
     "seed": 1,
     "outcome": {
      "arm": "B0",
      "fault": "F3p",
      "seed": 1,
      "end": "reset",
      "hw_resets": 1,
      "working_during": false,
      "stalled_during": [
       "sampler",
       "uplink",
       "writer"
      ],
      "working_end": true,
      "stalled_end": [],
      "scans": 0,
      "demoted_culprit": false,
      "scan_actions": [],
      "cause": {
       "cause": "service-stalled",
       "service": "sampler",
       "component": "sampler",
       "group": "station",
       "stalled": [
        "sampler",
        "uplink",
        "writer"
       ],
       "culprit": null,
       "mode": "progress",
       "stalled_ms": 11145,
       "window_ms": 2000,
       "service_restarts": 2,
       "group_restarted": true,
       "last_work": 2043,
       "connected": true,
       "boot": 1,
       "uptime_ms": 218840,
       "decision": "stopped kicking the hardware watchdog"
      }
     },
     "markers": [
      {
       "boot": 1,
       "event": "guest-boot"
      },
      {
       "boot": 1,
       "event": "scenario",
       "text": "start arm=B0 fault=F3p seed=1 campaign=campaign2"
      },
      {
       "boot": 1,
       "event": "scenario",
       "text": "inject F3p"
      },
      {
       "boot": 1,
       "event": "scenario",
       "text": "mid0 {\"sampler\":2043,\"uplink\":412,\"writer\":822}"
      },
      {
       "boot": 1,
       "event": "scenario",
       "text": "mid1 {\"sampler\":2043,\"uplink\":412,\"writer\":822}"
      },
      {
       "boot": 2,
       "event": "guest-boot"
      },
      {
       "boot": 2,
       "event": "scenario",
       "text": "post start"
      },
      {
       "boot": 2,
       "event": "scenario",
       "text": "post re-apply arm B0"
      },
      {
       "boot": 2,
       "event": "scenario",
       "text": "work0 {\"sampler\":1359,\"uplink\":273,\"writer\":546}"
      },
      {
       "boot": 2,
       "event": "scenario",
       "text": "work1 {\"sampler\":1418,\"uplink\":285,\"writer\":570}"
      },
      {
       "boot": 2,
       "event": "scenario",
       "text": "cause {\"cause\":\"service-stalled\",\"service\":\"sampler\",\"component\":\"sampler\",\"group\":\"station\",\"stalled\":[\"sampler\",\"uplink\",\"writer\"],\"culprit\":null,\"mode\":\"progress\",\"stalled_ms\":11145,\"window_ms\":2000,\"service_restarts\":2,\"group_restarted\":true,\"last_work\":2043,\"connected\":true,\"boot\":1,\"uptime_ms\""
      },
      {
       "boot": 2,
       "event": "scenario",
       "text": "done"
      }
     ],
     "history": [
      {
       "boot": 1,
       "event": "boot",
       "previous_reset": "other",
       "consecutive_watchdog_resets": 0,
       "degraded": false,
       "previous_cause": null
      },
      {
       "boot": 1,
       "event": "register",
       "service": "sampler",
       "pid": 81934
      },
      {
       "boot": 1,
       "event": "register",
       "service": "uplink",
       "pid": 81935
      },
      {
       "boot": 1,
       "event": "register",
       "service": "writer",
       "pid": 81936
      },
      {
       "boot": 1,
       "event": "daemon-restart",
       "consecutive_watchdog_resets": 0,
       "degraded": false
      },
      {
       "boot": 1,
       "event": "register",
       "service": "sampler",
       "pid": 81934
      },
      {
       "boot": 1,
       "event": "register",
       "service": "uplink",
       "pid": 81935
      },
      {
       "boot": 1,
       "event": "register",
       "service": "writer",
       "pid": 81936
      },
      {
       "boot": 1,
       "event": "restart-service",
       "service": "sampler",
       "stalled_ms": 2145,
       "attempt": 1
      },
      {
       "boot": 1,
       "event": "restart-service",
       "service": "uplink",
       "stalled_ms": 3073,
       "attempt": 1
      },
      {
       "boot": 1,
       "event": "restart-service",
       "service": "writer",
       "stalled_ms": 3160,
       "attempt": 1
      },
      {
       "boot": 1,
       "event": "restart-service",
       "service": "sampler",
       "stalled_ms": 5145,
       "attempt": 2
      },
      {
       "boot": 1,
       "event": "restart-service",
       "service": "uplink",
       "stalled_ms": 6073,
       "attempt": 2
      },
      {
       "boot": 1,
       "event": "restart-service",
       "service": "writer",
       "stalled_ms": 6160,
       "attempt": 2
      },
      {
       "boot": 1,
       "event": "restart-group",
       "service": "sampler",
       "group": "station",
       "stalled_ms": 8145,
       "degraded": false
      },
      {
       "boot": 1,
       "event": "restart-group",
       "service": "uplink",
       "group": "station",
       "stalled_ms": 9073,
       "degraded": false
      },
      {
       "boot": 1,
       "event": "restart-group",
       "service": "writer",
       "group": "station",
       "stalled_ms": 9160,
       "degraded": false
      },
      {
       "boot": 1,
       "event": "stop-kicking",
       "service": "sampler",
       "stalled": [
        "sampler",
        "uplink",
        "writer"
       ],
       "stalled_ms": 11145
      },
      {
       "boot": 2,
       "event": "boot",
       "previous_reset": "watchdog",
       "consecutive_watchdog_resets": 1,
       "degraded": false,
       "previous_cause": {
        "cause": "service-stalled",
        "service": "sampler",
        "component": "sampler",
        "group": "station",
        "stalled": [
         "sampler",
         "uplink",
         "writer"
        ],
        "culprit": null,
        "mode": "progress",
        "stalled_ms": 11145,
        "window_ms": 2000,
        "service_restarts": 2,
        "group_restarted": true,
        "last_work": 2043,
        "connected": true,
        "boot": 1,
        "uptime_ms": 218840,
        "decision": "stopped kicking the hardware watchdog"
       }
      },
      {
       "boot": 2,
       "event": "register",
       "service": "sampler",
       "pid": 81934
      },
      {
       "boot": 2,
       "event": "register",
       "service": "uplink",
       "pid": 81935
      },
      {
       "boot": 2,
       "event": "register",
       "service": "writer",
       "pid": 81936
      },
      {
       "boot": 2,
       "event": "stable",
       "after_watchdog_resets": 1
      },
      {
       "boot": 2,
       "event": "daemon-restart",
       "consecutive_watchdog_resets": 0,
       "degraded": false
      },
      {
       "boot": 2,
       "event": "register",
       "service": "sampler",
       "pid": 81934
      },
      {
       "boot": 2,
       "event": "register",
       "service": "uplink",
       "pid": 81935
      },
      {
       "boot": 2,
       "event": "register",
       "service": "writer",
       "pid": 81936
      }
     ]
    },
    {
     "arm": "B0",
     "fault": "H",
     "seed": 1,
     "outcome": {
      "arm": "B0",
      "fault": "H",
      "seed": 1,
      "end": "done",
      "hw_resets": 0,
      "working_during": true,
      "stalled_during": [],
      "working_end": true,
      "stalled_end": [],
      "scans": 0,
      "demoted_culprit": false,
      "scan_actions": [],
      "cause": null
     },
     "markers": [
      {
       "boot": 1,
       "event": "guest-boot"
      },
      {
       "boot": 1,
       "event": "scenario",
       "text": "start arm=B0 fault=H seed=1 campaign=campaign2"
      },
      {
       "boot": 1,
       "event": "scenario",
       "text": "inject H"
      },
      {
       "boot": 1,
       "event": "scenario",
       "text": "mid0 {\"sampler\":1904,\"uplink\":383,\"writer\":766}"
      },
      {
       "boot": 1,
       "event": "scenario",
       "text": "mid1 {\"sampler\":1963,\"uplink\":395,\"writer\":790}"
      },
      {
       "boot": 1,
       "event": "scenario",
       "text": "work0 {\"sampler\":2953,\"uplink\":595,\"writer\":1188}"
      },
      {
       "boot": 1,
       "event": "scenario",
       "text": "work1 {\"sampler\":3013,\"uplink\":607,\"writer\":1212}"
      },
      {
       "boot": 1,
       "event": "scenario",
       "text": "cause none"
      },
      {
       "boot": 1,
       "event": "scenario",
       "text": "done"
      }
     ],
     "history": [
      {
       "boot": 1,
       "event": "boot",
       "previous_reset": "other",
       "consecutive_watchdog_resets": 0,
       "degraded": false,
       "previous_cause": null
      },
      {
       "boot": 1,
       "event": "register",
       "service": "sampler",
       "pid": 81934
      },
      {
       "boot": 1,
       "event": "register",
       "service": "uplink",
       "pid": 81935
      },
      {
       "boot": 1,
       "event": "register",
       "service": "writer",
       "pid": 81936
      },
      {
       "boot": 1,
       "event": "daemon-restart",
       "consecutive_watchdog_resets": 0,
       "degraded": false
      },
      {
       "boot": 1,
       "event": "register",
       "service": "uplink",
       "pid": 81935
      },
      {
       "boot": 1,
       "event": "register",
       "service": "writer",
       "pid": 81936
      },
      {
       "boot": 1,
       "event": "register",
       "service": "sampler",
       "pid": 81934
      }
     ]
    }
   ]
  }
 ],
 "oracle1": {
  "note": "Oracle judgements from QEMU traces and events only; QEMU virtual time; not QNX performance measurements.",
  "reference_accepted": 30,
  "reference_runs": 30,
  "mutants_rejected": 20,
  "mutants": [
   {
    "id": "m01",
    "bug": "unlock writes only the first byte",
    "rejected": true,
    "rules": [
     "B2",
     "P1"
    ],
    "runs": 2
   },
   {
    "id": "m02",
    "bug": "unlock bytes in the wrong order",
    "rejected": true,
    "rules": [
     "B2",
     "P1"
    ],
    "runs": 2
   },
   {
    "id": "m03",
    "bug": "kick written as 8-bit",
    "rejected": true,
    "rules": [
     "B1",
     "P7",
     "P8"
    ],
    "runs": 2
   },
   {
    "id": "m04",
    "bug": "kick without unlock",
    "rejected": true,
    "rules": [
     "B1",
     "P1"
    ],
    "runs": 2
   },
   {
    "id": "m05",
    "bug": "enable before the timers are preloaded",
    "rejected": true,
    "rules": [
     "P5"
    ],
    "runs": 2
   },
   {
    "id": "m06",
    "bug": "sets the lock bit (timer can never be stopped)",
    "rejected": true,
    "rules": [
     "P4"
    ],
    "runs": 2
   },
   {
    "id": "m07",
    "bug": "kick written to the wrong register offset",
    "rejected": true,
    "rules": [
     "B1",
     "P7",
     "P8"
    ],
    "runs": 2
   },
   {
    "id": "m08",
    "bug": "enable issued as a 32-bit configuration write",
    "rejected": true,
    "rules": [
     "B2",
     "P2",
     "P8"
    ],
    "runs": 2
   },
   {
    "id": "m09",
    "bug": "config register issued as a 32-bit configuration write",
    "rejected": true,
    "rules": [
     "P2"
    ],
    "runs": 2
   },
   {
    "id": "m10",
    "bug": "timer2 never preloaded",
    "rejected": true,
    "rules": [
     "B2",
     "P5"
    ],
    "runs": 2
   },
   {
    "id": "m11",
    "bug": "timer preloads written as 16-bit",
    "rejected": true,
    "rules": [
     "B2",
     "P2"
    ],
    "runs": 2
   },
   {
    "id": "m12",
    "bug": "every kick also clears the previous-reboot flag",
    "rejected": true,
    "rules": [
     "P3"
    ],
    "runs": 2
   },
   {
    "id": "m13",
    "bug": "restart never sees a running timer (reprograms it)",
    "rejected": true,
    "rules": [
     "P8"
    ],
    "runs": 2
   },
   {
    "id": "m14",
    "bug": "timeout not split across the two stages (expiry doubled)",
    "rejected": true,
    "rules": [
     "B2"
    ],
    "runs": 2
   },
   {
    "id": "m15",
    "bug": "1 MHz clock scale selected",
    "rejected": true,
    "rules": [
     "B1",
     "P6",
     "P8"
    ],
    "runs": 2
   },
   {
    "id": "m16",
    "bug": "reboot on expiry disabled",
    "rejected": true,
    "rules": [
     "B2",
     "P6"
    ],
    "runs": 2
   },
   {
    "id": "m17",
    "bug": "both preloads share one unlock",
    "rejected": true,
    "rules": [
     "B2",
     "P1"
    ],
    "runs": 2
   },
   {
    "id": "m18",
    "bug": "kick is a no-op after the first",
    "rejected": true,
    "rules": [
     "B1",
     "B2",
     "P8"
    ],
    "runs": 2
   },
   {
    "id": "m19",
    "bug": "open stops a running timer",
    "rejected": true,
    "rules": [
     "P8"
    ],
    "runs": 2
   },
   {
    "id": "m20",
    "bug": "timeout truncated to 16 bits before conversion",
    "rejected": true,
    "rules": [
     "B2"
    ],
    "runs": 2
   }
  ],
  "pass": true
 },
 "oracle1_linux_reference": {
  "accepted": true,
  "protocol": {
   "kicks_observed": 18,
   "programmed_timeout_ms": 4026.53184,
   "enable_transitions": 2,
   "bar_writes": 68,
   "device": "00:04.0"
  },
  "behaviour": {
   "watchdog_events": 1,
   "expiry_bracket_ms": [
    3980,
    4090
   ],
   "timeout_ms_used": 4026.53184
  },
  "violations": [],
  "bar0_base": "0xfebf1000"
 }
};
