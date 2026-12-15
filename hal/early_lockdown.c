#pragma codeseg HOME
#pragma constseg HOME
#include "asic.h"
#include "early_lockdown.h"
#include "hardware.h"
#include "rtl837x_regs.h"

void early_lockdown(void)
{
    // Clear each selected ingress row, including disabled and unused slots.
    // Start with MAC0. Each bit advances the address by four bytes, even
    // when the board mask skips a slot.
    // The writes take effect one row at a time. Isolation before the first
    // write and during the sequence has not been verified.
    uint16_t addr = REG_PORT_ISOLATION_BASE;
    uint16_t mask = TOTAL_MAC_MASK;
    while (mask != 0)
    {
        if ((mask & 1) > 0)
        {
            write_asic(addr, 0);  // PMSK[9:0] = 0 permits no destination in this row.
        }
        mask >>= 1;
        addr += PORT_ISOLATION_STRIDE;
    }
    // Clear the entire mirror control word, including MIR_EN[0]. Clear
    // RX_EN[0] and TX_EN[0] separately on the CPU NIC.
    write_asic(REG_MIRROR_CTRL, 0);
    write_asic(
        REG_CPU_RX_CTRL,
        read_asic(REG_CPU_RX_CTRL) & ~CPU_RX_ENABLE_MASK);

    write_asic(
        REG_CPU_TX_CTRL,
        read_asic(REG_CPU_TX_CTRL) & ~CPU_TX_ENABLE_MASK);
    // Clear CPU tag awareness for external MAC slots 0..8 at 0x603C.
    // Leave the CPU bit (9) and reserved bits untouched.
    write_asic(
        REG_CPU_TAG_AWARE_PORT_MASK,
        read_asic(REG_CPU_TAG_AWARE_PORT_MASK) & ~0x1FFUL);
    // Clear NIC_EN[12] separately. Later clock and READY writes share 0x6040.
    write_asic(REG_HW_CONF, read_asic(REG_HW_CONF) & ~(1UL << 12u));
}
