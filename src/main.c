#pragma codeseg HOME
#pragma constseg HOME

// One cable carries LAN (VID 114) and WAN (VID 514) on a tagged trunk.
// The 8051 sets policy. The ASIC forwards frames independently of this loop.
// The order below separates physical link training from forwarding permission.
#include "acl.h"
#include "hardware.h"
#include "interrupt.h"
#include "early_lockdown.h"
#include "asic.h"
#include "clock.h"
#include "timer.h"
#include "flash.h"
#include "chip.h"
#include "smi.h"
#include "rtl837x_regs.h"
#include "switch.h"
#include "vlan.h"
#include "stp.h"
#include "l2.h"
#include "misc.h"
#include "gpio.h"
#include "i2c.h"
#include "sfp.h"

void main(void)
{
    // XDATA is ready. Take exclusive control of the register window and
    // request empty isolation rows for MAC0..8. The interval between reset
    // and completion of these writes has not been verified on the wire.
    global_interrupt_disable();
    enter_managed_mode();
    early_lockdown();
    // Suspend lookup, request table reset and select drop on a miss.
    // Port isolation must hold while ACL lookup is off.
    acl_early_reset();

    // ID mismatch stops normal startup before PHY setup and unlock. The
    // writes above have already happened. A matching ID cannot verify wiring.
    if (!is_expected_hardware())
    {
        for (;;)
        {
            cpu_idle();
        }
    }

    // Timer0 delays and Timer2 wakeups assume the configured CPU clock.
    // Both are needed by the subsequent SMI and PCS sequences.
    clock_init();
    flash_init(FLASH_DIO_ENABLED);
    timer_init();
    interrupts_enable();

    // Xiaomi clears the whole word, including ACL pad enables [3:0].
    // Sirivision clears only [3:2] in gpio_init() to retain [1:0].
    // These bits select output pins independently of ACL rule lookup.
#if defined(XIAOMIMUX) && !defined(SIRIVISIONMUX)
    write_asic(REG_PIN_MUX_2, 0);
#endif
    gpio_init();
    i2c_init();
    smi_init();

    // Issue deletion requests for ordinary VIDs 1..4094 on both boards.
    vlan_clear_all();

#ifdef SIRIVISIONMUX
    // Board-specific settling interval from the tested startup sequence.
    // 50 wakeups at a nominal 5 ms each give about 250 ms. The minimum
    // required delay and its underlying hardware dependency are unknown.
    for (uint8_t i = 0; i < 50; i++)
    {
        cpu_idle();
    }
#endif

    switch_init();

    // Copper links may already have carrier. Install members, PVIDs,
    // ingress checks and egress tag handling. VID 1919 is a fallback
    // PVID with no members. Do not create a forwarding entry for it.
    vlan_install_policy();
    vlan_enable();

    // Set reserved multicast actions and learning, fix MSTI 0 states and
    // empty each aggregation group. There is no spanning tree protocol loop.
    // igmp_setup() also clears the IGMP/MLD enable and both exception bits.
    l2_init();
    stp_setup();
    disable_lag();
    multicast_flood_config();
    igmp_setup();

    // Write four allow rules and one catch-all drop with lookup suspended.
    // ACLs check the ingress envelope, VLANs constrain the domain and
    // isolation rows bound physical destinations. Rows open one at a time.
    install_acl_policy();
    acl_enable();
    unlock_forwarding();

    // Only the trunk PCS follows SFP changes. Busy waits postpone polling.
    // CPU idle leaves the ASIC's existing forwarding state in effect.
    while (1)
    {
        sfp_poll();
        cpu_idle();
    }
}
