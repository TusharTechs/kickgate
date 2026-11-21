/*
 * qwdt backend: Intel 6300ESB watchdog timer as emulated by QEMU (PCI 8086:25ab).
 *
 * Clean-room implementation. Register behaviour from QEMU hw/watchdog/wdt_i6300esb.c
 * (semantics only, see driver PROVENANCE.md) and the PCI specification.
 *
 *   PCI config 0x60 (16-bit)  bit5 reboot-disable, bit2 1 MHz scale, bits1:0 interrupt type
 *   PCI config 0x68 (8-bit)   bit0 lock (sticky), bit1 enable, bit2 free-run
 *   BAR0 +0x00 / +0x04        timer1 / timer2 preload (20 bits), each write needs unlock
 *   BAR0 +0x0c (16-bit)       write 0x80 then 0x86 to unlock; then 0x0100 reload (kick),
 *                             0x0200 clears the previous-reboot flag; reads 0x1200 when set
 *
 * Expiry is two-stage: timer1 then timer2, each preload x 2^15 x 30 ns at the 1 kHz scale.
 *
 * SPDX-License-Identifier: Apache-2.0
 */
#include <errno.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/mman.h>
#include <sys/neutrino.h>
#include <hw/inout.h>
#include <pci/pci.h>

#include "qwdt/qwdt.h"

#define VID 0x8086u
#define DID 0x25abu

#define CFG_CONFIG        0x60u
#define CFG_LOCK          0x68u
#define CONFIG_REBOOT_DIS (1u << 5)
#define LOCK_LOCK         (1u << 0)
#define LOCK_ENABLE       (1u << 1)

#define REG_TIMER1        0x00u
#define REG_TIMER2        0x04u
#define REG_RELOAD        0x0cu
#define UNLOCK_1          0x80u
#define UNLOCK_2          0x86u
#define RELOAD_KICK       0x0100u
#define RELOAD_CLEAR_FLAG 0x0200u
#define PREV_REBOOT_MASK  0x1200u

#define PCI_CMD_MEM_SPACE 0x0002u
#define CF8_ADDR          0xcf8u
#define CFC_DATA          0xcfcu

/* One stage at the 1 kHz scale: 2^15 x 30 ns = 983040 ns. */
#define STAGE_TICK_NS     983040ull

struct esb {
    pci_bdf_t bdf;
    pci_devhdl_t hdl;
    volatile uint8_t *bar;
    uint16_t io_idx, io_dat;      /* x86 I/O port numbers */
};

static inline void w16(struct esb *e, unsigned off, uint16_t v) { *(volatile uint16_t *)(e->bar + off) = v; }
static inline void w32(struct esb *e, unsigned off, uint32_t v) { *(volatile uint32_t *)(e->bar + off) = v; }
static inline uint16_t r16(struct esb *e, unsigned off) { return *(volatile uint16_t *)(e->bar + off); }

static void unlock(struct esb *e) { w16(e, REG_RELOAD, UNLOCK_1); w16(e, REG_RELOAD, UNLOCK_2); }

/*
 * Exact-width configuration write. The device latches 0x60 only on a 16-bit write and
 * 0x68 only on an 8-bit write; accesses of other widths are stored as plain configuration
 * bytes. These two registers are therefore written with configuration mechanism #1
 * directly, with interrupts disabled across the index/data pair.
 */
static void cfg_write(struct esb *e, unsigned off, uint32_t v, unsigned width)
{
    uint32_t addr = 0x80000000u | ((uint32_t)PCI_BUS(e->bdf) << 16) | ((uint32_t)PCI_DEV(e->bdf) << 11)
                  | ((uint32_t)PCI_FUNC(e->bdf) << 8) | (off & 0xfcu);
    InterruptDisable();
    out32(e->io_idx, addr);
    if (width == 1) out8((uint16_t)(e->io_dat + (off & 3u)), (uint8_t)v);
    else            out16((uint16_t)(e->io_dat + (off & 2u)), (uint16_t)v);
    out32(e->io_idx, 0);
    InterruptEnable();
}

/* Exact-width configuration read, for the same reason as cfg_write(). */
static uint32_t cfg_read(struct esb *e, unsigned off, unsigned width)
{
    uint32_t addr = 0x80000000u | ((uint32_t)PCI_BUS(e->bdf) << 16) | ((uint32_t)PCI_DEV(e->bdf) << 11)
                  | ((uint32_t)PCI_FUNC(e->bdf) << 8) | (off & 0xfcu);
    uint32_t v;
    InterruptDisable();
    out32(e->io_idx, addr);
    if (width == 1) v = in8((uint16_t)(e->io_dat + (off & 3u)));
    else            v = in16((uint16_t)(e->io_dat + (off & 2u)));
    out32(e->io_idx, 0);
    InterruptEnable();
    return v;
}

static int esb_open(void **ctx)
{
    struct esb *e = calloc(1, sizeof *e);
    if (e == NULL) return -1;
    if (ThreadCtl(_NTO_TCTL_IO_LEVEL, (void *)(uintptr_t)_NTO_IO_LEVEL_1) == -1) goto fail;

    e->bdf = pci_device_find(0, VID, DID, PCI_CCODE_ANY);
    if (e->bdf == PCI_BDF_NONE) { errno = ENODEV; goto fail; }
    pci_err_t err = PCI_ERR_OK;
    e->hdl = pci_device_attach(e->bdf, pci_attachFlags_OWNER, &err);
    if (e->hdl == NULL) { errno = EBUSY; goto fail; }

    pci_ba_t ba[6];
    int_t nba = 6;
    if (pci_device_read_ba(e->hdl, &nba, ba, pci_reqType_e_UNSPECIFIED) != PCI_ERR_OK) { errno = EIO; goto fail; }
    int idx = -1;
    for (int i = 0; i < nba; i++) if (ba[i].bar_num == 0 && ba[i].type == pci_asType_e_MEM) idx = i;
    if (idx < 0) { errno = ENXIO; goto fail; }

    pci_cmd_t cmd = 0;
    pci_device_read_cmd(e->bdf, &cmd);
    if ((cmd & PCI_CMD_MEM_SPACE) == 0 && pci_device_write_cmd(e->hdl, (pci_cmd_t)(cmd | PCI_CMD_MEM_SPACE), &cmd) != PCI_ERR_OK) {
        errno = EIO; goto fail;
    }
    e->bar = mmap_device_memory(NULL, (size_t)ba[idx].size, PROT_READ | PROT_WRITE | PROT_NOCACHE, 0, ba[idx].addr);
    if (e->bar == MAP_FAILED) goto fail;
    e->io_idx = (uint16_t)mmap_device_io(4, CF8_ADDR);
    e->io_dat = (uint16_t)mmap_device_io(4, CFC_DATA);
    *ctx = e;
    return 0;
fail:
    if (e->hdl != NULL) pci_device_detach(e->hdl);
    free(e);
    return -1;
}

static int esb_is_running(void *ctx, int *running)
{
    struct esb *e = ctx;
    uint32_t lock = cfg_read(e, CFG_LOCK, 1);
    *running = (lock & LOCK_ENABLE) != 0;
    return 0;
}

static int esb_kick(void *ctx)
{
    struct esb *e = ctx;
    unlock(e);
    w16(e, REG_RELOAD, RELOAD_KICK);
    return 0;
}

static int esb_arm(void *ctx, uint32_t timeout_ms)
{
    struct esb *e = ctx;
    /* split the expiry evenly over the two stages */
    uint64_t ticks = ((uint64_t)timeout_ms * 1000000ull / 2u + STAGE_TICK_NS / 2u) / STAGE_TICK_NS;
    if (ticks < 1) ticks = 1;
    if (ticks > 0xfffffu) ticks = 0xfffffu;
    cfg_write(e, CFG_CONFIG, 0, 2);         /* reboot enabled, 1 kHz scale, interrupt type 0 */
    unlock(e); w32(e, REG_TIMER1, (uint32_t)ticks);
    unlock(e); w32(e, REG_TIMER2, (uint32_t)ticks);
    esb_kick(e);
    cfg_write(e, CFG_LOCK, LOCK_ENABLE, 1);  /* never LOCK: the timer must stay stoppable */
    return 0;
}

static int esb_disarm(void *ctx)
{
    struct esb *e = ctx;
    esb_kick(e);
    cfg_write(e, CFG_LOCK, 0, 1);
    return 0;
}

static int esb_prev_reset(void *ctx, int *was)
{
    struct esb *e = ctx;
    *was = (r16(e, REG_RELOAD) & PREV_REBOOT_MASK) != 0;
    return 0;
}

static int esb_clear_prev(void *ctx)
{
    struct esb *e = ctx;
    unlock(e);
    w16(e, REG_RELOAD, RELOAD_CLEAR_FLAG);
    return 0;
}

static void esb_close(void *ctx)
{
    struct esb *e = ctx;
    if (e == NULL) return;
    if (e->hdl != NULL) pci_device_detach(e->hdl);
    free(e);
}

const struct qwdt_backend qwdt_backend_i6300esb = {
    .name = "i6300esb",
    .min_timeout_ms = 2,
    .max_timeout_ms = 2000000,
    .open = esb_open,
    .is_running = esb_is_running,
    .arm = esb_arm,
    .kick = esb_kick,
    .disarm = esb_disarm,
    .prev_reset = esb_prev_reset,
    .clear_prev_reset = esb_clear_prev,
    .close = esb_close,
};
