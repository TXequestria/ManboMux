// Compare RTLPlayground's rtl837x_sfr.h, rtlplayground.c and
// rtl837x_phy.c for the command window and SMI operand packing.
/*
 * Low-level ASIC, SerDes and PHY register access.
 *
 * Execution contract:
 *
 * - All operations are synchronous and non-reentrant.
 * - Functions must not be called from interrupt handlers.
 * - Invalid parameters are rejected before any SFR is modified.
 * - Signed read results use -1 to indicate invalid parameters.
 * - Boolean write results indicate parameter validity and
 *   completion of the controller transaction.
 * - Hardware transactions have no timeout.
 */
#pragma codeseg HOME
#pragma constseg HOME
#include <stdint.h>
#include <stdbool.h>
#include "asic.h"
// ASIC, SerDes and SMI commands share the same 8051 SFR window.
// Writing 0xA0 submits a command. Startup places _XPAGE at 0x92 so that
// a page change cannot accidentally issue a command.
static __sfr __at(0xA0) EXEC_OPCODE;  // Command latch.
static __sfr __at(0xA1) EXEC_STATUS;  // Poll until zero.
static __sfr __at(0xA2) REG_ADDR_HB;  // ASIC address [15:8].
static __sfr __at(0xA3) REG_ADDR_LB;  // ASIC address [7:0].
// The four bytes at 0xA4..0xA7 hold a 32-bit word, most significant byte first.
static __sfr __at(0xA4) DATA_BYTE_3;  // [31:24]
static __sfr __at(0xA5) DATA_BYTE_2;  // [23:16]
static __sfr __at(0xA6) DATA_BYTE_1;  // [15:8]
static __sfr __at(0xA7) DATA_BYTE_0;  // [7:0]

// SerDes register selector and combined page/lane selector.
static __sfr __at(0x93) SDS_REG;
static __sfr __at(0x94) SDS_PAGE_ID;

// SMI register address, MMD command byte and low eight write targets.
static __sfr __at(0xC2) SMI_REG_HB;
static __sfr __at(0xC3) SMI_REG_LB;
static __sfr __at(0xC4) SMI_DEV;
static __sfr __at(0xC5) SMI_PHY_MASK;

// In these six commands, bits 3..2 select ASIC (0), SerDes (1) or SMI (2).
// Bit 1 distinguishes writes (1) from reads (0). Bit 0 is always set.
// These encodings alone do not establish what other opcodes would do.
typedef enum opcodes
{
    READ_REG = 1,
    WRITE_REG = 3,
    READ_SDS = 5,
    WRITE_SDS = 7,
    READ_SMI = 9,
    WRITE_SMI = 11
} opcodes;

// Load the operands before issuing the opcode. An interrupt handler using
// the same SFRs could overwrite a transaction in progress.
static void execute(opcodes code)
{
    EXEC_OPCODE = (uint8_t)code;
    while (EXEC_STATUS != 0)
    {
    }
}

uint32_t read_asic(uint16_t addr)
{
    // Split the 16-bit byte address into two 8-bit SFRs.
    REG_ADDR_LB = (uint8_t)addr;
    REG_ADDR_HB = (uint8_t)(addr >> 8);
    execute(READ_REG);
    // Widen each byte before moving it to its bit position. SDCC uses a
    // 16-bit int, which would lose the upper half of the result.
    return (
        ((uint32_t)DATA_BYTE_0) |
        (((uint32_t)DATA_BYTE_1) << 8) |
        (((uint32_t)DATA_BYTE_2) << 16) |
        (((uint32_t)DATA_BYTE_3) << 24));
}

void write_asic(uint16_t addr, uint32_t data)
{
    REG_ADDR_LB = (uint8_t)addr;
    REG_ADDR_HB = (uint8_t)(addr >> 8);
    // Stage the word in 8-bit slices before submitting the write.
    DATA_BYTE_0 = (uint8_t)data;
    DATA_BYTE_1 = (uint8_t)(data >> 8);
    DATA_BYTE_2 = (uint8_t)(data >> 16);
    DATA_BYTE_3 = (uint8_t)(data >> 24);
    execute(WRITE_REG);
    return;
}

int32_t read_serdes(uint8_t sds_reg, uint8_t page, bool sds_id)
{
    // The page occupies seven bits. A negative result is outside 0..65535.
    if (page > 127)
    {
        return -1;
    }
    SDS_REG = sds_reg;
    uint8_t id = (uint8_t)sds_id;
    // Pack the page into bits 7..1 and the lane number into bit 0.
    SDS_PAGE_ID = (page << 1) | (id);
    execute(READ_SDS);
    return (int32_t)(((uint16_t)DATA_BYTE_0) |
                     (((uint16_t)DATA_BYTE_1) << 8));
}

bool write_serdes(
    uint8_t sds_reg,
    uint8_t page,
    bool sds_id,
    uint16_t data)
{
    // Pages above 0x7F would wrap when packed with the lane bit.
    if (page > 127)
    {
        return false;
    }
    DATA_BYTE_0 = (uint8_t)data;
    DATA_BYTE_1 = (uint8_t)(data >> 8);
    SDS_REG = sds_reg;
    uint8_t id = (uint8_t)sds_id;
    SDS_PAGE_ID = (page << 1) | (id);  // Same layout as read_serdes().
    execute(WRITE_SDS);
    return true;
}

int32_t read_phy(uint16_t reg, uint8_t phy_id, uint8_t dev_id)
{
    // The read API accepts indices 0..63. Actual PHY wiring is board-specific.
    if (phy_id > 63)
    {
        return -1;
    }
    // Only five bits are available for the MMD device number.
    if (dev_id > 31)
    {
        return -1;
    }
    SMI_REG_HB = (uint8_t)(reg >> 8);
    SMI_REG_LB = (uint8_t)reg;
    // A single read uses DATA_BYTE_2 for the PHY index. The low two
    // bytes carry the 16-bit result.
    DATA_BYTE_2 = phy_id;
    // SMI_DEV[7:3] carries the MMD. Both paths set bit 1 (0x02).
    // Its exact hardware meaning is unknown.
    SMI_DEV = ((dev_id << 3) | 2);
    execute(READ_SMI);
    return (int32_t)(((uint16_t)DATA_BYTE_0) |
                     (((uint16_t)DATA_BYTE_1) << 8));
}

bool write_phy_mask(
    uint16_t reg,
    uint16_t phy_mask,
    uint8_t dev_id,
    uint16_t data)
{
    if (dev_id > 31) {
        return false;
    }
    // Require at least one target and restrict the bitmap to bits 8..0.
    if ((phy_mask == 0) || (phy_mask > 0x1FF)) {
        return false;
    }
    DATA_BYTE_1 = (uint8_t)(data>>8);
    DATA_BYTE_0 = (uint8_t)data;
    // Write targets form a bitmap. SFR 0xC5 holds bits 7..0 and SMI_DEV[0]
    // holds bit 8. Passing a PHY index here would select the wrong set.
    SMI_PHY_MASK = (uint8_t)phy_mask;
    SMI_REG_HB = (uint8_t)(reg >> 8);
    SMI_REG_LB = (uint8_t)reg;
    SMI_DEV = (uint8_t)(
        ((phy_mask >> 8) & 1) |  // Ninth PHY target.
        ((dev_id & 0x1F) << 3) |  // Five-bit MMD number.
        (0x02u)  // Fixed bit shared with reads.
    );
    execute(WRITE_SMI);
    return true;
}

static __sfr __at(0xB9) SFR_B9;
static __sfr __at(0xBA) SFR_BA;

// RTLPlayground also writes this SFR pair in rtlplayground.c.
// Keep the managed-mode startup sequence in this order. The individual
// SFR bit meanings are unknown. early_lockdown() sets up isolation later.
void enter_managed_mode(void) {
    SFR_B9 = 0x00;  // Clear the entire byte.
    SFR_BA = 0x80;  // Write bit 7 high and clear bits 6..0.
}
