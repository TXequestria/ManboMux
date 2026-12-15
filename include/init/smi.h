#ifndef MANBOMUX_INIT_SMI_H_GUARD
#define MANBOMUX_INIT_SMI_H_GUARD

/* Call once between timer_init() and switch_init(). Set up port types,
 * polling selection and PHY addresses for the PHY and SerDes sequences. */
void smi_init(void) __banked;
#endif
