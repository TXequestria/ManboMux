#pragma codeseg HOME
#pragma constseg HOME
#include "timer.h"

// 8051 timer SFRs. __sfr uses byte addresses and __sbit uses bit addresses.
static __sfr __at(0x88) TCON; // timer control
static __sfr __at(0x89) TMOD;  // Mode nibbles for Timer 1 and Timer 0.
static __sfr __at(0x8E) CKCON;  // Clock selection shared with clock_init().

// Timer 0
static __sfr __at(0x8A) TL0; // Counter low byte
static __sfr __at(0x8C) TH0; // Counter high byte
static __sbit __at(0x8D) TF0; // timer 0 overflow
static __sbit __at(0x8C) TR0; // timer 0 enable

// Timer 1
static __sbit __at(0x8F) TF1; // timer 1 overflow flag
static __sfr __at(0x8B) TL1;  // Timer 1 low byte.
static __sbit __at(0x8E) TR1; // timer 1 enable
static __sfr __at(0x8D) TH1;  // Timer 1 high byte.

// Timer 2
static __sfr __at(0xC8) T2CON;  // Mode, run control and interrupt flags.
static __sfr __at(0xCA) RCAP2L;  // Reload value [7:0].
static __sfr __at(0xCB) RCAP2H;  // Reload value [15:8].
static __sfr __at(0xCC) TL2;  // Counter [7:0].
static __sfr __at(0xCD) TH2;  // Counter [15:8].
static __sbit __at(0xCA) TR2;  // T2CON.2, run.
static __sbit __at(0xCF) TF2;  // T2CON.7, overflow.
static __sbit __at(0xCE) EXF2;  // T2CON.6, external flag.

void timer_init(void)
{
    // Stop Timers 0 and 1 before changing CKCON[5:3].
    TR0 = 0;
    TR1 = 0;
    CKCON &= (~0b111000);
    CKCON |= 0b011000;  // Timers 0 and 1 use /4. Timer 2 uses /12.
    T2CON = 0;  // Stop Timer 2, clear flags and select auto-reload.
    // At 125 MHz / 12, 65536 - 0x348D = 52083 ticks, about 5 ms.
    // Use the same value for the initial count and all subsequent reloads.
    RCAP2H = 0x34;
    RCAP2L = 0x8D;
    TH2 = 0x34;
    TL2 = 0x8D;
    // TMOD[7:4] = 2 selects Timer 1 in 8-bit auto-reload mode.
    // TMOD[3:0] = 1 selects Timer 0 in 16-bit mode for blocking delays.
    TMOD = 0b00100001;
    // With TH1 = TL1 = 0xEF, Timer 1 overflows every 17 counts.
    // The purpose of retaining this running timer is unknown.
    TH1 = 0xEF;
    TL1 = 0xEF;
    TR1 = 1;
    TR2 = 1;
}

void delay_ms(uint16_t ms)
{
    // At 125 MHz / 4, each millisecond takes 31250 ticks. Preload the
    // 16-bit counter with 65536 - 31250. Restarting Timer 0 each time
    // adds software overhead. Interrupts can extend the wait.
    const uint16_t reset = 0xFFFF - 31250 + 1;
    for (uint16_t count = 0; count < ms; count++)
    {
        TR0 = 0;
        TF0 = 0;
        TH0 = (uint8_t)(reset >> 8);  // Load the high byte first.
        TL0 = (uint8_t)reset;  // Truncate to the low byte.
        TR0 = 1;
        while (!TF0)  // Poll for overflow without a Timer 0 interrupt.
        {
        }
        TR0 = 0;
    }
    TF0 = 0;
}

// Timer 2 wakes the CPU and increments the counter. The main loop
// advances sfp_poll() once per call without catching up missed polls.
// On an 8051, volatile alone cannot make a 32-bit read atomic.
static volatile __xdata uint32_t ticks = 0;
// SDCC vector 5 handles Timer 2. Acknowledge both flags on entry.
void five_ms_t2_interrupt_handler(void) __interrupt(5)
{
    TF2 = 0;
    EXF2 = 0;
    ticks++;
}
