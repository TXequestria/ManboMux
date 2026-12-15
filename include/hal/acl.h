#ifndef MANBOMUX_HAL_ACL_H_GUARD
#define MANBOMUX_HAL_ACL_H_GUARD

// After port isolation, disable lookup, request a reset and drop misses.
void acl_early_reset(void);
// Boot only. Install one template and five rules with lookup disabled.
// The foreground code needs exclusive access to the shared ACL/VLAN window.
void install_acl_policy(void);
// Enable ingress lookup. L2 still has to open the isolation rows.
void acl_enable(void);
#endif
