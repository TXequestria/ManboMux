// The initialization sequence closely follows RTLPlayground's
// rtl837x_flash.c. See ACKNOWLEDGEMENTS.md and NOTICE.md.
#pragma codeseg HOME
#pragma constseg HOME

#include "flash.h"

#define CMD_WRITE_STATUS 0x01u  // SPI Write Status Register.
#define CMD_FAST_READ 0x0Bu  // Single-line Fast Read.
#define CMD_FAST_READ_DIO 0xBBu  // Dual I/O Fast Read.

// 8051 bit addresses for transaction control. Poll bit 0 and start with bit 2.
static __sbit __at(0x80) FLASH_EXEC_BUSY;
static __sbit __at(0x82) FLASH_START_EXEC;

// 8051 byte addresses for the SPI controller configuration.
static __sfr __at(0xBC) FLASH_CONFIG;
static __sfr __at(0x9A) FLASH_MODE;
static __sfr __at(0x9B) FLASH_CLK_DIV;
static __sfr __at(0x9C) FLASH_CONF_RCMD;
static __sfr __at(0x9D) FLASH_DUMMY_CYCLES;
static __sfr __at(0x9E) FLASH_TCONF;

// Separate opcode latches for mapped reads and explicit commands.
static __sfr __at(0xB1) FLASH_CMD_READ;
static __sfr __at(0xB2) FLASH_CMD_OTHER;

// Flash data bytes 0..3. Only byte 0 is loaded for the status write.
static __sfr __at(0xAC) DATA_BYTE0;
static __sfr __at(0xAD) DATA_BYTE1;
static __sfr __at(0xAE) DATA_BYTE2;
static __sfr __at(0xAF) DATA_BYTE3;

// Three flash address bytes. This initialization issues no address write.
static __sfr __at(0xA9) ADDR_BYTE0;
static __sfr __at(0xAA) ADDR_BYTE1;
static __sfr __at(0xAB) ADDR_BYTE2;

// Save the board setting for mapped reads after the command completes.
// The initialization code stays in HOME.
static __xdata bool is_dio_enabled;

static void flash_configure_mmio(void) {
    while (FLASH_EXEC_BUSY) {}
    // Keep the read opcode, I/O mode and dummy count together. The original
    // settings pair 0xBB with four dummy cycles and 0x0B with eight.
    if (is_dio_enabled) {
        FLASH_MODE = 0x18;  // DIO setting, individual roles of bits 4 and 3 unknown.
        FLASH_CMD_READ = CMD_FAST_READ_DIO;
        FLASH_DUMMY_CYCLES = 4;
    }else{
        FLASH_MODE = 0;  // Single-line setting.
        FLASH_CMD_READ = CMD_FAST_READ;
        FLASH_DUMMY_CYCLES = 8;
    }
}

// Unused helper for single-line commands without dummy cycles.
static void flash_configure_sio(void) {
    while (FLASH_EXEC_BUSY) {}
    FLASH_MODE = 0;
    FLASH_DUMMY_CYCLES = 0;
}

void flash_init(bool enable_dio)
{
    // Preserve the existing controller settings. The field definitions for
    // FLASH_CONFIG and FLASH_TCONF are unknown. The divider values alone
    // do not establish an SPI clock rate or a safe limit for either board.
    FLASH_CONFIG = 9;  // 0x09 sets bits 3 and 0.
    is_dio_enabled = enable_dio;
    if (enable_dio)
    {
        FLASH_CONF_RCMD = CMD_FAST_READ_DIO;
        FLASH_CLK_DIV = 4;  // DIO divider setting.
    }
    else
    {
        FLASH_CONF_RCMD = CMD_FAST_READ;
        FLASH_CLK_DIV = 8;  // Single-line divider setting.
    }
    while (FLASH_EXEC_BUSY)
    {
    }
    FLASH_DUMMY_CYCLES = 8;  // Pre-command setting, exact timing rationale unknown.
    FLASH_MODE = 0;  // Use single-line command mode.
    FLASH_TCONF = 0x19;  // 0x19 sets bits 4, 3 and 0.
    // Request a status-register write with a zero payload. The protection
    // bits and write prerequisites depend on the flash part. The firmware
    // does not read back the resulting status here.
    FLASH_CMD_OTHER = CMD_WRITE_STATUS;
    DATA_BYTE0 = 0;

    FLASH_START_EXEC = 1;  // Submit the command.
    // Wait for the controller before restoring mapped reads for code fetches.
    flash_configure_mmio();
}
