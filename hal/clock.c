#pragma codeseg HOME
#pragma constseg HOME
#include "clock.h"
#include "asic.h"
#include "rtl837x_regs.h"

static __sfr __at(0x8E) CKCON;  // 8051 clock control, also used by timer_init().

void clock_init(void) {
    // Clear the clock-control byte once. Repeating this after timer_init()
    // would change its timer prescalers.
    CKCON = 0;
    uint32_t conf = read_asic(REG_HW_CONF);
    // At 0x6040, keep NIC_EN[12] clear after early_lockdown() and preserve
    // DW8051_READY[0]. The timer calculations assume a nominal 125 MHz.
    conf &= (~0b110000UL);  // DW8051_RATE[5:4] = 0.
    conf |= (1UL<<8);  // Set the SPI flash clock bit SPIF_CK2[8].
    write_asic(REG_HW_CONF,conf);
}
