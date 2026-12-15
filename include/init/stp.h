#ifndef MANBOMUX_INIT_STP_H_GUARD
#define MANBOMUX_INIT_STP_H_GUARD

/* Set static states in MSTI 0. Isolation still gates forwarding. */
void stp_setup(void) __banked;

#endif
