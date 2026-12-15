#pragma codeseg BANK1
#pragma constseg BANK1

#include "phy.h"
#include "asic.h"
#include "rtl837x_regs.h"
#include "hardware.h"
#include "interrupt.h"

/* Register sequences derived from RTLPlayground/firmware:
 * rtl837x_init.c and machine/pcb/MD09HT_V30.c.
 * https://github.com/RTLPlayground/firmware
 */

/* Xiaomi uses the internal PHYs only. Sirivision also needs the
 * external RTL8224 and both ends of the SDS0 QXGMII link.
 */

#if !defined(IS_CHIPSET_N)
#error "IS_CHIPSET_N must be defined by the BSP."
#elif (IS_CHIPSET_N != 0) && (IS_CHIPSET_N != 1)
#error "IS_CHIPSET_N must be 0 or 1."
#endif

#ifndef PHY_MDI_REVERSE
#error "PHY_MDI_REVERSE must be defined by the BSP."
#elif (PHY_MDI_REVERSE < 0) || (PHY_MDI_REVERSE > 0x0F)
#error "PHY_MDI_REVERSE must fit in four bits."
#endif

#ifndef PHY_ENABLE_MASK
#error "PHY_ENABLE_MASK must be defined by the BSP."
#elif (PHY_ENABLE_MASK <= 0) || (PHY_ENABLE_MASK > 0x1FF)
#error "PHY_ENABLE_MASK must be a nonzero nine-bit SMI target mask."
#endif

/* Upstream writes full 16-bit words to MMD31 register 0xA610.
 * Only bit 11 changes. The remaining field meanings are unknown. */
#define PHY_CTRL_MMD 31u /* Vendor MMD used for copper PHY control. */
#define PHY_CTRL_REG 0xA610u /* Control word within MMD31. */
#define PHY_CTRL_DISABLED 0x2858u /* Bit 11 set in the disable preset. */
#define PHY_CTRL_ENABLED 0x2058u /* Clear bit 11 to resume operation. */

/* The initial mask selects SMI targets 0..7, including unused slots
 * on Xiaomi. MDIO addresses and polling masks are set separately. */
#define PHY_INIT_DISABLE_MASK 0x00FFu

void phy_tx_polarity_init(void) __banked
{
#if IS_CHIPSET_N
    /* CFG_PHY_TX_POLARITY_SWAP assigns one nibble per internal PHY.
     * The N preset 0x596A maps P0..P3 to 0xA, 6, 9, 5 in that order.
     * Keep [31:16]. The mapping of bits to physical pairs is unknown. */
    uint32_t value = read_asic(REG_PHY_TX_POLARITY_SWAP);
    value = (value & 0xFFFF0000UL) | 0x0000596AUL;
    write_asic(REG_PHY_TX_POLARITY_SWAP, value);
#endif
}

#ifdef SIRIVISIONMUX

#define RTL8224_SDS_CMD 0x03F8u /* PHY0 MMD30 indirect SerDes command/status. */
#define RTL8224_SDS_DATA 0x0400u /* PHY0 MMD30 16-bit write payload. */
#define RTL8224_SDS_BUSY 0x8000u /* Command bit 15 stays set while busy. */

static void rtl8224_sds_wait(void)
{
    for (;;)
    {
        /* Single reads take index 0 and MMD 30. There is no busy timeout. */
        int32_t status = read_phy(
            RTL8224_SDS_CMD, 0u, 30u);
        /* A negative HAL result leads to permanent idle below. */
        if (status < 0)
        {
            break;
        }
        if (((uint16_t)status & RTL8224_SDS_BUSY) == 0u)
            return;
    }
    for (;;)
    {
        cpu_idle();
    }
}

static void rtl8224_sds_write(
    uint16_t cmd,
    uint16_t value)
{
    rtl8224_sds_wait();

    /* Writes take a target mask. 0x01 selects PHY0 alone on MMD30.
     * Stage the data before issuing the command to the same target. */
    if (!write_phy_mask(
            RTL8224_SDS_DATA, 0x01u, 30u, value))
    {
        for (;;)
        {
            cpu_idle();
        }
    }

    if (!write_phy_mask(
            RTL8224_SDS_CMD, 0x01u, 30u, cmd))
    {
        for (;;)
        {
            cpu_idle();
        }
    }

    rtl8224_sds_wait();
}

/*
 * RTL8224 SDS0 initialization patch.
 *
 * Source: RTLPlayground/firmware
 * File:   rtl837x_phy.c
 * Commit: 39a4a07e99103589678e46d93bc1277085f4ec5b
 *
 * Target: RTL8224 external PHY, SDS0, QXGMII.
 *
 * Each entry contains a pre-encoded indirect SerDes
 * write command and its corresponding 16-bit value.
 *
 * Preserve the original register values and write order.
 * Individual analog field meanings remain unknown. For these entries
 * the command can be reconstructed as 0xC000 | (reg << 7) | (page << 1).
 * Bit 15 is polled for busy. Bit 14 is set and bit 0 is clear in every
 * write here. The formula describes these words only.
 *
 * Note:
 * Upstream stores {value, cmd}.
 * Manbo Mux stores {cmd, value} to match the argument
 * order of rtl8224_sds_write().
 */

struct rtl8224_sds_patch_entry
{
    uint16_t cmd;
    uint16_t value;
};

static const __code struct rtl8224_sds_patch_entry
    rtl8224_sds0_patch[] =
        {
            /* Analog configuration, page 0x21. */
            {0xC842u, 0x4480u}, /* Page 0x21, Reg 0x10 */
            {0xC9C2u, 0x0400u}, /* Page 0x21, Reg 0x13 */
            {0xCC42u, 0x6D02u}, /* Page 0x21, Reg 0x18 */
            {0xCDC2u, 0x424Eu}, /* Page 0x21, Reg 0x1B */
            {0xCEC2u, 0x0002u}, /* Page 0x21, Reg 0x1D */

            /* Analog configuration, page 0x36. */
            {0xCE6Cu, 0x1390u}, /* Page 0x36, Reg 0x1C */
            {0xCA6Cu, 0x003Fu}, /* Page 0x36, Reg 0x14 */
            {0xC86Cu, 0x0200u}, /* Page 0x36, Reg 0x10 */

            /* Analog configuration, page 0x2E. */
            {0xC25Cu, 0x0080u}, /* Page 0x2E, Reg 0x04 */
            {0xC35Cu, 0x0408u}, /* Page 0x2E, Reg 0x06 */
            {0xC3DCu, 0x020Du}, /* Page 0x2E, Reg 0x07 */
            {0xC4DCu, 0x0601u}, /* Page 0x2E, Reg 0x09 */
            {0xC5DCu, 0x222Cu}, /* Page 0x2E, Reg 0x0B */
            {0xC65Cu, 0xA217u}, /* Page 0x2E, Reg 0x0C */
            {0xC6DCu, 0xFE40u}, /* Page 0x2E, Reg 0x0D */
            {0xCADCu, 0xF5C1u}, /* Page 0x2E, Reg 0x15 */
            {0xCB5Cu, 0x0443u}, /* Page 0x2E, Reg 0x16 */
            {0xCEDCu, 0xABB0u}, /* Page 0x2E, Reg 0x1D */

            /* Additional SerDes configuration, page 0x06. */
            {0xC90Cu, 0x5078u}, /* Page 0x06, Reg 0x12 */
            {0xC18Cu, 0xC45Cu}, /* Page 0x06, Reg 0x03 */
            {0xFFFF, 0xFFFF}}; /* End marker only. Never sent to the PHY. */

static void rtl8224_sds_apply_patch(void)
{
    uint8_t index = 0;
    for (;;)
    {
        /* Both halves must be all ones to end the table. */
        if (rtl8224_sds0_patch[index].cmd == 0xFFFF && rtl8224_sds0_patch[index].value == 0xFFFF)
        {
            break;
        }
        rtl8224_sds_write(
            rtl8224_sds0_patch[index].cmd, rtl8224_sds0_patch[index].value);
        index += 1;
    }
}

#endif

#ifdef SIRIVISIONMUX

/* Check the external RTL8224 ID before reading its QXGMII mode.
 * A matching ID confirms an MDIO response only. QXGMII may still be down.
 * sds_init() already accessed PHY0 MMD30:0x000D before this check. */
static void phy_rtl8224_wait_ready(void)
{
    int32_t data = read_phy(0x0005, 0, 30); /* PHY0 MMD30 ID register. */
    uint8_t wait_count = 0;
    uint8_t failed_count = 0;

    while (data != 0x8224) /* Expected RTL8224 identification word. */
    {
        /* Allow 101 rereads after the initial read, then idle on mismatch. */
        if (failed_count > 100)
        {
            for (;;)
            {
                cpu_idle();
            }
        }

        wait_count += 1;

        /* Retry on every sixth loop pass. Each pass ends with cpu_idle(). */
        if (wait_count > 5)
        {
            failed_count += 1;
            wait_count = 0;
            data = read_phy(0x5, 0, 30); /* Same ID register as 0x0005. */
        }

        cpu_idle();
    }
}

#endif

#ifdef SIRIVISIONMUX
void phy_rtl8224_config(void) __banked
{
    phy_rtl8224_wait_ready();
    int32_t data;
    /* PHY0 MMD30:0x7B20 selects the external SerDes mode. The ASIC
     * also uses offset 0x7B20 in its own address space. */
    data = read_phy(0x7B20u, 0u, 30u);
    /* Reject negative HAL errors and an all-ones response. */
    if (data < 0 || data == 0xFFFF)
    {
        for (;;)
        {
            cpu_idle();
        }
    }

    /* Mirror the original and new values to two ASIC registers the SDK
     * labels DUMMY_REGISTER. The hardware purpose of these writes and
     * the reason for clearing the external upper nibble are unknown. */
    uint16_t mode = (uint16_t)data;
    write_asic(0x02F8u, (uint32_t)mode); /* TM0_CTRL_DUMY_1, original. */
    mode &= 0x0FE0u; /* Keep [11:5] only. Also clears [15:12]. */
    mode |= 0x000Du; /* Select 0x0D in [4:0] for the QXGMII path. */
    write_asic(0x02F4u, (uint32_t)mode); /* TM0_CTRL_DUMY_0, modified. */

    /* Write the new external mode to PHY0 only (mask bit 0). */
    if (!write_phy_mask(0x7B20u, 0x01u, 30u, mode))
    {
        for (;;)
        {
            cpu_idle();
        }
    }
    rtl8224_sds_apply_patch();
}

#endif

#ifdef SIRIVISIONMUX

#if !defined(RTL8224_MDI_REVERSE)
#error "RTL8224_MDI_REVERSE must be defined by the BSP."
#elif (RTL8224_MDI_REVERSE < 0) || (RTL8224_MDI_REVERSE > 0x0F)
#error "RTL8224_MDI_REVERSE must fit in four bits."
#endif

void phy_rtl8224_mdi_init(void) __banked
{
    /* PHY0 MMD30:0x0A90 selects the RTL8224 MDI register.
     * The internal PHY register has the same offset in ASIC space. */
    int32_t raw = read_phy(
        REG_PHY_MDI_REVERSE,
        RTL8224_PHY_ADDR,
        30u);

    /* Reject negative HAL errors and an all-ones response. */
    if (raw < 0 || raw == 0xFFFFL)
    {
        for (;;)
        {
            cpu_idle();
        }
    }

    uint16_t value = (uint16_t)raw;

    /* Repeat the upstream mirror writes to the ASIC dummy registers.
     * 0x02F8 receives the original 16-bit PHY word, zero-extended. */
    write_asic(0x02F8u, (uint32_t)value);

    /* Keep [15:4]. The Sirivision preset 0x0C sets bits 2 and 3 in
     * the four-bit MDI reversal field on the external PHY. */
    value = (value & 0xFFF0u) | RTL8224_MDI_REVERSE;

    /* Store the modified word in ASIC dummy register 0x02F4. */
    write_asic(0x02F4u, (uint32_t)value);

    /* Convert the read index to a one-hot write mask for PHY0. */
    if (!write_phy_mask(
            REG_PHY_MDI_REVERSE,
            (1u << RTL8224_PHY_ADDR),
            30u,
            value))
    {
        for (;;)
        {
            cpu_idle();
        }
    }

    /* Wait 50 idle wakeups after writing MDI. At one Timer2 wakeup
     * per 5 ms this is about 250 ms. The required minimum is unknown. */
    for (uint8_t i = 0; i < 50; i++)
    {
        cpu_idle();
    }
}

#endif

void phy_mdi_init(void) __banked
{
    /* The low nibble uses internal P0..P3 numbering. Xiaomi reverses P0
     * and P1 (0x03), Sirivision P2 and P3 (0x0C). The SMI target bitmap
     * uses slots 4..7 instead. Preserve PHY_R_FRC[7:4] and all upper bits. */
    uint32_t value = read_asic(REG_PHY_MDI_REVERSE);
    value = (value & ~0x0000000FUL) | (uint32_t)PHY_MDI_REVERSE;
    write_asic(REG_PHY_MDI_REVERSE, value);
}

void phy_disable_all(void) __banked
{
    /* Apply the full 0x2858 disable preset to targets 0..7.
     * Xiaomi has copper PHYs on 4..7 only. */
    (void)write_phy_mask(PHY_CTRL_REG, PHY_INIT_DISABLE_MASK,
                         PHY_CTRL_MMD, PHY_CTRL_DISABLED);
}

void phy_enable_all(void) __banked
{
    /* Apply the 0x2058 enable preset to the BSP mask (Xiaomi 0xF0,
     * Sirivision 0xFF). The HAL checks arguments but has no bus timeout. */
    (void)write_phy_mask(PHY_CTRL_REG, PHY_ENABLE_MASK,
                         PHY_CTRL_MMD, PHY_CTRL_ENABLED);
}
