#ifndef MANBOMUX_HAL_I2C_H_GUARD
#define MANBOMUX_HAL_I2C_H_GUARD
#include <stdint.h>
void i2c_init(void) __banked;
// Read one byte at an eight-bit offset from a seven-bit device address.
// Check for a negative error code before casting to uint8_t.
int16_t i2c_read(uint8_t device, uint8_t reg) __banked;
#define I2C_ERROR -1  // Controller reported a failed transfer.
#define I2C_INVALID_ARG -2  // Device address exceeds seven bits.
#endif
