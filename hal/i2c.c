// Compare the controller sequence in RTLPlayground's boot.c and
// rtl837x_pins.c. This implementation reads one EEPROM byte per call.
#pragma codeseg BANK1
#pragma constseg BANK1

#include "i2c.h"
#include "rtl837x_regs.h"
#include "hardware.h"
#include "asic.h"

// ASIC byte offsets for I2C master 1.
#define REG_I2C_MST_IF_CTRL  0x0414u  // Interface and timing controls.
#define REG_I2C_CTRL         0x0418u  // Address, routing, operation and status.
#define REG_I2C_CTRL2        0x041Cu  // Clock, delays, reset and master code.
#define REG_I2C_IN           0x0420u  // Memory offset [23:0].
#define REG_I2C_OUT          0x0424u  // Read data [7:0].

void i2c_init(void) __banked
{
    uint32_t data;

    // Use the existing zero encoding for hold time, clock delay, wait mode
    // and open-drain control. The electrical defaults are unknown.
    write_asic(REG_I2C_MST_IF_CTRL, 0);
    // 0x00100280 = (1UL << 20) | (0x50UL << 3). Preset the SFP EEPROM
    // address and one-byte offset encoding. Leave the trigger clear.
    write_asic(REG_I2C_CTRL, 0x00100280UL);
    // Use zero for SCL_FREQ, delay and master code fields. Leave reset
    // clear. The resulting bus frequency is unknown.
    write_asic(REG_I2C_CTRL2, 0);

    data = read_asic(REG_PIN_MUX_1);

    // Replace both GPIO_MDX1_SEL bits at 0x7F90[6:5] with 0b10.
    // Both boards use this setting for the shared SCL3 pin.
    data &= ~(3UL << 5);
    data |= (2UL << 5);

#if (defined(XIAOMIMUX) && !defined(SIRIVISIONMUX))

    // No additional pinmux settings required.

#elif (defined(SIRIVISIONMUX) && !defined(XIAOMIMUX))

    // Clear GPIO_SDA4_SEL[29] for Sirivision SDA4. Xiaomi uses SDA3.
    data &= ~(1UL << 29);

#else
#error "Unsupported hardware"
#endif

    write_asic(REG_PIN_MUX_1, data);
}

int16_t i2c_read(uint8_t device, uint8_t reg) __banked {
    if (device > 0x7F) {  // DEV_ADDR accepts an unshifted seven-bit address.
        return I2C_INVALID_ARG;
    }
    uint32_t ctrl = read_asic(REG_I2C_CTRL);

    // Wait for I2C_TRIG[0] to clear before changing the EEPROM offset.
    // Neither busy loop times out. A stuck transfer blocks the main loop.
    while (ctrl & 1) {
        ctrl = read_asic(REG_I2C_CTRL);
    }
    write_asic(REG_I2C_IN,(uint32_t)reg);  // Zero-extend the eight-bit offset.
    // Build a fresh control word. The two three-bit channel selectors can
    // differ. DATA_WIDTH stays at encoding zero for this one-byte read.
    ctrl =
      (1UL << 20)  // MEM_ADDR_WIDTH[21:20] = 1.
    | ((uint32_t)SFP_I2C_SCL_BUS << 13)  // SCL_OUT_SEL[15:13].
    | ((uint32_t)SFP_I2C_SDA_BUS << 10)  // SDA_OUT_SEL[12:10].
    | ((uint32_t)device << 3)  // DEV_ADDR[9:3].
    | 1UL;  // RWOP[2] = 0 for read, I2C_TRIG[0] = 1 to start.
    write_asic(REG_I2C_CTRL,ctrl);
    ctrl = read_asic(REG_I2C_CTRL);
    while (ctrl & 1) {
        ctrl = read_asic(REG_I2C_CTRL);
    }
    // Ignore the data register on failure. It may hold an earlier result.
    if (ctrl & 2) {  // I2C_FAIL[1].
        return I2C_ERROR;
    }
    return (int16_t)(read_asic(REG_I2C_OUT) & 0xFFUL);  // Only DATA[7:0] is valid.
}
