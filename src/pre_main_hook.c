#pragma codeseg HOME
// Run before the C runtime initializes XDATA. Clear the flash page mapping
// at SFR 0x97 first. Returning 0 tells SDCC to perform normal zeroing and
// static data copies. Initialized __xdata globals are unavailable here.
unsigned char __sdcc_external_startup(void) {
    static __sfr __at(0x97) MAP_FLASH_PAGE_TO_XDATA;
    MAP_FLASH_PAGE_TO_XDATA = 0;
    return 0;
}

// Export SFR 0x96 as _PSBANK for the assembly bank-switch trampoline.
__sfr __at(0x96) PSBANK;

// SDCC exports this symbol as __XPAGE for paged MOVX accesses in the CRT.
// RTL837x uses SFR 0x92. The conventional 8051 P2 address (0xA0) would
// issue ASIC commands through EXEC_OPCODE when the runtime changes pages.
__sfr __at(0x92) _XPAGE;
