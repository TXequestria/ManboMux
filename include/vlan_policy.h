#ifndef MANBOMUX_VLAN_POLICY_H_GUARD
#define MANBOMUX_VLAN_POLICY_H_GUARD

#include "hardware.h"

// Service VIDs are deployment choices. Access accepts untagged frames
// and single C-tags with VID 0, classified by ingress PVID. The trunk
// tags both domains and has no native VLAN. Keep the ACL TCI literals
// in hal/acl.c synchronized if either VID changes.
#define VLAN_114 114u // LAN
#define VLAN_514 514u // WAN

// Bit m selects MAC m. Xiaomi shares only MAC3 (panel 6). MAC8 (panel 5)
// has a socket but no membership. The bitmaps include the tagged trunk.
#if (defined(XIAOMIMUX) && !defined(SIRIVISIONMUX))
#define VLAN_114_MEMBER_MASK 0b00111000u // MAC4..5 (panels 1..2) plus MAC3.
#define VLAN_514_MEMBER_MASK 0b11001000u // MAC6..7 (panels 3..4) plus MAC3.
#elif (defined(SIRIVISIONMUX) && !defined(XIAOMIMUX))
// Sirivision shares only MAC8 (panel 9).
#define VLAN_114_MEMBER_MASK    0x01FEu // MAC1..7 (panels 2..8) plus MAC8.
#define VLAN_514_MEMBER_MASK    0x0101u // MAC0 (panel 1) plus MAC8.
#else
#error "Unsupported hardware platform."
#endif

#if !defined(TRUNK_MAC) || \
    !defined(ACTIVE_MAC_MASK) || \
    !defined(TOTAL_MAC_MASK)
#error "Incomplete BSP port configuration."
#endif

// A trunk must occupy one of the nine external slots (0..8).
#if (TRUNK_MAC < 0) || (TRUNK_MAC > 8)
#error "Invalid trunk MAC index."
#endif

#define TRUNK_MAC_MASK (1u << TRUNK_MAC)

// The intersection prevents access ports from joining both domains.
// The union must cover exactly the active set. Compile-time checks
// cannot determine how the PCB maps MACs to physical connectors.
#if (VLAN_114_MEMBER_MASK & VLAN_514_MEMBER_MASK) != TRUNK_MAC_MASK
#error "The trunk must be the only shared VLAN member."
#endif

#if (VLAN_114_MEMBER_MASK | VLAN_514_MEMBER_MASK) != ACTIVE_MAC_MASK
#error "VLAN membership must cover exactly the active MACs."
#endif

#if (ACTIVE_MAC_MASK & TOTAL_MAC_MASK) != ACTIVE_MAC_MASK
#error "Active MAC mask contains nonexistent MACs."
#endif

#if VLAN_114_MEMBER_MASK == TRUNK_MAC_MASK
#error "VLAN 114 has no access port."
#endif

#if VLAN_514_MEMBER_MASK == TRUNK_MAC_MASK
#error "VLAN 514 has no access port."
#endif

// Remove the trunk to get each domain's logical access set.
// vlan_create() can also set hardware UNTAG bits for non-members.
// Such bits carry no membership or forwarding permission.
#define VLAN_114_UNTAGGED_MASK \
    (VLAN_114_MEMBER_MASK & ~TRUNK_MAC_MASK)

#define VLAN_514_UNTAGGED_MASK \
    (VLAN_514_MEMBER_MASK & ~TRUNK_MAC_MASK)
#endif
