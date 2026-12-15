#ifndef MANBOMUX_FLASH_H_GUARD
#define MANBOMUX_FLASH_H_GUARD

#include <stdbool.h>
// Call after clock_init(). FLASH_DIO_ENABLED comes from the board profile.
// The firmware does not probe the flash for Dual I/O support.
void flash_init(bool enable_dio);
#endif
