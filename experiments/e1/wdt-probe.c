/*
 * wdt-probe — E1 bring-up probe for the Intel 6300ESB watchdog as emulated by QEMU.
 *
 * Clean-room: register behaviour taken from QEMU hw/watchdog/wdt_i6300esb.c
 * (semantics only) and the PCI specification. No other driver code was used.
 *
 *   wdt-probe info
 *   wdt-probe run <t1> <t2> <kick_ms> <kicks> [record-path]
 *       arm with timer preloads t1/t2 (1 kHz scale), kick every kick_ms for <kicks>
 *       kicks, write and fsync the record, stop kicking, then print a virtual-time
 *       tick every 100 ms until the watchdog acts.
 *   wdt-probe stop
 *
 * SPDX-License-Identifier: Apache-2.0
 */
#include <errno.h>
#include <fcntl.h>
#include <inttypes.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/mman.h>
#include <time.h>
#include <unistd.h>
#include <sys/neutrino.h>
#include <hw/inout.h>
#include <pci/pci.h>

#define WDT_VID           0x8086u
#define WDT_DID           0x25abu

/* PCI configuration space (device specific) */
#define CFG_CONFIG        0x60u   /* 16-bit: reboot-disable, clock scale, interrupt type */
#define CFG_LOCK          0x68u   /* 8-bit: lock, enable, free-run */
#define CONFIG_REBOOT_DIS (1u << 5)
#define CONFIG_SCALE_1MHZ (1u << 2)
#define LOCK_ENABLE       (1u << 1)

/* BAR0 memory-mapped registers */
#define REG_TIMER1        0x00u   /* 32-bit preload, 20 bits used */
#define REG_TIMER2        0x04u
#define REG_RELOAD        0x0cu   /* 16-bit */
#define UNLOCK_1          0x80u
#define UNLOCK_2          0x86u
#define RELOAD_KICK       0x0100u
#define RELOAD_CLEAR_FLAG 0x0200u
#define PREV_REBOOT_MASK  0x1200u

#define PCI_CMD_MEM_SPACE 0x0002u /* PCI spec: command register, memory space enable */

#ifdef PROBE_TRACE
#define STEP(s) fprintf(stderr, "wdt-probe: step %s\n", s)
#else
#define STEP(s) ((void)0)
#endif

static volatile uint8_t *bar;
static int tty_fd = -1;   /* serial console mirror, so lines survive a VM pause */

#define LOG(...) do { printf(__VA_ARGS__); if (tty_fd >= 0) dprintf(tty_fd, __VA_ARGS__); } while (0)
static pci_devhdl_t hdl;
static pci_bdf_t bdf;

static uint64_t now_ms(void)
{
    struct timespec ts;
    clock_gettime(CLOCK_MONOTONIC, &ts);
    return (uint64_t)ts.tv_sec * 1000u + (uint64_t)ts.tv_nsec / 1000000u;
}

static void unlock(void)
{
    *(volatile uint16_t *)(bar + REG_RELOAD) = UNLOCK_1;
    *(volatile uint16_t *)(bar + REG_RELOAD) = UNLOCK_2;
}

static void kick(void)
{
    unlock();
    *(volatile uint16_t *)(bar + REG_RELOAD) = RELOAD_KICK;
}

static void preload(unsigned reg, uint32_t ticks)
{
    unlock();
    *(volatile uint32_t *)(bar + reg) = ticks & 0xfffffu;
}

static int open_device(void)
{
    pci_err_t err = PCI_ERR_OK;
    /* Configuration-space access on x86 uses I/O ports; the thread needs I/O privilege. */
    if (ThreadCtl(_NTO_TCTL_IO_LEVEL, (void *)(uintptr_t)_NTO_IO_LEVEL_1) == -1) {
        perror("wdt-probe: ThreadCtl(_NTO_TCTL_IO_LEVEL)");
        return -1;
    }
    STEP("find");
    bdf = pci_device_find(0, WDT_VID, WDT_DID, PCI_CCODE_ANY);
    if (bdf == PCI_BDF_NONE) {
        fprintf(stderr, "wdt-probe: device %04x:%04x not found\n", WDT_VID, WDT_DID);
        return -1;
    }
    STEP("attach");
    hdl = pci_device_attach(bdf, pci_attachFlags_OWNER, &err);
    if (hdl == NULL) {
        fprintf(stderr, "wdt-probe: attach failed: %s\n", pci_strerror(err));
        return -1;
    }
    pci_ba_t ba[6];
    int_t nba = 6;
    STEP("read_ba");
    err = pci_device_read_ba(hdl, &nba, ba, pci_reqType_e_UNSPECIFIED);
    if (err != PCI_ERR_OK || nba < 1) {
        fprintf(stderr, "wdt-probe: read_ba failed: %s\n", pci_strerror(err));
        return -1;
    }
    int i0 = -1;
    for (int i = 0; i < nba; i++) {
        if (ba[i].bar_num == 0 && ba[i].type == pci_asType_e_MEM) { i0 = i; }
    }
    if (i0 < 0) { fprintf(stderr, "wdt-probe: BAR0 memory not found\n"); return -1; }

    pci_cmd_t cmd = 0;
    STEP("cmd");
    pci_device_read_cmd(bdf, &cmd);
    if ((cmd & PCI_CMD_MEM_SPACE) == 0) {
        err = pci_device_write_cmd(hdl, (pci_cmd_t)(cmd | PCI_CMD_MEM_SPACE), &cmd);
        if (err != PCI_ERR_OK) { fprintf(stderr, "wdt-probe: enable memory space: %s\n", pci_strerror(err)); return -1; }
    }
    STEP("map");
    bar = mmap_device_memory(NULL, (size_t)ba[i0].size, PROT_READ | PROT_WRITE | PROT_NOCACHE, 0, ba[i0].addr);
    if (bar == MAP_FAILED) { perror("wdt-probe: mmap_device_memory"); return -1; }
    printf("wdt-probe: device B%u:D%u:F%u BAR0=0x%" PRIx64 " size=0x%" PRIx64 "\n",
           (unsigned)PCI_BUS(bdf), (unsigned)PCI_DEV(bdf), (unsigned)PCI_FUNC(bdf),
           (uint64_t)ba[i0].addr, (uint64_t)ba[i0].size);
    return 0;
}

static void print_state(void)
{
    uint16_t config = 0; uint8_t lock = 0;
    pci_device_cfg_rd16(bdf, CFG_CONFIG, &config);
    pci_device_cfg_rd8(bdf, CFG_LOCK, &lock);
    uint16_t reload = *(volatile uint16_t *)(bar + REG_RELOAD);
    printf("wdt-probe: config=0x%04x lock=0x%02x enabled=%d previous_reboot=%d\n",
           config, lock, (lock & LOCK_ENABLE) != 0, (reload & PREV_REBOOT_MASK) != 0);
}

/*
 * Configuration writes to the watchdog's device registers.
 *
 * The QEMU model only acts on an exact-width access (16-bit at 0x60, 8-bit at 0x68).
 * The x86 PCI library performs these writes as 32-bit accesses on the configuration
 * data port, which the model stores as plain config bytes without arming the timer.
 * Mode "port" (default) issues an exact-width configuration cycle through the x86
 * configuration mechanism #1 ports with interrupts disabled for the two-step access.
 * Mode "libpci" uses pci_device_cfg_wr8/16 (WDT_CFG_ACCESS=libpci) for comparison.
 */
#define CF8_ADDR 0xcf8u
#define CFC_DATA 0xcfcu
static int use_libpci_cfg;

static void cfg_port_write(unsigned off, uint32_t v, unsigned width)
{
    static uintptr_t idx, dat;
    if (idx == 0) { idx = mmap_device_io(4, CF8_ADDR); dat = mmap_device_io(4, CFC_DATA); }
    uint32_t addr = 0x80000000u | ((uint32_t)PCI_BUS(bdf) << 16) | ((uint32_t)PCI_DEV(bdf) << 11)
                  | ((uint32_t)PCI_FUNC(bdf) << 8) | (off & 0xfcu);
    InterruptDisable();
    out32(idx, addr);
    if (width == 1) out8(dat + (off & 3u), (uint8_t)v);
    else            out16(dat + (off & 2u), (uint16_t)v);
    out32(idx, 0);
    InterruptEnable();
}

static int cfg_w8(unsigned off, uint8_t v)
{
    if (!use_libpci_cfg) { cfg_port_write(off, v, 1); return 0; }
    uint8_t back = 0;
    pci_err_t e = pci_device_cfg_wr8(hdl, off, v, &back);
    if (e != PCI_ERR_OK) { fprintf(stderr, "wdt-probe: cfg_wr8 0x%02x <- 0x%02x: %s\n", off, v, pci_strerror(e)); return -1; }
    return 0;
}

static int cfg_w16(unsigned off, uint16_t v)
{
    if (!use_libpci_cfg) { cfg_port_write(off, v, 2); return 0; }
    uint16_t back = 0;
    pci_err_t e = pci_device_cfg_wr16(hdl, off, v, &back);
    if (e != PCI_ERR_OK) { fprintf(stderr, "wdt-probe: cfg_wr16 0x%02x <- 0x%04x: %s\n", off, v, pci_strerror(e)); return -1; }
    return 0;
}

static int write_record(const char *path, unsigned t1, unsigned t2, unsigned kicks)
{
    char tmp[256];
    snprintf(tmp, sizeof tmp, "%s.tmp", path);
    int fd = open(tmp, O_WRONLY | O_CREAT | O_TRUNC, 0644);
    if (fd < 0) { perror("wdt-probe: record"); return -1; }
    char buf[256];
    int n = snprintf(buf, sizeof buf, "{\"event\":\"kicks_stopped\",\"t1\":%u,\"t2\":%u,\"kicks\":%u,\"uptime_ms\":%" PRIu64 "}\n",
                     t1, t2, kicks, now_ms());
    if (write(fd, buf, (size_t)n) != n || fsync(fd) != 0) { perror("wdt-probe: record write"); close(fd); return -1; }
    close(fd);
    if (rename(tmp, path) != 0) { perror("wdt-probe: record rename"); return -1; }
    /* Make the rename itself durable: flush the directory, then commit the filesystem.
     * Without this the record did not survive a watchdog reset on the qnx6 /data partition (E1). */
    char dir[256];
    snprintf(dir, sizeof dir, "%s", path);
    char *slash = strrchr(dir, '/');
    if (slash != NULL && slash != dir) *slash = '\0'; else snprintf(dir, sizeof dir, "/");
    int dfd = open(dir, O_RDONLY);
    if (dfd >= 0) { fsync(dfd); close(dfd); }
    sync();
    return 0;
}

int main(int argc, char **argv)
{
    if (argc < 2) { fprintf(stderr, "usage: wdt-probe info|run|stop ...\n"); return 2; }
    setvbuf(stdout, NULL, _IOLBF, 0);
    const char *acc = getenv("WDT_CFG_ACCESS");
    use_libpci_cfg = acc != NULL && strcmp(acc, "libpci") == 0;
    if (open_device() != 0) return 1;

    if (strcmp(argv[1], "info") == 0) {
        print_state();
        return 0;
    }
    if (strcmp(argv[1], "stop") == 0) {
        kick();
        int rc = cfg_w8(CFG_LOCK, 0);
        print_state();
        return rc == 0 ? 0 : 1;
    }
    if (strcmp(argv[1], "run") == 0 && argc >= 6) {
        unsigned t1 = (unsigned)strtoul(argv[2], NULL, 0), t2 = (unsigned)strtoul(argv[3], NULL, 0);
        unsigned kick_ms = (unsigned)strtoul(argv[4], NULL, 0), kicks = (unsigned)strtoul(argv[5], NULL, 0);
        const char *record = argc >= 7 ? argv[6] : "/data/wdt-probe.record";

        tty_fd = open("/dev/ser1", O_WRONLY);
        print_state();
        /* reboot enabled (bit clear), 1 kHz scale, interrupt type 0 */
        if (cfg_w16(CFG_CONFIG, 0) != 0) return 1;
        preload(REG_TIMER1, t1);
        preload(REG_TIMER2, t2);
        kick();
        if (cfg_w8(CFG_LOCK, LOCK_ENABLE) != 0) return 1;
        LOG("wdt-probe: armed t1=%u t2=%u kick_ms=%u kicks=%u t=%" PRIu64 "\n", t1, t2, kick_ms, kicks, now_ms());
        print_state();

        for (unsigned i = 1; i <= kicks; i++) {
            usleep(kick_ms * 1000u);
            kick();
            LOG("wdt-probe: kick %u t=%" PRIu64 "\n", i, now_ms());
        }
        if (write_record(record, t1, t2, kicks) == 0) LOG("wdt-probe: record written %s\n", record);
        uint64_t stop_t = now_ms();
        LOG("wdt-probe: kicks stopped t=%" PRIu64 "\n", stop_t);
        for (unsigned tick = 1; tick < 100000u; tick++) {
            usleep(100000);
            LOG("wdt-probe: tick +%" PRIu64 "ms\n", now_ms() - stop_t);
        }
        return 0;
    }
    fprintf(stderr, "usage: wdt-probe info | run <t1> <t2> <kick_ms> <kicks> [record] | stop\n");
    return 2;
}
