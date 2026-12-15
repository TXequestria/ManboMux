#ifndef MANBOMUX_INIT_L2_H_GUARD
#define MANBOMUX_INIT_L2_H_GUARD

/* After VLAN setup, configure RMA handling, flush dynamic FDB entries
 * and set learning limits. Leave isolation in place until policy is ready.
 */
void l2_init(void) __banked;

/* Final foreground step. The caller must finish all initialization
 * first. This writes one isolation row at a time without checking VLAN
 * or other hardware state. The rows do not switch atomically.
 */
void unlock_forwarding(void) __banked;

#endif
