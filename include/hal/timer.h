#ifndef MANBOMUX_TIMER_H_GUARD
#define MANBOMUX_TIMER_H_GUARD
#include <stdint.h>
// Configure the clock first. interrupts_enable() separately unmasks Timer 2.
void timer_init(void);
// Polling delay with exclusive use of Timer 0. Independent of Timer 2.
// Call only from foreground code.
void delay_ms(uint16_t ms);
#endif
