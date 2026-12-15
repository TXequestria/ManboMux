/*
 * ManboMux: RTL8372N and RTL8373 SerDes initialization and PCS configuration.
 * Adapted from RTLPlayground/firmware, rtl837x_init.c (sds_init),
 * rtl837x_serdes.c and rtl837x_serdes.h.
 * https://github.com/RTLPlayground/firmware
 *
 * MIT License
 * Copyright (c) 2025 The RTLPlayground Contributors
 *
 * Permission is hereby granted, free of charge, to any person obtaining a copy
 * of this software and associated documentation files (the "Software"), to deal
 * in the Software without restriction, including without limitation the rights
 * to use, copy, modify, merge, publish, distribute, sublicense, and/or sell
 * copies of the Software, and to permit persons to whom the Software is
 * furnished to do so, subject to the following conditions:
 *
 * The above copyright notice and this permission notice shall be included in all
 * copies or substantial portions of the Software.
 *
 * THE SOFTWARE IS PROVIDED "AS IS", WITHOUT WARRANTY OF ANY KIND, EXPRESS OR
 * IMPLIED, INCLUDING BUT NOT LIMITED TO THE WARRANTIES OF MERCHANTABILITY,
 * FITNESS FOR A PARTICULAR PURPOSE AND NONINFRINGEMENT. IN NO EVENT SHALL THE
 * AUTHORS OR COPYRIGHT HOLDERS BE LIABLE FOR ANY CLAIM, DAMAGES OR OTHER
 * LIABILITY, WHETHER IN AN ACTION OF CONTRACT, TORT OR OTHERWISE, ARISING FROM,
 * OUT OF OR IN CONNECTION WITH THE SOFTWARE OR THE USE OR OTHER DEALINGS IN THE
 * SOFTWARE.
 */
#pragma codeseg BANK1
#pragma constseg BANK1

#include "serdes.h"
#include "asic.h"
#include "timer.h"
#include "rtl837x_regs.h"
#include "hardware.h"

/* Xiaomi (RTL8372N) routes both lanes to SFP+ cages and uses SDS0 as the
 * trunk. Sirivision (RTL8373) uses SDS1 as the trunk and connects SDS0
 * to the RTL8224. This file programs the switch side of QXGMII. See
 * phy.c for the other end and switch.c for the order at boot. */

/* The SDK labels these TM0_CTRL_DUMY_0 and TM0_CTRL_DUMY_1. Their
 * physical effect is unknown. Each write zero-extends one 16-bit PHY
 * value and replaces all 32 bits of the corresponding ASIC register. */
#define REG_SDS_PHY_INIT_02F4 0x02F4u /* Modified PHY value. */
#define REG_SDS_PHY_INIT_02F8 0x02F8u /* Value just read from the PHY. */

/* Use logical SMI target 0 even on Xiaomi, where it has no corresponding
 * copper jack. This index does not imply physical MDIO address 0. */
#define SDS_INIT_PHY_PORT 0u      /* Single read takes a target number. */
#define SDS_INIT_PHY_MASK 0x0001u /* Write takes a bitmap, here only bit 0. */
#define SDS_INIT_PHY_MMD 30u      /* Vendor device for this sequence. */
#define SDS_INIT_PHY_REG 0x000Du  /* Low nibble changes twice in sds_init(). */

/* ASIC 0x7B20 (SDS_MODE_SEL), bit positions from rtl8373_reg_definition.h.
 * Bit 15 separates the USX submode fields. Preserve it in per-lane writes. */
#define SDS0_MODE_MASK 0x0000001FUL    /* bits 4:0 */
#define SDS1_MODE_MASK 0x000003E0UL    /* bits 9:5 */
#define SDS0_USX_SUB_MASK 0x00007C00UL /* bits 14:10 */
#define SDS1_USX_SUB_MASK 0x001F0000UL /* bits 20:16 */
#define SDS0_8221_MASK (1UL << 21) /* CFG_MAC3_8221B, SDS0. */
#define SDS1_8221_MASK (1UL << 22) /* CFG_MAC8_8221B, SDS1. */
/* Both mode fields are 0x1F. SDS0 USX is 0x0D, SDS1 USX is zero.
 * The reason for this startup submode combination is unknown. */
#define SDS_GLOBAL_OFF_PRESET 0x000037FFUL

/* Lane-local page 0x20, register 0x00. Each pair controls an override.
 * FORCE selects software control and VALUE supplies the forced state.
 * A set PD value requests power-down. RX and CMU values request enable. */
#define SDS_FORCE_PAGE 0x20u
#define SDS_FORCE_REG 0x00u
#define SDS_RX_FORCE (1u << 4)
#define SDS_RX_VALUE (1u << 5)
#define SDS_PD_FORCE (1u << 6)
#define SDS_PD_VALUE (1u << 7)
#define SDS_CMU_FORCE (1u << 10)
#define SDS_CMU_VALUE (1u << 11)
#define SDS_RX_MASK (SDS_RX_FORCE | SDS_RX_VALUE)
#define SDS_PD_MASK (SDS_PD_FORCE | SDS_PD_VALUE)
#define SDS_CMU_MASK (SDS_CMU_FORCE | SDS_CMU_VALUE)

/* N-silicon RX polarity fields (16-bit SDS registers). */
#define SDS_RX_SWAP_8B10B (1u << 9) /* Page 0x00, reg 0x00. */
#define SDS_RX_SWAP_64B66B (1u << 13) /* Page 0x06, reg 0x02. */

/* Link status, X-family PCS (page 1, reg 0x1D) and 10G-R (page 5, reg 0). */
#define SDS_X_SYNC_OK (1u << 0)
#define SDS_X_LINK_OK (1u << 4)
#define SDS_X_SIG_OK (1u << 8)
#define SDS_R_SYNC_OK (1u << 0)
#define SDS_R_HI_BER (1u << 1) /* Set on high bit error rate. */
#define SDS_R_LINK_OK (1u << 12)

/* Pause advertisement and X-family in-band AN fields. */
#define SDS_PAUSE_1F_MASK 0x000Cu  /* bits 3:2 */
#define SDS_PAUSE_100_MASK 0x0C00u /* bits 11:10 */
#define SDS_PAUSE_1G_MASK 0x0180u  /* bits 8:7 */
#define SDS_X_FRC_AN (1u << 8) /* Override the AN setting. */
#define SDS_X_FRC_AN_EN (1u << 9) /* Requested AN state when forced. */
#define SDS_X_AN_MASK (SDS_X_FRC_AN | SDS_X_FRC_AN_EN)

/* Private routines and tables share BANK1. HAL calls execute in HOME.
 * Arguments below follow the HAL's register, page, lane convention.
 * The public API and the literal addresses keep arguments in range.
 * A HAL read returns -1 only for invalid arguments. The HAL does not
 * check the MDIO acknowledgement or time out. */
static uint16_t sds_read16(uint8_t reg, uint8_t page, bool id)
{
    return (uint16_t)read_serdes(reg, page, id);
}

/* Clear before setting so the masks can overlap. A zero clear mask
 * preserves all existing bits. SerDes registers are 16 bits wide. */
static void sds_modify(uint8_t reg, uint8_t page, bool id,
                       uint16_t clear_mask, uint16_t set_mask)
{
    uint16_t value = sds_read16(reg, page, id);
    value = (uint16_t)((value & (uint16_t)~clear_mask) | set_mask);
    (void)write_serdes(reg, page, id, value);
}

void sds_init(void) __banked
{
    /* The inherited MMD30 sequence writes 0xA and then 0 to bits [3:0].
     * Each pass preserves bits [15:4] from its own read. Only the first
     * pass waits after the two ASIC writes. The purpose of this nibble
     * and the minimum settling times are unknown.
     * On Sirivision this runs before the RTL8224 ID check in phy.c. */
    uint16_t value = (uint16_t)read_phy(SDS_INIT_PHY_REG,
                                        SDS_INIT_PHY_PORT, SDS_INIT_PHY_MMD);
    write_asic(REG_SDS_PHY_INIT_02F8, (uint32_t)value);
    delay_ms(20); /* Wait 20 ms after recording the old word. */
    value = (uint16_t)((value & 0xFFF0u) | 0x000Au); /* Stage 1, low nibble 1010. */
    write_asic(REG_SDS_PHY_INIT_02F4, (uint32_t)value);
    delay_ms(10); /* Wait 10 ms before the first PHY write. */
    (void)write_phy_mask(SDS_INIT_PHY_REG, SDS_INIT_PHY_MASK,
                         SDS_INIT_PHY_MMD, value);

    value = (uint16_t)read_phy(SDS_INIT_PHY_REG,
                               SDS_INIT_PHY_PORT, SDS_INIT_PHY_MMD);
    write_asic(REG_SDS_PHY_INIT_02F8, (uint32_t)value);
    value &= 0xFFF0u; /* Stage 2, low nibble 0000. */
    write_asic(REG_SDS_PHY_INIT_02F4, (uint32_t)value);
    (void)write_phy_mask(SDS_INIT_PHY_REG, SDS_INIT_PHY_MASK,
                         SDS_INIT_PHY_MMD, value);
#if IS_CHIPSET_N
    /* Apply the N-silicon RX polarity sequence to both Xiaomi lanes.
     * Set just the indicated swap bit in each encoding's register. */
    for (uint8_t id = 0; id < 2u; ++id)
    {
        sds_modify(0x00u, 0x00u, (bool)id, 0u, SDS_RX_SWAP_8B10B);
        sds_modify(0x02u, 0x06u, (bool)id, 0u, SDS_RX_SWAP_64B66B);
    }
#endif
}

void sds_disable_all(void) __banked
{
    /* Replace the entire word once at boot, before per-lane control. */
    write_asic(REG_SDS_MODES, SDS_GLOBAL_OFF_PRESET);
}

/* Each step updates one override and holds that state for the specified
 * milliseconds. The intermediate values and delays come from upstream.
 * The shortest reliable intervals for either board are unknown. */
static void force_step(bool id, uint16_t mask, uint16_t value, uint16_t ms)
{
    sds_modify(SDS_FORCE_REG, SDS_FORCE_PAGE, id, mask, value);
    delay_ms(ms);
}

/* Leave all three overrides asserted on return. The mode field at
 * 0x7B20 alone cannot tell whether the receiver is running. */
static void serdes_off(bool id)
{
    /* Receiver (RX). */
    force_step(id, SDS_RX_MASK, SDS_RX_MASK, 20u); /* RX on. */
    force_step(id, SDS_RX_MASK, SDS_RX_FORCE, 50u); /* RX off. */
    /* Power-down (PD). */
    force_step(id, SDS_PD_MASK, SDS_PD_FORCE, 20u); /* Power-down deasserted. */
    force_step(id, SDS_PD_MASK, SDS_PD_MASK, 50u); /* Power-down asserted. */
    /* Clock management unit (CMU). */
    force_step(id, SDS_CMU_MASK, SDS_CMU_MASK, 20u); /* CMU on. */
    force_step(id, SDS_CMU_MASK, SDS_CMU_FORCE, 50u); /* CMU off. */
}

static void serdes_on(bool id)
{
    /* Reverse the shutdown order. Force the old state, force the new
     * state, then clear the pair to return control to hardware. */
    force_step(id, SDS_CMU_MASK, SDS_CMU_FORCE, 20u); /* Hold CMU off. */
    force_step(id, SDS_CMU_MASK, SDS_CMU_MASK, 50u); /* Enable CMU. */
    force_step(id, SDS_CMU_MASK, 0u, 20u); /* Release CMU override. */
    force_step(id, SDS_PD_MASK, SDS_PD_MASK, 20u); /* Keep power-down asserted. */
    force_step(id, SDS_PD_MASK, SDS_PD_FORCE, 50u); /* Deassert power-down. */
    force_step(id, SDS_PD_MASK, 0u, 20u); /* Release power override. */
    force_step(id, SDS_RX_MASK, SDS_RX_FORCE, 20u); /* Hold RX off. */
    force_step(id, SDS_RX_MASK, SDS_RX_MASK, 50u); /* Enable RX. */
    force_step(id, SDS_RX_MASK, 0u, 50u); /* Release RX override. */
}

/* The patch arrays match RTLPlayground's rtl837x_serdes.c and the
 * Realtek SDK tables in dal_rtl8373_switch.c. See the SerDes patch tables
 * section of ACKNOWLEDGEMENTS.md for matching symbols and sources.
 * Each patch row is {page, register, full 16-bit word}, in write order.
 * Values are compared across the profiles below to make differences
 * reviewable. The individual analog fields and the reasons for their
 * values are unknown. An omitted register receives no write from that
 * table. All tables reside in BANK1 CODE space. */
struct sds_patch_entry
{
    uint8_t page;
    uint8_t reg;
    uint16_t value;
};
/* Page 0xFF lies outside the HAL's 7-bit range. Only the page is tested.
 * The other sentinel fields never reach hardware. */
#define PATCH_END {0xFFu, 0xFFu, 0xFFFFu}

#if IS_CHIPSET_N
/* Xiaomi 10G. These 18 writes match RTLPlayground patch_an_10p3125g_b
 * and the Realtek SDK's an_10p3125g_chipb. The board profile selects
 * this table at compile time. The OEM firmware was a comparison target
 * only. The external RTL8224 uses matching analog words over its own
 * indirect interface in phy.c. */
static const __code struct sds_patch_entry patch_10g[] = {
    {0x21, 0x10, 0x4480}, /* 10G clears bit 13 relative to lower rates. */
    {0x21, 0x13, 0x0400}, /* Bit 10 only, shared by all profiles. */
    {0x21, 0x18, 0x6D02}, /* Common page 0x21 preset. */
    {0x21, 0x1B, 0x424E}, /* Common page 0x21 preset. */
    {0x21, 0x1D, 0x0002}, /* Bit 1 only, common to all profiles. */

    {0x36, 0x1C, 0x1390}, /* Shared by all profiles. */
    {0x36, 0x14, 0x003F}, /* Low six bits set. Also used for 1G on non-N. */
    {0x36, 0x10, 0x0200}, /* Bit 9 only, as in the N 10G and 2.5G tables. */

    {0x2E, 0x04, 0x0080}, /* Start of the 10G analog page. */
    {0x2E, 0x06, 0x0408}, /* Shared 10G word, absent at lower rates. */
    {0x2E, 0x07, 0x020D}, /* 10G value differs from 0x1201 at lower rates. */
    {0x2E, 0x09, 0x0601}, /* Same data on each rate-specific page. */
    {0x2E, 0x0B, 0x222C}, /* 10G clears bit 8 relative to lower rates. */
    {0x2E, 0x0C, 0xA217}, /* N uses 0xA217. Non-N uses 0x9217. */
    {0x2E, 0x0D, 0xFE40}, /* N 10G only. Non-N omits this write. */
    {0x2E, 0x15, 0xF5C1}, /* N 10G only. Non-N omits this write. */
    {0x2E, 0x16, 0x0443}, /* N uses 0x0443. Non-N uses 0x0743. */
    {0x2E, 0x1D, 0xABB0}, /* Final analog word at every rate. */
    PATCH_END};
#else
/* Sirivision switch side, shared by 10GBASE-R and QXGMII. Matches
 * RTLPlayground patch_an_10p3125g_a and SDK an_10p3125g_chipa.
 * The 14 writes differ from the external RTL8224 sequence in phy.c. */
static const __code struct sds_patch_entry patch_10g[] = {
    {0x21, 0x10, 0x4480}, /* 10G clears bit 13 relative to lower rates. */
    {0x21, 0x13, 0x0400}, /* Bit 10 only, shared by all profiles. */
    {0x21, 0x18, 0x6D02}, /* Common page 0x21 preset. */
    {0x21, 0x1B, 0x424E}, /* Common page 0x21 preset. */
    {0x21, 0x1D, 0x0002}, /* Bit 1 only, common to all profiles. */

    {0x36, 0x1C, 0x1390}, /* Only page 0x36 write for this profile. */

    {0x2E, 0x04, 0x0080}, /* Start of the 10G analog page. */
    {0x2E, 0x06, 0x0408}, /* Shared 10G word, absent at lower rates. */
    {0x2E, 0x07, 0x020D}, /* 10G value differs from 0x1201 at lower rates. */
    {0x2E, 0x09, 0x0601}, /* Same data on each rate-specific page. */
    {0x2E, 0x0B, 0x222C}, /* 10G clears bit 8 relative to lower rates. */
    {0x2E, 0x0C, 0x9217}, /* N uses 0xA217. Non-N uses 0x9217. */
    {0x2E, 0x16, 0x0743}, /* N uses 0x0443. Non-N uses 0x0743. */
    {0x2E, 0x1D, 0xABB0}, /* Final analog word at every rate. */
    PATCH_END};
#endif
#if IS_CHIPSET_N
/* Xiaomi 2.5G. Use the same analog profile for 2.5G SGMII and BASE-X. */
static const __code struct sds_patch_entry patch_2g5[] = {
    {0x21, 0x10, 0x6480}, /* Sub-10G profiles set bit 13 here. */
    {0x21, 0x13, 0x0400}, /* Bit 10 only, shared by all profiles. */
    {0x21, 0x18, 0x6D02}, /* Common page 0x21 preset. */
    {0x21, 0x1B, 0x424E}, /* Common page 0x21 preset. */
    {0x21, 0x1D, 0x0002}, /* Bit 1 only, common to all profiles. */

    {0x36, 0x1C, 0x1390}, /* Shared by all profiles. */
    {0x36, 0x14, 0x003F}, /* Low six bits set. Also used for 1G on non-N. */
    {0x36, 0x10, 0x0200}, /* Bit 9 only, as in the N 10G and 2.5G tables. */

    {0x28, 0x04, 0x0080}, /* Start of the 2.5G analog page. */
    {0x28, 0x07, 0x1201}, /* Non-N uses 0x1201 only at 1G. */
    {0x28, 0x09, 0x0601}, /* Same data on each rate-specific page. */
    {0x28, 0x0B, 0x232C}, /* Lower-rate counterpart of 10G 0x222C. */
    {0x28, 0x0C, 0x9217}, /* Also used for 10G on non-N. */
    {0x28, 0x0F, 0x5B50}, /* Common to the sub-10G profiles. */
    {0x28, 0x15, 0xE7F1}, /* N 2.5G uses 0xE7F1. Non-N omits it. */
    {0x28, 0x16, 0x0443}, /* Also used for 10G on N. */
    {0x28, 0x1D, 0xABB0}, /* Final analog word at every rate. */
    PATCH_END};
#else
/* Sirivision 2.5G. This shorter table skips four Xiaomi writes. */
static const __code struct sds_patch_entry patch_2g5[] = {
    {0x21, 0x10, 0x6480}, /* Sub-10G profiles set bit 13 here. */
    {0x21, 0x13, 0x0400}, /* Bit 10 only, shared by all profiles. */
    {0x21, 0x18, 0x6D02}, /* Common page 0x21 preset. */
    {0x21, 0x1B, 0x424E}, /* Common page 0x21 preset. */
    {0x21, 0x1D, 0x0002}, /* Bit 1 only, common to all profiles. */

    {0x36, 0x1C, 0x1390}, /* Only page 0x36 write for this profile. */

    {0x28, 0x04, 0x0080}, /* Start of the 2.5G analog page. */
    {0x28, 0x09, 0x0601}, /* Same data on each rate-specific page. */
    {0x28, 0x0B, 0x232C}, /* Lower-rate counterpart of 10G 0x222C. */
    {0x28, 0x0C, 0x9217}, /* Also used for 10G on non-N. */
    {0x28, 0x0F, 0x5B50}, /* Common to the sub-10G profiles. */
    {0x28, 0x16, 0x0443}, /* Also used for 10G on N. */
    {0x28, 0x1D, 0xABB0}, /* Final analog word at every rate. */
    PATCH_END};
#endif
/* Both boards share the 1G sequence, including the extra page 0x36
 * writes. SGMII and 1000BASE-X use the same analog table. */
static const __code struct sds_patch_entry patch_1g[] = {
    {0x21, 0x10, 0x6480}, /* Sub-10G profiles set bit 13 here. */
    {0x21, 0x13, 0x0400}, /* Bit 10 only, shared by all profiles. */
    {0x21, 0x18, 0x6D02}, /* Common page 0x21 preset. */
    {0x21, 0x1B, 0x424E}, /* Common page 0x21 preset. */
    {0x21, 0x1D, 0x0002}, /* Bit 1 only, common to all profiles. */

    {0x36, 0x1C, 0x1390}, /* Shared by all profiles. */
    {0x36, 0x14, 0x003F}, /* Low six bits set on both boards. */
    {0x36, 0x10, 0x0300}, /* Bits 9 and 8 set, as for 1G and N 100FX. */

    {0x24, 0x04, 0x0080}, /* Start of the 1G analog page. */
    {0x24, 0x07, 0x1201}, /* Non-N uses 0x1201 only at 1G. */
    {0x24, 0x09, 0x0601}, /* Same data on each rate-specific page. */
    {0x24, 0x0B, 0x232C}, /* Lower-rate counterpart of 10G 0x222C. */
    {0x24, 0x0C, 0x9217}, /* Also used for 10G on non-N. */
    {0x24, 0x0F, 0x5B50}, /* Common to the sub-10G profiles. */
    {0x24, 0x15, 0xE7C1}, /* 1G and N 100FX use 0xE7C1. */
    {0x24, 0x16, 0x0443}, /* Also used for 10G on N. */
    {0x24, 0x1D, 0xABB0}, /* Final analog word at every rate. */
    PATCH_END};
#if IS_CHIPSET_N
/* Xiaomi 100FX. The 1G words are reused with page 0x26 replacing 0x24. */
static const __code struct sds_patch_entry patch_100m[] = {
    {0x21, 0x10, 0x6480}, /* Sub-10G profiles set bit 13 here. */
    {0x21, 0x13, 0x0400}, /* Bit 10 only, shared by all profiles. */
    {0x21, 0x18, 0x6D02}, /* Common page 0x21 preset. */
    {0x21, 0x1B, 0x424E}, /* Common page 0x21 preset. */
    {0x21, 0x1D, 0x0002}, /* Bit 1 only, common to all profiles. */

    {0x36, 0x1C, 0x1390}, /* Shared by all profiles. */
    {0x36, 0x14, 0x003F}, /* Low six bits set. Also used for 1G on non-N. */
    {0x36, 0x10, 0x0300}, /* Bits 9 and 8 set, as for 1G and N 100FX. */

    {0x26, 0x04, 0x0080}, /* Start of the 100FX analog page. */
    {0x26, 0x07, 0x1201}, /* Non-N uses 0x1201 only at 1G. */
    {0x26, 0x09, 0x0601}, /* Same data on each rate-specific page. */
    {0x26, 0x0B, 0x232C}, /* Lower-rate counterpart of 10G 0x222C. */
    {0x26, 0x0C, 0x9217}, /* Also used for 10G on non-N. */
    {0x26, 0x0F, 0x5B50}, /* Common to the sub-10G profiles. */
    {0x26, 0x15, 0xE7C1}, /* 1G and N 100FX use 0xE7C1. */
    {0x26, 0x16, 0x0443}, /* Also used for 10G on N. */
    {0x26, 0x1D, 0xABB0}, /* Final analog word at every rate. */
    PATCH_END};
#else
/* Sirivision 100FX. The final page changes from 0x28 in the non-N
 * 2.5G table to 0x26 here, with the same data. */
static const __code struct sds_patch_entry patch_100m[] = {
    {0x21, 0x10, 0x6480}, /* Sub-10G profiles set bit 13 here. */
    {0x21, 0x13, 0x0400}, /* Bit 10 only, shared by all profiles. */
    {0x21, 0x18, 0x6D02}, /* Common page 0x21 preset. */
    {0x21, 0x1B, 0x424E}, /* Common page 0x21 preset. */
    {0x21, 0x1D, 0x0002}, /* Bit 1 only, common to all profiles. */

    {0x36, 0x1C, 0x1390}, /* Only page 0x36 write for this profile. */

    {0x26, 0x04, 0x0080}, /* Start of the 100FX analog page. */
    {0x26, 0x09, 0x0601}, /* Same data on each rate-specific page. */
    {0x26, 0x0B, 0x232C}, /* Lower-rate counterpart of 10G 0x222C. */
    {0x26, 0x0C, 0x9217}, /* Also used for 10G on non-N. */
    {0x26, 0x0F, 0x5B50}, /* Common to the sub-10G profiles. */
    {0x26, 0x16, 0x0443}, /* Also used for 10G on N. */
    {0x26, 0x1D, 0xABB0}, /* Final analog word at every rate. */
    PATCH_END};
#endif
/* Common digital setup after the analog table. The exact function of
 * the individual presets is unknown. The 10GBASE-R pause setup below
 * subsequently modifies page 0x1F, register 0x0B. */
static const __code struct sds_patch_entry patch_mac[] = {
    {0x06, 0x12, 0x5078}, /* Also written at the RTL8224 end in phy.c. */
    {0x07, 0x06, 0x9401}, /* Start four identical writes at stride 2. */
    {0x07, 0x08, 0x9401}, /* Second register in the group. */
    {0x07, 0x0A, 0x9401}, /* Third register in the group. */
    {0x07, 0x0C, 0x9401}, /* Fourth register in the group. */
    {0x1F, 0x0B, 0x0003}, /* Bits [1:0] set before pause configuration. */
    {0x06, 0x03, 0xC45C}, /* Also written at the RTL8224 end in phy.c. */
    {0x06, 0x1F, 0x2100}, /* Last common write before the 250 ms wait. */
    PATCH_END};

/* A CODE pointer avoids generic-pointer access. Keep BANK1 mapped
 * while reading the patch tables. */
static void apply_patch(bool id, const __code struct sds_patch_entry *p)
{
    /* Table order is page, register. The HAL takes register, page.
     * Stop on the 0xFF page sentinel before attempting a write. */
    for (; p->page != 0xFFu; ++p)
    {
        (void)write_serdes(p->reg, p->page, id, p->value);
    }
}

static void configure_pause(bool id, sds_mode mode)
{
    /* These values reproduce the upstream PCS pause advertisements.
     * The MAC flow-control settings are configured separately. */
    switch (mode)
    {
    case SDS_100FX:
        sds_modify(0x05, 0x1F, id, SDS_PAUSE_1F_MASK, SDS_PAUSE_1F_MASK); /* [3:2] = 3. */
        sds_modify(0x04, 0x02, id, SDS_PAUSE_100_MASK, SDS_PAUSE_100_MASK); /* 100FX [11:10] = 3. */
        break;
    case SDS_1000BASEX:
    case SDS_2500BASEX:
        sds_modify(0x05, 0x1F, id, SDS_PAUSE_1F_MASK, 0x0004u); /* [3:2] = 1. */
        sds_modify(0x04, 0x02, id, SDS_PAUSE_1G_MASK, SDS_PAUSE_1G_MASK); /* BASE-X [8:7] = 3. */
        break;
    case SDS_10GBASER:
        sds_modify(0x0B, 0x1F, id, SDS_PAUSE_1F_MASK, SDS_PAUSE_1F_MASK); /* [3:2] = 3 after patch_mac. */
        break;
    default:
        break;
    }
}

static void configure_inband_an(bool id, sds_mode mode, bool en_inband)
{
    /* 100FX and 10GBASE-R skip this in-band AN configuration. */
    switch (mode)
    {
    case SDS_10G_QXGMII:
        /* Page 0x07, register 0x11. Switch all four low bits together
         * for the RTL8224 path. Per-channel bit order is unconfirmed. */
        sds_modify(
            0x11u,
            0x07u,
            id,
            0x000Fu,
            en_inband ? 0x000Fu : 0u);
        break;
    case SDS_SGMII:
    case SDS_2G5_SGMII:
    case SDS_1000BASEX:
    case SDS_2500BASEX:
        /* Page 0, register 2. Bit 8 stays asserted in both cases.
         * Bit 9 selects the requested autonegotiation state. */
        sds_modify(0x02, 0x00, id, SDS_X_AN_MASK,
                   en_inband ? SDS_X_AN_MASK : SDS_X_FRC_AN);
        /* Upstream also sets page 0, register 4, bit 2 in both cases.
         * Its specific role in autonegotiation is unknown. */
        sds_modify(0x04, 0x00, id, 0x0004u, 0x0004u);
        break;
    default:
        break;
    }
}

/* Conditional X-family PCS recovery. No reset if RX is forcibly off,
 * no signal is present, or both synchronization and link are good. */
static void serdes_reset_x(bool id)
{
    uint16_t value = sds_read16(SDS_FORCE_REG, SDS_FORCE_PAGE, id);
    if ((value & SDS_RX_MASK) == SDS_RX_FORCE)
        return;
    value = sds_read16(0x1D, 0x01, id);
    if (!(value & SDS_X_SIG_OK))
        return;
    if ((value & (SDS_X_SYNC_OK | SDS_X_LINK_OK)) ==
        (SDS_X_SYNC_OK | SDS_X_LINK_OK))
        return;
    /* Page 0, register 0, bit 1. Hold each level for 20 ms and leave
     * the bit set. Reset polarity and minimum pulse width are unknown. */
    sds_modify(0x00, 0x00, id, 0x0002u, 0x0002u);
    delay_ms(20);
    sds_modify(0x00, 0x00, id, 0x0002u, 0u);
    delay_ms(20);
    sds_modify(0x00, 0x00, id, 0x0002u, 0x0002u);
    delay_ms(20);
}

/* Conditional 10G-R and QXGMII PCS recovery. The three operations
 * before the status read are empirical. Their hardware purpose is
 * unknown, so keep the two masked updates and the full-word write. */
static void serdes_reset_r(bool id)
{
    uint16_t value = sds_read16(SDS_FORCE_REG, SDS_FORCE_PAGE, id);
    if ((value & SDS_RX_MASK) == SDS_RX_FORCE)
        return;
    sds_modify(0x00, 0x21, id, 0x0004u, 0x0004u); /* Page 0x21, bit 2 = 1. */
    sds_modify(0x05, 0x36, id, 0x7800u, 0x4000u); /* Page 0x36, [14:11] = 8. */
    (void)write_serdes(0x02, 0x1F, id, 0x001Fu); /* Page 0x1F, only [4:0] set. */

    /* Follow RTLPlayground here. Check the link only when NSQ is set
     * AND RX_IDLE is clear. Some SDK recovery paths use OR instead. */
    value = sds_read16(0x15, 0x1F, id);
    /* Upstream labels bit 6 NSQ and bit 7 RX_IDLE. */
    if (!(value & 0x0040u) || (value & 0x0080u))
        return;
    /* Page 5, register 0. A healthy link has sync, link and no high BER. */
    value = sds_read16(0x00, 0x05, id);
    if ((value & (SDS_R_SYNC_OK | SDS_R_LINK_OK | SDS_R_HI_BER)) ==
        (SDS_R_SYNC_OK | SDS_R_LINK_OK))
        return;
    /* With signal present, loss of sync, link down or high BER triggers
     * an RX-only cycle on this lane. Hold each state for 20 ms. */
    force_step(id, SDS_RX_MASK, SDS_RX_MASK, 20u); /* Force RX on. */
    force_step(id, SDS_RX_MASK, SDS_RX_FORCE, 20u); /* Force RX off. */
    force_step(id, SDS_RX_MASK, SDS_RX_MASK, 20u); /* Force RX on. */
    force_step(id, SDS_RX_MASK, 0u, 20u); /* Release RX override. */
}

/* Expand the software QXGMII selector into two SDS0 fields in 0x7B20.
 * Mode 0x0D occupies [4:0] and submode 2 occupies [14:10]. */
#define SDS_QXGMII_MODE 0x0DUL
#define SDS_QXGMII_SUBMODE (2UL << 10u)

bool sds_pcs_config(uint8_t sds_id, sds_mode mode,
                    bool en_inband) __banked
{
    const __code struct sds_patch_entry *patch;
    if (sds_id > 1u) /* Only lanes 0 and 1 are addressable. */
        return false;

#ifdef SIRIVISIONMUX

    /* SDS0 is dedicated to QXGMII and SDS1 cannot select it. This also
     * rejects an explicit OFF request on the RTL8224 lane. */
    if ((sds_id == 0u) != (mode == SDS_10G_QXGMII))
        return false;

#else

    if (mode == SDS_10G_QXGMII)
        return false;

#endif

    /* Reject unsupported modes before touching hardware. */
    switch (mode)
    {
    case SDS_10G_QXGMII:
    case SDS_10GBASER:
        patch = patch_10g;
        break;
    case SDS_2G5_SGMII:
    case SDS_2500BASEX:
        patch = patch_2g5;
        break;
    case SDS_SGMII:
    case SDS_1000BASEX:
        patch = patch_1g;
        break;
    case SDS_100FX:
        patch = patch_100m;
        break;
    case SDS_OFF:
        patch = 0; /* OFF skips both patch tables. */
        break;
    default:
        return false;
    }
    bool id = (bool)sds_id;

    /* Boot and hot-plug share this path. Clear only this lane's
     * RTL8221B selection bit in 0x7B20 before powering it down. */
    uint32_t value = read_asic(REG_SDS_MODES);
    value &= ~(id ? SDS1_8221_MASK : SDS0_8221_MASK);
    write_asic(REG_SDS_MODES, value);
    serdes_off(id);

    /* Update this lane's mode and USX submode only. All modes except
     * QXGMII use submode zero. Preserve the other lane on hot-plug.
     * Upstream uses SGMII (0x02) for SDS0 OFF and 0x1F for SDS1 OFF.
     * The force controls remain asserted in both OFF cases. */
    value = read_asic(REG_SDS_MODES);
    if (!id)
    {
        value &= ~(SDS0_MODE_MASK | SDS0_USX_SUB_MASK);

        if (mode == SDS_10G_QXGMII)
        {
            value |= SDS_QXGMII_MODE;
            value |= SDS_QXGMII_SUBMODE;
        }
        else
        {
            value |= (uint32_t)(mode == SDS_OFF ? SDS_SGMII : mode);
        }
    }
    else
    {
        value &= ~(SDS1_MODE_MASK | SDS1_USX_SUB_MASK);
        value |= (uint32_t)mode << 5u; /* SDS1 mode starts at bit 5. */
    }
    write_asic(REG_SDS_MODES, value);
    if (mode == SDS_OFF)
        return true;

    /* A non-OFF request includes 860 ms of delays before recovery.
     * Allow 210 ms for shutdown, 250 ms after patching, 300 ms to power up
     * and two final 50 ms waits. Bus access and recovery add to this.
     * SFP poll counts therefore cannot measure elapsed time here. */
    apply_patch(id, patch);
    apply_patch(id, patch_mac);
    delay_ms(250);
    configure_pause(id, mode);
    configure_inband_an(id, mode, en_inband);
    serdes_on(id);

    /* Page 0x1F, register 0. A 0xFFFF clear mask replaces the entire
     * word, first setting only bits 3, 1, 0 and then clearing all bits.
     * The meaning of the 0x000B pulse is unknown. Keep both reads and
     * the two 50 ms waits from the upstream sequence. */
    sds_modify(0x00, 0x1F, id, 0xFFFFu, 0x000Bu);
    delay_ms(50);
    sds_modify(0x00, 0x1F, id, 0xFFFFu, 0u);
    delay_ms(50);

    if (mode == SDS_10GBASER ||
        mode == SDS_10G_QXGMII)
        serdes_reset_r(id);
    else
        serdes_reset_x(id);
    return true;
}
