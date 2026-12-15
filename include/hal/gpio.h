#ifndef MANBOMUX_HAL_GPIO_H_GUARD
#define MANBOMUX_HAL_GPIO_H_GUARD

#define GPIO_INVALID 0xFFu  // Unwired or out-of-range pin.
#include <stdbool.h>
#include <stdint.h>
// Read a raw level (0 or 1) on GPIO0..62. An unwired pin (0xFF) returns
// GPIO_INVALID. Check the sentinel before testing the level.
uint8_t gpio_read(uint8_t pin) __banked;

// Write a raw level. The caller handles active-low signals.
void gpio_write(uint8_t pin, bool value) __banked;
void gpio_init(void) __banked;

#endif
