#ifndef MANBOMUX_RTL837X_REGS_H_GUARD
#define MANBOMUX_RTL837X_REGS_H_GUARD

// ASIC byte offsets for 32-bit read_asic()/write_asic() transactions.
// 8051 SFRs, PHY MMDs and SerDes pages each have their own address space.
// Field names follow the Realtek RTL8373 SDK descriptors distributed by
// RuijieNetworksCommunity/rtl837x-gsw-driver (survey a1650c6a). See
// docs/registers.md for source links and limits on what they establish.

// Identification. The check in hal/chip.c uses only MODEL_NAME_INFO.
#define REG_CHIP_ID 0x0004u   // Model, character fields, test cut and version.
#define REG_CHIP_INFO 0x000Cu // CHIP_INFO, including RL_ID and RL_VID.
#define REG_CHIP_UUID 0x0010u // CHIP_UUID_REG, one 32-bit word.
#define REG_CHIP_LOT_NO 0x0014u // First lot number word, CHIP_LOT_NO_REG0.

// RST_GLB_CTRL_0 masks, defined here for reference.
#define REG_RESET 0x0024u
#define RESET_SOC_MASK (1UL << 0) // SW_CHIP_RST, distinct from the 8051 reset.
#define RESET_NIC_MASK (1UL << 2) // SW_NIC_RST.

// DW8051_CFG also holds READY[0], SPIF_CK2[8] and NIC_EN[12].
// Clock setup, MAC setup and lockdown share the word. READY alone
// gives no assurance about forwarding or port isolation.
#define REG_HW_CONF 0x6040u
#define CLOCK_DIV_SHIFT 4u // DW8051_RATE begins at bit 4.
#define CLOCK_DIV_MASK (3UL << CLOCK_DIV_SHIFT) // Two-bit field [5:4].

// One 32-bit word per ingress MAC. Initial lockdown visits slots 0..8,
// including unwired slots. The low ten bits can name CPU MAC9 as well,
// but neither board grants it an egress path in the service masks.
#define REG_PORT_ISOLATION_BASE 0x50C0u
#define PORT_ISOLATION_STRIDE 4u // Byte distance between adjacent rows.
#define PORT_ISOLATION_MASK 0x03FFUL // Destination MAC bitmap [9:0].

#define REG_MIRROR_CTRL 0x6048u // MIR_SET_CTRL, target, direction and enable.
#define REG_MIRROR_CONF 0x604Cu // RX source mask [25:16], TX mask [9:0].
#define MIRROR_ENABLE_MASK (1UL << 0) // MIR_EN.

// The two data directions and the global NIC_EN have separate controls.
#define REG_CPU_RX_CTRL 0x785Cu // NIC_RX_CTRL.
#define REG_CPU_TX_CTRL 0x7860u // NIC_TX_CTRL.
#define CPU_RX_ENABLE_MASK (1UL << 0) // RX_EN.
#define CPU_TX_ENABLE_MASK (1UL << 0) // TX_EN.
#define REG_CPU_TAG_AWARE_PORT_MASK 0x603Cu // PMSK[9:0], one bit per MAC.
#define REG_NIC_INT_STS 0x7854u // RXIS[1], TXES[0].
#define REG_NIC_INT_MSK 0x7858u // RXIE[1], TXEE[0].

// The first word has six 5-bit PHY addresses. The second is called
// PORT6_9 in the SDK, but only MAC6..8 have documented fields.
// Do not append a CPU address in the reserved bits above bit 14.
#define REG_SMI_PORT0_5_ADDR 0x644Cu
#define REG_SMI_PORT6_9_ADDR 0x6450u
#define REG_SMI_CTRL 0x6454u // MDC enables [14:12] and delay fields [11:0].
#define REG_SMI_MAC_TYPE 0x6330u // Two bits each for MAC0..8.
#define REG_SMI_PORT_POLLING 0x6334u // One selector per external slot.
#define REG_SMI_GLB_CTRL 0x632Cu // Global SMI polling mask [20:12].

// SDS0/SDS1 modes occupy [4:0] and [9:5]. Their USX submodes occupy
// [14:10] and [20:16]. Bit 15 is reserved between the submode fields.
#define REG_SDS_MODES 0x7B20u

#define REG_PIN_MUX_0 0x7F8Cu // LED pad selectors and flash control.
#define REG_PIN_MUX_1 0x7F90u // Includes GPIO_SDA4_SEL[29].
#define REG_PIN_MUX_2 0x7F94u // ACL output pad enables [3:0].

// 9 is the external slot count and the zero-based index of the CPU.
// Physical connectors are described in the BSP tables. In particular,
// TOTAL_MAC_MASK covers all slots even on Xiaomi's six-port board.
#define MAX_MAC_NUM 9u
#define CPU_MAC 9u
#define CPU_MAC_MASK (1u << CPU_MAC) // Bit 9, 0x200.

// These MACs control the two lanes. In QXGMII mode SDS0 serves multiple
// copper ports, so its control MAC alone cannot identify the trunk.
#define SDS0_MAC 3u
#define SDS1_MAC 8u

// Temperature monitor 1. The firmware clears only the latch enable.
// The result words are defined here without assuming a temperature scale.
#define REG_TM_CTRL2          0x0338u
#define TM_CTRL2_EN_LATCH     (1UL << 2) // REG_EN_LATCH.
#define REG_TM_RESULT         0x0340u // TM1_RESULT0, current sample fields.
#define REG_TM_RESULT_POWERON 0x0350u // TM1_RESULT4, power-on sample fields.

// Internal PHYs P0..P3 use one TX nibble each and one MDI bit each.
// The physical pair mapping of the TX nibble is unverified.
#define REG_PHY_TX_POLARITY_SWAP 0x0A94u // Four nibbles in [15:0].
#define REG_PHY_MDI_REVERSE       0x0A90u // MDI [3:0], PHY_R_FRC [7:4].

#endif
