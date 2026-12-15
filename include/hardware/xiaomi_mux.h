#ifndef MANBOMUX_XIAOMI_MUX_H_GUARD
#define MANBOMUX_XIAOMI_MUX_H_GUARD

// Xiaomi SW-106T-A / MD09HT V30. See RTLPlayground's MD09HT_V30.c.
// Only translation units that need these CODE tables should define
// NEEDS_STATIC_CONSTANT before first including hardware.h.
// Panel ports start at 1. MACs start at 0. Never shift by a -1 sentinel.
#ifdef NEEDS_STATIC_CONSTANT
#undef NEEDS_STATIC_CONSTANT
#include <stdint.h>
// Index 0 is a placeholder. Ports 1..4 are copper. The two SFP+ cages
// are wired in reverse lane order (5 to MAC8, 6 to MAC3).
static const __code int8_t port_to_mac[7] = {
    -1,4,5,6,7,8,3
};
// MAC0..2 have no front-panel socket. MAC9 is the CPU, outside this array.
static const __code int8_t mac_to_port[9] = {
    -1,-1,-1,6,1,2,3,4,5
};
// Keep both physical lanes in the wiring map. Only SDS0 carries traffic.
static const __code int8_t mac_to_sds[9] = {
    -1,-1,-1,0,-1,-1,-1,-1,1
};
// Copper PHYs use SMI addresses 4..7. smi_init() packs each absent
// target as 0x1F (all five address bits set).
static const __code int8_t mac_to_phy[9] = {
    -1,-1,-1,-1,4,5,6,7,-1
};
#endif

// Inclusive limits of the panel numbers and wired external MAC indices.
#define MIN_PORT_NUM 1
#define MAX_PORT_NUM 6
#define MIN_EXT_MAC_NUM 3
#define MAX_EXT_MAC_NUM 8
// Initial isolation and dynamic FDB cleanup cover ALL nine external
// slots, including unwired MAC0..2 and unused MAC8. CPU MAC9 is excluded.
#define TOTAL_MAC_MASK 0x1FFu
// Bits 4..7 poll copper only. The type selector uses two bits per MAC,
// encoding 01 for MAC4..7. The global SMI polling mask is separate.
#define PHY_POLLING_MASK 0b11110000
#define PHY_TYPE_MASK 0x5500
#define TOTAL_SDS_MASK 0b11  // Two wired lanes, SDS0 and SDS1.
#define FLASH_DIO_ENABLED 1  // Select Dual I/O reads for mapped flash.
// Compare REG_CHIP_ID[31:8] with 0x837270 for RTL8372N. The low byte
// is ignored. IS_CHIPSET_N enables the N-specific PHY and PCS steps.
#define EXPECTED_ASIC_CHIP_NUM 0x83727000UL
#define IS_CHIPSET_N 1
#define PHY_MDI_REVERSE 0x03u  // Local PHY indices P0 and P1, bits [1:0].
#define PHY_ENABLE_MASK 0x00F0u // SMI targets 4..7 for MMD31 register 0xA610.
// Panel 6 is the trunk. Moving it requires synchronized changes to the
// GPIO wiring, active masks and both VLAN memberships.
#define TRUNK_MAC           3u
#define TRUNK_SDS           0u
#define ACTIVE_MAC_MASK     0x00F8u // MAC3 plus all four copper ports.
#define ACTIVE_SDS_MASK     0x01u   // SDS0 only. Panel 5 stays unused.
#define MAC_EEE_ENABLED  1          // Request IEEE 802.3az on copper.

// GPIO37 is low when a module is present. On Sirivision the same pin
// reads loss of signal. Here 0xFF means unconnected (GPIO_INVALID).
#define SFP_DETECT_GPIO       37u
#define SFP_LOS_GPIO          0xFFu
#define SFP_TX_DISABLE_GPIO   0xFFu

// Physical GPIO numbers for the EEPROM clock and data lines.
#define SFP_I2C_SCL           40u
#define SFP_I2C_SDA           41u

// Controller selectors for the same wires, SCL3 and SDA3.
#define SFP_I2C_SCL_BUS 3u
#define SFP_I2C_SDA_BUS 3u

#endif
