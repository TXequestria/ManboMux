#ifndef MANBOMUX_INTERRUPT_H_GUARD
#define MANBOMUX_INTERRUPT_H_GUARD
void global_interrupt_disable(void);
// Assume both interrupt masks were cleared at startup. Enable only
// Timer 2 and the global interrupt gate.
void interrupts_enable(void);
// Execution resumes here on wake. Callers that must halt need a loop.
void cpu_idle(void);
// Declare Timer 2 vector 5 for SDCC. Never call this ISR directly.
void five_ms_t2_interrupt_handler(void) __interrupt(5);
#endif
