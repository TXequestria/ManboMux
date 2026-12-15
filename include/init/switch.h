#ifndef MANBOMUX_INIT_SWITCH_H_GUARD
#define MANBOMUX_INIT_SWITCH_H_GUARD
// Call once after timer and SMI setup. The VLAN policy and authorized
// isolation rows are still pending when this banked call returns.
void switch_init(void) __banked;
#endif
