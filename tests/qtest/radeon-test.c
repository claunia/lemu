/*
 * QTest testcase for the radeon device (the R100 and R200 generations)
 *
 * Copyright (c) 2026 Natalia Portillo <claunia@claunia.com>
 *
 * SPDX-License-Identifier: GPL-2.0-or-later
 */

#include "qemu/osdep.h"
#include "libqtest.h"
#include "libqos/pci.h"
#include "hw/pci/pci_regs.h"
#include "pci-boot.h"

#define CLOCK_CNTL_INDEX    0x0008
#define CLOCK_CNTL_DATA     0x000c
#define GEN_INT_CNTL        0x0040
#define GEN_INT_STATUS      0x0044
#define CSQ_APER_PRIMARY    0x1000
#define PP_CNTL             0x1c38

#define PLL_WR_EN           0x80
#define PPLL_REF_DIV        0x03
#define PPLL_ATOMIC_UPDATE  0x00008000

#define CRTC_VBLANK_INT     0x00000001
#define SW_INT_TEST         0x02000000
#define SW_INT_FIRE         0x04000000

typedef struct {
    QOSState *qs;
    QTestState *qts;
    QPCIBus *bus;
    QPCIDevice *dev;
    QPCIBar mmio;
} Ctx;

static void start(Ctx *t, const char *model)
{
    t->qs = pci_boot("-vga none -device radeon,model=%s,addr=04.0",
                     model);
    t->qts = t->qs->qts;
    t->bus = t->qs->pcibus;
    t->dev = qpci_device_find(t->bus, QPCI_DEVFN(4, 0));
    g_assert(t->dev);
    qpci_device_enable(t->dev);
    t->mmio = qpci_iomap(t->dev, 2, NULL);
}

static void stop(Ctx *t)
{
    g_free(t->dev);
    qtest_shutdown(t->qs);
}

static void reg(Ctx *t, uint32_t r, uint32_t v)
{
    qpci_io_writel(t->dev, t->mmio, r, v);
}

static uint32_t rd(Ctx *t, uint32_t r)
{
    return qpci_io_readl(t->dev, t->mmio, r);
}

static const char *const models[] = { "rv100", "rv250", "rv280" };

/* registers that are not modeled read back what was written */
static void test_readback(void)
{
    Ctx t;

    for (int i = 0; i < ARRAY_SIZE(models); i++) {
        start(&t, models[i]);
        reg(&t, PP_CNTL, 0x12345678);
        g_assert_cmphex(rd(&t, PP_CNTL), ==, 0x12345678);
        stop(&t);
    }
}

/*
 * The PLL registers keep their values, and an update of the dividers is
 * done at once, so a driver that waits for it goes on.
 */
static void test_pll(void)
{
    Ctx t;

    for (int i = 0; i < ARRAY_SIZE(models); i++) {
        start(&t, models[i]);
        reg(&t, CLOCK_CNTL_INDEX, PPLL_REF_DIV | PLL_WR_EN);
        reg(&t, CLOCK_CNTL_DATA, PPLL_ATOMIC_UPDATE | 0x1c);
        reg(&t, CLOCK_CNTL_INDEX, PPLL_REF_DIV);
        g_assert_cmphex(rd(&t, CLOCK_CNTL_DATA), ==, 0x1c);
        stop(&t);
    }
}

/* the software interrupt that the CP fires can be acked */
static void test_sw_int(void)
{
    Ctx t;

    for (int i = 0; i < ARRAY_SIZE(models); i++) {
        start(&t, models[i]);
        reg(&t, GEN_INT_STATUS, SW_INT_FIRE);
        g_assert_cmphex(rd(&t, GEN_INT_STATUS) & SW_INT_TEST, ==,
                        SW_INT_TEST);
        reg(&t, GEN_INT_STATUS, SW_INT_TEST);
        g_assert_cmphex(rd(&t, GEN_INT_STATUS) & SW_INT_TEST, ==, 0);
        stop(&t);
    }
}

/*
 * A type 0 packet that writes the CSQ aperture would feed the CP from
 * inside itself, one level for each dword of the packet: it is dropped, and
 * QEMU does not run out of stack. 0x4000 levels fit in Linux's 8 MB stack
 * but not in macOS's 512 KB thread stacks; run with ulimit -s 512 to see
 * QEMU crash without the check.
 */
static void test_csq_recursion(void)
{
    /* type 0, CSQ_APER_PRIMARY, one register, 0x4000 dwords */
    uint32_t hdr = 0x3fff << 16 | 1 << 15 | CSQ_APER_PRIMARY >> 2;
    Ctx t;

    start(&t, "rv100");
    for (int i = 0; i < 64; i++) {
        reg(&t, CSQ_APER_PRIMARY, hdr);
    }
    reg(&t, PP_CNTL, 0xcafe);
    g_assert_cmphex(rd(&t, PP_CNTL), ==, 0xcafe);
    stop(&t);
}

/* the frame timer runs all the time and sets the status bits every frame */
static void test_vblank(void)
{
    Ctx t;

    for (int i = 0; i < ARRAY_SIZE(models); i++) {
        start(&t, models[i]);
        qtest_clock_step(t.qts, 100 * 1000 * 1000);
        g_assert_cmphex(rd(&t, GEN_INT_STATUS) & CRTC_VBLANK_INT, ==,
                        CRTC_VBLANK_INT);
        stop(&t);
    }
}

/* every chip of the R100 and R200 generations, with its PCI identity */
static const struct {
    const char *model;
    uint16_t dev_id;
    uint16_t subsys;    /* of ATI's board, 0: none */
} ids[] = {
    { "5144", 0x5144, 0x008a }, { "5145", 0x5145 }, { "5146", 0x5146 },
    { "5147", 0x5147 }, { "rv100", 0x5159, 0x013a }, { "515a", 0x515a },
    { "es1000", 0x515e, 0x515e }, { "5969", 0x5969 }, { "m6", 0x4c59 },
    { "4c5a", 0x4c5a }, { "rs100", 0x4136 }, { "4336", 0x4336 },
    { "rv200", 0x5157, 0x013a }, { "5158", 0x5158 }, { "m7", 0x4c57 },
    { "4c58", 0x4c58 }, { "rs200", 0x4137 }, { "4237", 0x4237 },
    { "4337", 0x4337 }, { "4437", 0x4437 }, { "r200", 0x514c },
    { "514d", 0x514d }, { "5148", 0x5148 }, { "4242", 0x4242 },
    { "516c", 0x516c }, { "rv250d", 0x4966 }, { "4967", 0x4967 },
    { "4c64", 0x4c64 }, { "rv250", 0x4c66 }, { "4c67", 0x4c67 },
    { "rs300", 0x5834 }, { "5835", 0x5835 }, { "7834", 0x7834 },
    { "7835", 0x7835 }, { "rv280", 0x5960 }, { "rv280b", 0x5961 },
    { "5962", 0x5962 }, { "0x5963", 0x5963 }, { "5964", 0x5964 },
    { "5965", 0x5965 }, { "5c61", 0x5c61 }, { "m9plus", 0x5c63 },
};

static void test_ids(void)
{
    Ctx t;

    for (int i = 0; i < ARRAY_SIZE(ids); i++) {
        start(&t, ids[i].model);
        g_assert_cmphex(qpci_config_readw(t.dev, PCI_VENDOR_ID), ==, 0x1002);
        g_assert_cmphex(qpci_config_readw(t.dev, PCI_DEVICE_ID), ==,
                        ids[i].dev_id);
        g_assert_cmphex(qpci_config_readw(t.dev, PCI_CLASS_DEVICE), ==,
                        0x0300);
        if (ids[i].subsys) {
            g_assert_cmphex(qpci_config_readw(t.dev,
                                              PCI_SUBSYSTEM_VENDOR_ID), ==,
                            0x1002);
            g_assert_cmphex(qpci_config_readw(t.dev, PCI_SUBSYSTEM_ID), ==,
                            ids[i].subsys);
        }
        stop(&t);
    }
}

/* the machine can give the board's own subsystem and revision */
static void test_subsys(void)
{
    Ctx t;

    t.qs = pci_boot("-vga none -device radeon,model=rv200,x-subsys-vendor="
                    "0x103c,x-subsys-id=0x1292,x-revision=2,addr=04.0");
    t.qts = t.qs->qts;
    t.bus = t.qs->pcibus;
    t.dev = qpci_device_find(t.bus, QPCI_DEVFN(4, 0));
    g_assert(t.dev);
    g_assert_cmphex(qpci_config_readw(t.dev, PCI_SUBSYSTEM_VENDOR_ID), ==,
                    0x103c);
    g_assert_cmphex(qpci_config_readw(t.dev, PCI_SUBSYSTEM_ID), ==, 0x1292);
    g_assert_cmphex(qpci_config_readb(t.dev, PCI_REVISION_ID), ==, 2);
    stop(&t);
}

int main(int argc, char **argv)
{
    g_test_init(&argc, &argv, NULL);
    qtest_add_func("/radeon/ids", test_ids);
    qtest_add_func("/radeon/subsys", test_subsys);
    qtest_add_func("/radeon/readback", test_readback);
    qtest_add_func("/radeon/pll", test_pll);
    qtest_add_func("/radeon/sw-int", test_sw_int);
    qtest_add_func("/radeon/csq-recursion", test_csq_recursion);
    qtest_add_func("/radeon/vblank", test_vblank);
    return g_test_run();
}
