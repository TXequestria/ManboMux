/*
 * ManboMux: RTL8372N and RTL8373 MAC initialization.
 * Register sequences adapted from RTLPlayground/firmware:
 * rtl837x_init.c, rtl837x_port.c, rtl837x_regs.h and phy.h.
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

#include "mac.h"
#include "asic.h"
#include "rtl837x_regs.h"
#include "hardware.h"

/* 0x01FF covers all nine external MAC slots. CPU MAC9 is bit 9. */
#ifndef ACTIVE_MAC_MASK
#error "ACTIVE_MAC_MASK must be defined by the BSP."
#elif (ACTIVE_MAC_MASK == 0) || ((ACTIVE_MAC_MASK & ~0x01FFu) != 0)
#error "ACTIVE_MAC_MASK must be a nonzero nine-bit external MAC mask."
#elif ((ACTIVE_MAC_MASK & TOTAL_MAC_MASK) != ACTIVE_MAC_MASK)
#error "Active MACs must be physically present."
#endif

#if (TOTAL_MAC_MASK & ~0x01FFu) != 0
#error "TOTAL_MAC_MASK must exclude CPU MAC9."
#endif

#ifndef PHY_ENABLE_MASK
#error "PHY_ENABLE_MASK must be defined by the BSP."
#elif (PHY_ENABLE_MASK == 0)
#error "We must at least enable one PHY!"
#elif ((PHY_ENABLE_MASK & ACTIVE_MAC_MASK) != PHY_ENABLE_MASK)
#error "Enabled copper PHYs must belong to active MACs."
#endif

#ifndef MAC_EEE_ENABLED
#define MAC_EEE_ENABLED 1 /* Upstream boot behavior unless overridden. */
#elif (MAC_EEE_ENABLED != 0) && (MAC_EEE_ENABLED != 1)
#error "MAC_EEE_ENABLED must be either 0 or 1."
#endif

/* The addresses below are ASIC byte offsets for 32-bit words.
 * The PHY advertisement registers further down use 16-bit MMD accesses. */
#define REG_MAC_GLOBAL_INIT     0x5FD4u /* MAC_L2_GLOBAL_CTRL0. */
#define MAC_GLOBAL_INIT_MASK   0x00180000UL /* Set bits 19 and 20 together. */
#define REG_MAC_PORT_CTRL_BASE 0x1238u /* MAC_L2_PORT_CTRL for MAC0. */
#define REG_MAC_AUX_INIT        0x0B7Cu /* RS_LAYER_CONFIG. */
#define MAC_AUX_INIT_MASK       (1UL << 5) /* RS_LINK_FAULT_INDI_OFF. */
#define REG_MAC_FC_BASE         0x7124u /* FC_PORT_ACT_CTRL for MAC0. */
#define REG_MAC_EEE_BASE        0x125Cu /* EEE_CTRL for MAC0. */
#define MAC_PORT_STRIDE         0x0100u /* 256 bytes between MAC blocks. */
#define MAC_FC_STRIDE           4u /* One 32-bit flow-control word per MAC. */
#define MAC_PORT_PRESET         0x00000F77UL /* Decoded in mac_init(). */
#define MAC_FC_PRESET           0x00001050UL /* ACT = 1, ALLOW_PAGE_CNT = 80. */
#define HW_CONF_MAC_INIT_MASK   (1UL << 0) /* DW8051_READY. */

#define MAC_EEE_RX_ENABLE       (1UL << 0) /* EEE_PORT_RX_EN. */
#define MAC_EEE_TX_ENABLE       (1UL << 1) /* EEE_PORT_TX_EN. */
#define PHY_EEE_MMD             7u /* Auto-negotiation MMD. */
#define PHY_EEE_ADV_REG         0x003Cu /* EEE advertisement word 1. */
#define PHY_EEE_ADV2_REG        0x003Eu /* EEE advertisement word 2. */
#define PHY_EEE_ADV_100M        0x0002u /* Word 1 bit 1, 100BASE-TX. */
#define PHY_EEE_ADV_1G          0x0004u /* Word 1 bit 2, 1000BASE-T. */
#define PHY_EEE_ADV2_2G5        0x0001u /* Word 2 bit 0, 2.5GBASE-T. */

#define MAC_ACCESS_SHIFT        12u /* First polling bit in SMI_GLB_CTRL. */
#define MAC_ACCESS_MASK         (0x01FFUL << MAC_ACCESS_SHIFT) /* MAC0..8. */

void mac_init(void) __banked
{
    /* TOTAL covers all nine external slots on both profiles, including
     * unused MAC0..2 and disabled SFP MAC8 on Xiaomi. Add CPU MAC9.
     * MAC RX/TX start before VLAN installation. Keep early_lockdown()
     * ahead of these writes. */
    uint16_t mask = TOTAL_MAC_MASK | CPU_MAC_MASK;
    uint16_t addr = REG_MAC_PORT_CTRL_BASE;

    /* Set FWD_UNKN_OPCODE_EN[19] and FWD_INVLD_MAC_CTRL_EN[20],
     * also observed in the Xiaomi comparison. Preserve FWD_PAUSE_EN[21] and
     * FWD_PFC_EN[14]. Exceptional control-frame egress is unverified. */
    write_asic(REG_MAC_GLOBAL_INIT,
               read_asic(REG_MAC_GLOBAL_INIT) | MAC_GLOBAL_INIT_MASK);

    /* Decode the full 0x0F77 preset using the SDK's MAC_L2_PORT_CTRL.
     * [11:9] = 0b111 sets PER_PORT_RSTB, PER_PORT_RX_RSTB and PER_PORT_TX_RSTB.
     * [8:7] = 0b10 sets CLOCK_SWITCH and clears CFG_PORT_L_LPBK.
     * [6:4] = 0b111 sets ALWAYS_TX_CRC_RC_EN, PADDING_UND_SIZE_EN and RX_CHK_CRC_EN.
     * [3:0] = 0b0111 clears PASS_ALL_MODE_EN and sets BYP_TX_CRC, TX_EN and RX_EN.
     * An older upstream note associates bit 6 with 802.1Q. That conflicts
     * with the SDK field name. VLAN handling is programmed separately.
     * Each right shift advances one MAC and each address step is 0x100 bytes. */
    while (mask != 0u) {
        if (mask & 1u) {
            write_asic(addr, MAC_PORT_PRESET);
        }
        mask >>= 1u;
        addr += MAC_PORT_STRIDE;
    }

    /* Set RS_LINK_FAULT_INDI_OFF at 0x0B7C[5] as upstream does.
     * The effect on physical link-fault indications is unverified. */
    write_asic(REG_MAC_AUX_INIT,
               read_asic(REG_MAC_AUX_INIT) | MAC_AUX_INIT_MASK);
}

void mac_flow_control_init(void) __banked
{
    uint16_t mask = TOTAL_MAC_MASK | CPU_MAC_MASK;
    uint16_t addr = REG_MAC_FC_BASE;

    /* FC_PORT_ACT_CTRL = 0x1050 sets ACT[12] to 1 and
     * ALLOW_PAGE_CNT[11:0] to 0x50 (80). The page size and precise
     * congestion response are unknown. Advance by one 32-bit word
     * per MAC. Include CPU MAC9 without indexing a nine-slot BSP array. */
    while (mask != 0u) {
        if (mask & 1u) {
            write_asic(addr, MAC_FC_PRESET);
        }
        mask >>= 1u;
        addr += MAC_FC_STRIDE;
    }

    /* Set DW8051_READY[0] after programming flow control.
     * Leave the clock divider unchanged and NIC_EN[12] clear as set
     * by early_lockdown(). READY alone does not establish forwarding policy. */
    write_asic(REG_HW_CONF, read_asic(REG_HW_CONF) | HW_CONF_MAC_INIT_MASK);
}

void mac_eee_init(void) __banked
{
    uint16_t bit = 1u;
    uint16_t addr = REG_MAC_EEE_BASE;
    uint8_t mac;

    /* Use one SMI target bit per MAC, starting at bit 0. Xiaomi selects
     * internal PHYs 4..7. Sirivision also selects RTL8224 PHYs 0..3.
     * Write MAC controls before the PHY advertisements while PHYs are
     * disabled. Actual EEE use depends on link partner negotiation. */
    for (mac = 0u; mac < CPU_MAC; ++mac) {
        if (PHY_ENABLE_MASK & bit) {
#if MAC_EEE_ENABLED
            /* Write RX and TX enables (0x03) as a full 32-bit word. */
            write_asic(addr, MAC_EEE_RX_ENABLE | MAC_EEE_TX_ENABLE);

            /* Write full 16-bit words. Advertise 100M and 1G (0x06) at
             * MMD7:0x3C, then 2.5G (0x01) at MMD7:0x3E. No 5G or 10G. */
            (void)write_phy_mask(PHY_EEE_ADV_REG, bit, PHY_EEE_MMD,
                                 PHY_EEE_ADV_100M | PHY_EEE_ADV_1G);
            (void)write_phy_mask(PHY_EEE_ADV2_REG, bit, PHY_EEE_MMD,
                                 PHY_EEE_ADV2_2G5);
#else
            /* Clear MAC EEE controls and both PHY advertisement words.
             * This boot path omits the upstream PHY reset. */
            write_asic(addr, 0UL);
            (void)write_phy_mask(PHY_EEE_ADV_REG, bit, PHY_EEE_MMD, 0u);
            (void)write_phy_mask(PHY_EEE_ADV2_REG, bit, PHY_EEE_MMD, 0u);
#endif
        }
        bit <<= 1u;
        addr += MAC_PORT_STRIDE;
    }
}

void mac_access_enable(void) __banked
{
    /* This legacy API updates SMI_POLLING_MASK at 0x632C[20:12].
     * Xiaomi uses 0x0F8 for MAC3..7 and excludes unused MAC8.
     * Sirivision uses 0x1FF for MAC0..8. Preserve SMI_GLB_RST[21].
     * MAC RX/TX enables reside at 0x1238 + 0x100 * mac. */
    uint32_t value = read_asic(REG_SMI_GLB_CTRL);
    value &= ~MAC_ACCESS_MASK;
    value |= (uint32_t)ACTIVE_MAC_MASK << MAC_ACCESS_SHIFT;
    write_asic(REG_SMI_GLB_CTRL, value);
}
