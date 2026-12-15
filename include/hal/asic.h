#ifndef MANBOMUX_HAL_ASIC_H_GUARD
#define MANBOMUX_HAL_ASIC_H_GUARD
#include <stdint.h>
#include <stdbool.h>
// The main loop must serialize access to these shared 8051 SFRs.
// Hardware polling has no timeout.
// ASIC operations transfer a 32-bit word at a 16-bit byte address.
// The caller handles field masks and register-specific access rules.
uint32_t read_asic(uint16_t addr);
void write_asic(uint16_t addr, uint32_t data);
// SerDes pages span 0..127. Both SerDes and PHY reads return a 16-bit
// value in 0..65535 or -1 on invalid input.
// A true write result means the parameters passed validation and the
// controller stopped reporting busy. Link state is checked separately.
int32_t read_serdes(uint8_t sds_reg, uint8_t page, bool sds_id);
bool write_serdes(
    uint8_t sds_reg,
    uint8_t page,
    bool sds_id,
    uint16_t data);
// Read one PHY by index (0..63) and MMD device number (0..31).
int32_t read_phy(uint16_t reg, uint8_t phy_id, uint8_t dev_id);
// Write to a nonempty nine-bit PHY bitmap. See the board profile for wiring.
bool write_phy_mask(
    uint16_t reg,
    uint16_t phy_mask,
    uint8_t dev_id,
    uint16_t data);
// Call before the first switch register access.
void enter_managed_mode(void);
#endif
