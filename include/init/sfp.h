#ifndef MANBOMUX_INIT_SPF_H_GUARD
#define MANBOMUX_INIT_SPF_H_GUARD

/* Call only from the main loop. I2C and PCS timing can block an ISR.
 * Hot-plug handling and retries affect the designated trunk slot only.
 * They leave VLANs, ACLs and isolation rows unchanged. */
void sfp_poll(void) __banked;
#endif
