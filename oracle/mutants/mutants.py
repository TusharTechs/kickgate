#!/usr/bin/env python3
"""Frozen mutation suite for the i6300esb backend (lib/qwdt/src/backend_i6300esb.c).

Each mutant is one plausible driver bug, expressed as an exact source substitution, so
the broken drivers are reproducible from the reference source. The suite was committed
before any mutant was judged; mutants that the oracle accepts are reported, not removed.

    mutants.py list
    mutants.py write <outdir>     writes <outdir>/<id>.c for every mutant
"""
import hashlib
import os
import sys

SRC = os.path.join(os.path.dirname(__file__), "..", "..", "lib", "qwdt", "src", "backend_i6300esb.c")

# id: (description, old, new)
MUTANTS = {
    "m01": ("unlock writes only the first byte",
            "static void unlock(struct esb *e) { w16(e, REG_RELOAD, UNLOCK_1); w16(e, REG_RELOAD, UNLOCK_2); }",
            "static void unlock(struct esb *e) { w16(e, REG_RELOAD, UNLOCK_1); }"),
    "m02": ("unlock bytes in the wrong order",
            "static void unlock(struct esb *e) { w16(e, REG_RELOAD, UNLOCK_1); w16(e, REG_RELOAD, UNLOCK_2); }",
            "static void unlock(struct esb *e) { w16(e, REG_RELOAD, UNLOCK_2); w16(e, REG_RELOAD, UNLOCK_1); }"),
    "m03": ("kick written as 8-bit",
            "    unlock(e);\n    w16(e, REG_RELOAD, RELOAD_KICK);\n    return 0;",
            "    unlock(e);\n    *(volatile uint8_t *)(e->bar + REG_RELOAD + 1) = 0x01;\n    return 0;"),
    "m04": ("kick without unlock",
            "    unlock(e);\n    w16(e, REG_RELOAD, RELOAD_KICK);\n    return 0;",
            "    w16(e, REG_RELOAD, RELOAD_KICK);\n    return 0;"),
    "m05": ("enable before the timers are preloaded",
            "    cfg_write(e, CFG_CONFIG, 0, 2);         /* reboot enabled, 1 kHz scale, interrupt type 0 */\n    unlock(e); w32(e, REG_TIMER1, (uint32_t)ticks);",
            "    cfg_write(e, CFG_CONFIG, 0, 2);\n    cfg_write(e, CFG_LOCK, LOCK_ENABLE, 1);\n    unlock(e); w32(e, REG_TIMER1, (uint32_t)ticks);"),
    "m06": ("sets the lock bit (timer can never be stopped)",
            "    cfg_write(e, CFG_LOCK, LOCK_ENABLE, 1);  /* never LOCK: the timer must stay stoppable */",
            "    cfg_write(e, CFG_LOCK, LOCK_ENABLE | LOCK_LOCK, 1);"),
    "m07": ("kick written to the wrong register offset",
            "    unlock(e);\n    w16(e, REG_RELOAD, RELOAD_KICK);\n    return 0;",
            "    unlock(e);\n    w16(e, 0x08u, RELOAD_KICK);\n    return 0;"),
    "m08": ("enable written through the PCI library (32-bit config write)",
            "    cfg_write(e, CFG_LOCK, LOCK_ENABLE, 1);  /* never LOCK: the timer must stay stoppable */",
            "    pci_device_cfg_wr8(e->hdl, CFG_LOCK, LOCK_ENABLE, NULL);"),
    "m09": ("config register written through the PCI library (32-bit config write)",
            "    cfg_write(e, CFG_CONFIG, 0, 2);         /* reboot enabled, 1 kHz scale, interrupt type 0 */",
            "    pci_device_cfg_wr16(e->hdl, CFG_CONFIG, 0, NULL);"),
    "m10": ("timer2 never preloaded",
            "    unlock(e); w32(e, REG_TIMER2, (uint32_t)ticks);",
            "    /* timer2 left at its reset value */"),
    "m11": ("timer preloads written as 16-bit",
            "    unlock(e); w32(e, REG_TIMER1, (uint32_t)ticks);\n    unlock(e); w32(e, REG_TIMER2, (uint32_t)ticks);",
            "    unlock(e); w16(e, REG_TIMER1, (uint16_t)ticks);\n    unlock(e); w16(e, REG_TIMER2, (uint16_t)ticks);"),
    "m12": ("every kick also clears the previous-reboot flag",
            "    unlock(e);\n    w16(e, REG_RELOAD, RELOAD_KICK);\n    return 0;",
            "    unlock(e);\n    w16(e, REG_RELOAD, RELOAD_KICK | RELOAD_CLEAR_FLAG);\n    return 0;"),
    "m13": ("restart never sees a running timer (reprograms it)",
            "    *running = (lock & LOCK_ENABLE) != 0;",
            "    (void)lock;\n    *running = 0;"),
    "m14": ("timeout not split across the two stages (expiry doubled)",
            "    uint64_t ticks = ((uint64_t)timeout_ms * 1000000ull / 2u + STAGE_TICK_NS / 2u) / STAGE_TICK_NS;",
            "    uint64_t ticks = ((uint64_t)timeout_ms * 1000000ull + STAGE_TICK_NS / 2u) / STAGE_TICK_NS;"),
    "m15": ("1 MHz clock scale selected",
            "    cfg_write(e, CFG_CONFIG, 0, 2);         /* reboot enabled, 1 kHz scale, interrupt type 0 */",
            "    cfg_write(e, CFG_CONFIG, 0x04u, 2);"),
    "m16": ("reboot on expiry disabled",
            "    cfg_write(e, CFG_CONFIG, 0, 2);         /* reboot enabled, 1 kHz scale, interrupt type 0 */",
            "    cfg_write(e, CFG_CONFIG, CONFIG_REBOOT_DIS, 2);"),
    "m17": ("both preloads share one unlock",
            "    unlock(e); w32(e, REG_TIMER1, (uint32_t)ticks);\n    unlock(e); w32(e, REG_TIMER2, (uint32_t)ticks);",
            "    unlock(e); w32(e, REG_TIMER1, (uint32_t)ticks);\n    w32(e, REG_TIMER2, (uint32_t)ticks);"),
    "m18": ("kick is a no-op after the first",
            "static int esb_kick(void *ctx)\n{\n    struct esb *e = ctx;",
            "static int esb_kick(void *ctx)\n{\n    static int done;\n    if (done++) return 0;\n    struct esb *e = ctx;"),
    "m19": ("open stops a running timer",
            "    e->io_dat = (uint16_t)mmap_device_io(4, CFC_DATA);\n    *ctx = e;",
            "    e->io_dat = (uint16_t)mmap_device_io(4, CFC_DATA);\n    cfg_write(e, CFG_LOCK, 0, 1);\n    *ctx = e;"),
    "m20": ("timeout truncated to 16 bits before conversion",
            "    uint64_t ticks = ((uint64_t)timeout_ms * 1000000ull / 2u + STAGE_TICK_NS / 2u) / STAGE_TICK_NS;",
            "    uint64_t ticks = ((uint64_t)(uint16_t)(timeout_ms * 20u) * 1000000ull / 2u + STAGE_TICK_NS / 2u) / STAGE_TICK_NS;"),
}


def main() -> int:
    src = open(SRC).read()
    if sys.argv[1] == "list":
        for k, (d, old, _) in MUTANTS.items():
            print(f"{k}  {'ok ' if old in src else 'STALE'}  {d}")
        print("reference sha256", hashlib.sha256(src.encode()).hexdigest())
        return 0
    if sys.argv[1] == "write":
        out = sys.argv[2]
        os.makedirs(out, exist_ok=True)
        for k, (d, old, new) in MUTANTS.items():
            if src.count(old) != 1:
                print(f"{k}: substitution does not apply exactly once", file=sys.stderr)
                return 1
            open(os.path.join(out, f"{k}.c"), "w").write(f"/* mutant {k}: {d} */\n" + src.replace(old, new))
        open(os.path.join(out, "reference.c"), "w").write(src)
        return 0
    return 2


if __name__ == "__main__":
    sys.exit(main())
