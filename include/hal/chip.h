#ifndef MANBOMUX_CHIP_H_GUARD
#define MANBOMUX_CHIP_H_GUARD
#include <stdbool.h>
// Continue initialization only if the ASIC ID matches the selected board profile.
bool is_expected_hardware(void);
#endif
