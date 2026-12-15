// Compare init_smi() in RTLPlayground's boot.c. This routine builds
// the packed address words from the selected board's lookup table.
#pragma codeseg BANK1
#pragma constseg BANK1

#include "smi.h"
#include "asic.h"
#include "rtl837x_regs.h"
#include "timer.h"
/* Ask the BSP for a MAC-indexed copy of mac_to_phy[] in CODE space. */
#define NEEDS_STATIC_CONSTANT
#include "hardware.h"

void smi_init(void) __banked
{
    /* 0x6330 uses two bits per MAC (0b01 for copper). 0x6334 uses one
     * polling selector per MAC. Xiaomi selects MAC4..7 with 0x5500 and 0xF0.
     * Sirivision selects MAC0..7 with 0x5555 and 0xFF. mac_access_enable()
     * later programs a separate global mask at 0x632C including the trunk. */
    write_asic(REG_SMI_MAC_TYPE, PHY_TYPE_MASK);
    write_asic(REG_SMI_PORT_POLLING, PHY_POLLING_MASK);
    /* Set SMI_CTRL[14:12] to 0b111 to enable MDC0..2. Preserve the delay
     * fields in [11:0] and all upper bits. */
    uint32_t ctrl = read_asic(REG_SMI_CTRL);
    ctrl |= (0x7UL << 12);
    write_asic(REG_SMI_CTRL, ctrl);
    delay_ms(250); /* Upstream startup wait after MDC enable. Minimum unknown. */
    /* Pack six 5-bit MDIO addresses into 0x644C, MAC0 first. Unused slots
     * still consume five bits. A negative BSP entry maps to 31 (0x1F).
     * Polling is selected separately. The resulting words are 0x0A4FFFFF
     * on Xiaomi and 0x0A418820 on Sirivision. */
    uint32_t phy_addr = 0;
    for (uint8_t mac = 0; mac <= 5; mac++)
    {
        int8_t phy = mac_to_phy[mac];
        if (phy < 0)
        {
            phy_addr |= (0x1FUL << (5 * mac)); /* All five bits set for a vacant slot. */
        }
        else
        {
            phy_addr |= (((uint32_t)(phy & 0b11111)) << (5 * mac)); /* Keep five bits. */
        }
    }
    write_asic(REG_SMI_PORT0_5_ADDR, phy_addr);
    /* The SDK names 0x6450 PORT6_9 but defines fields only for MAC6..8.
     * Restart at bit 0 for MAC6. Both boards pack 6, 7 and 31 into 0x7CE6.
     * CPU MAC9 has no external address field. */
    phy_addr = 0;
    for (uint8_t mac = 6; mac <= MAX_EXT_MAC_NUM; mac++)
    {
        int8_t phy = mac_to_phy[mac];
        if (phy < 0)
        {
            phy_addr |= (0x1FUL << (5 * (mac - 6))); /* Vacant MAC8 PHY field. */
        }
        else
        {
            phy_addr |= (((uint32_t)(phy & 0b11111)) << (5 * (mac - 6))); /* MAC6..7. */
        }
    }
    write_asic(REG_SMI_PORT6_9_ADDR, phy_addr);
}
