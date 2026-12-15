#ifndef MANBOMUX_VLAN_H_GUARD
#define MANBOMUX_VLAN_H_GUARD

/* With forwarding isolated, use the table window exclusively to clear
 * VIDs 1..4094. The last write may still be in progress on return.
 */
void vlan_clear_all(void) __banked;
/* After installation, enable egress filtering and classify special VIDs. */
void vlan_enable(void) __banked;
/* After clearing, create the two service VLANs. Set PVIDs, accepted
 * frame types and egress tag modes.
 */
void vlan_install_policy(void) __banked;
#endif
