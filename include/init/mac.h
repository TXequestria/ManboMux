#ifndef MANBOMUX_INIT_MAC_H_GUARD
#define MANBOMUX_INIT_MAC_H_GUARD

/* switch_init() calls these four routines in order. Program the MACs,
 * including unused slots, while copper PHYs are disabled. Early port
 * isolation remains in effect during this sequence. */
void mac_init(void) __banked;

/* Apply flow-control presets and set DW8051_READY. This routine
 * does not negotiate PAUSE with a link partner. */
void mac_flow_control_init(void) __banked;

/* Apply MAC_EEE_ENABLED to the MAC and PHY advertisements of all
 * selected copper ports. No extra PHY reset is issued. */
void mac_eee_init(void) __banked;

/* Call after phy_enable_all(). Despite the legacy name this sets
 * SMI_POLLING_MASK at 0x632C. Separate controls govern MAC RX/TX,
 * VLAN membership and forwarding permissions. */
void mac_access_enable(void) __banked;

#endif
