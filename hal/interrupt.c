#pragma codeseg HOME
#pragma constseg HOME
#include "interrupt.h"

static __sfr __at(0xA8) IE;  // Standard interrupt-enable byte.
static __sfr __at(0xE8) EIE;  // Extended interrupt-enable byte.

// Mask all standard and extended sources at startup. The old masks are
// discarded, so callers cannot use this to nest critical sections.
void global_interrupt_disable(void) {
    IE = 0;
    EIE = 0;
}

// These __sbit addresses select individual IE bits. For example, 0xAF
// selects IE.7 here even though byte SFR 0xAF holds flash data.
static __sbit __at(0xAF) EA;  // IE.7, global enable.
static __sbit __at(0xAD) ET2;  // IE.5, Timer 2.
static __sbit __at(0xAC) ES;  // IE.4, serial port.
static __sbit __at(0xAB) ET1;  // IE.3, Timer 1.
static __sbit __at(0xAA) EX1;  // IE.2, external interrupt 1.
static __sbit __at(0xA9) ET0;  // IE.1, Timer 0.
static __sbit __at(0xA8) EX0;  // IE.0, external interrupt 0.


// External interrupt enables in EIE[1:0].
static __sbit __at(0xE8) EX2;
static __sbit __at(0xE9) EX3;

// Standard interrupt priority.
static __sfr __at(0xB8) IP;

// Extended interrupt priority.
static __sfr __at(0xF8) EIP;
static __sbit __at(0xF9) PX3;  // EIP.1, external interrupt 3 priority.

// Extended interrupt control.
static __sfr __at(0x91) EXIF;

static __sfr __at(0x87) PCON;  // Power control.

void cpu_idle(void)
{
    // PCON[0] requests 8051 idle. The switch core retains its configuration.
    // In normal operation Timer 2 wakes the CPU.
    PCON |= 0x01u;
}

void interrupts_enable(void) {
    // After timer_init(), enable the Timer 2 source before opening the
    // global interrupt gate.
    ET2 = 1;
    EA = 1;
}
