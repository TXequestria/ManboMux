#ifndef MANBOMUX_CLOCK_H_GUARD
#define MANBOMUX_CLOCK_H_GUARD
void clock_init(void);
// The reload values in timer.c assume this nominal 125 MHz clock.
// Recalculate them manually if the clock changes.
#define CPU_CLOCK_HZ 125000000UL
#endif
