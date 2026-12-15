// See RTLPlayground's rtl837x_init.c for related temperature, LED,
// SerDes and MAC setup sequences. Board-specific ordering matters here.
#pragma codeseg BANK1
#pragma constseg BANK1

#include "switch.h"
#include "asic.h"
#include "rtl837x_regs.h"
#include "hardware.h"
#include "serdes.h"
#include "phy.h"
#include "mac.h"
#include "interrupt.h"

// No retries here. A rejected PCS request stops startup before unlock.
static void pcs_config_or_halt(
    uint8_t id,
    sds_mode mode,
    bool inband)
{
    if (!sds_pcs_config(id, mode, inband))
    {
        for (;;)
        {
            cpu_idle();
        }
    }
}

#ifdef SIRIVISIONMUX

// LED_GLB_ACTIVE assigns one polarity bit to each LED pad. The board
// selects active-low on pad 29. The physical indicator function is unknown.
#define REG_LED_GLB_ACTIVE 0x65D8u
#define LED29_ACTIVE_LOW (1UL << 29)

#endif

// Clear only TM1_CTRL2.REG_EN_LATCH (bit 2), preserving sample and bias
// settings. This firmware does not poll the temperature sensor.
static void tm_init(void)
{
    uint32_t ctrl = read_asic(REG_TM_CTRL2);
    ctrl &= ~TM_CTRL2_EN_LATCH;
    write_asic(REG_TM_CTRL2, ctrl);
}

void switch_init(void) __banked
{
    tm_init();

#ifdef SIRIVISIONMUX

    // Keep every other LED polarity unchanged.
    write_asic(
        REG_LED_GLB_ACTIVE,
        read_asic(REG_LED_GLB_ACTIVE) | LED29_ACTIVE_LOW);

#endif

    // sds_init() already accesses logical PHY0, MMD30 register 0x000D.
    // The later RTL8224 ID check guards the mode read inside
    // phy_rtl8224_config(). It does not precede this earlier access.
    sds_init();
    sds_disable_all();

    // The TX polarity preset applies to N silicon only.
    phy_tx_polarity_init();

#ifdef SIRIVISIONMUX

    // The external RTL8224 shares SDS0 across four copper ports.
    // Set up the PHY side first, then request QXGMII on the ASIC.
    // The last argument requests in-band operation from the PCS helper.
    phy_rtl8224_config();

    pcs_config_or_halt(
        RTL8224_SDS,
        SDS_10G_QXGMII,
        true);

    phy_rtl8224_mdi_init();

#else

    // Xiaomi panel 6 uses lane 0. Leave it off without in-band
    // negotiation until sfp_poll() identifies a module.
    pcs_config_or_halt(0u, SDS_OFF, false);

#endif

    // Lane 1 starts off on both boards. Xiaomi leaves panel 5 unused.
    // Sirivision later probes its trunk module on panel 9.
    pcs_config_or_halt(1u, SDS_OFF, false);

    // Apply internal MDI wiring and quiesce copper during MAC/EEE setup.
    phy_mdi_init();
    phy_disable_all();

    mac_init();
    mac_flow_control_init();
    mac_eee_init();

    // Restore selected PHYs and set the global SMI polling mask.
    // main() installs VLAN, L2 and ACL state before opening isolation rows.
    phy_enable_all();
    mac_access_enable();
}
