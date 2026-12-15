#pragma codeseg HOME
#pragma constseg HOME
#include "chip.h"
#include "asic.h"
#include "hardware.h"
#include "rtl837x_regs.h"

bool is_expected_hardware(void) {
    uint32_t read_chip_id = read_asic(REG_CHIP_ID);
    // Compare MODEL_NAME_INFO[31:8] at 0x0004 with the board profile.
    // Exclude MODEL_CHAR_2ND[1:0], TEST_CUT and RTL_VID in the low byte.
    // This check cannot distinguish boards with the same ASIC or detect
    // the external RTL8224.
    read_chip_id &= 0xFFFFFF00UL;
    return read_chip_id == EXPECTED_ASIC_CHIP_NUM;
}
