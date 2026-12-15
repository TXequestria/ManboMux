#ifndef MANBOMUX_INIT_MISC_H_GUARD
#define MANBOMUX_INIT_MISC_H_GUARD

/* Clear membership in all four hardware link aggregation groups. */
void disable_lag(void) __banked;
/* Disable IGMP/MLD processing and its isolation exceptions. Set the
 * lookup mode, per-port actions and static router port mask.
 */
void igmp_setup(void) __banked;
/* Select candidate ports for unknown IPv4/IPv6 multicast. VLAN
 * membership and the isolation matrix must still limit delivery.
 */
void multicast_flood_config(void) __banked;
#endif
