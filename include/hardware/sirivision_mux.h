#ifndef MANBOMUX_SIRIVISION_MUX_H_GUARD
#define MANBOMUX_SIRIVISION_MUX_H_GUARD

/*
 * ManboMux / Sirivision SR-S25G2109F
 * PCB S25G1109FP V1.3, RTL8373 (non-N), RTL8224 and four internal PHYs.
 * Flash fitted to the reference board is a GigaDevice 25Q16ESIG (2 MiB).
 *
 * Board reference in RTLPlayground/firmware
 * machine/pcb/S25G1109FP_V1_3.c, machine.h, machine.c, boot.c,
 * rtl837x_init.c. See ACKNOWLEDGEMENTS.md for the research revision.
 *
 * Panel    MAC   PHY    Interface        Role
 *   1       0     0     RTL8224          WAN
 *   2       1     1     RTL8224          LAN
 *   3       2     2     RTL8224          LAN
 *   4       3     3     RTL8224          LAN
 *   5       4     4     Internal PHY     LAN
 *   6       5     5     Internal PHY     LAN
 *   7       6     6     Internal PHY     LAN
 *   8       7     7     Internal PHY     LAN
 *   9       8     -     SFP+             Tagged trunk (114 and 514)
 */

#ifdef NEEDS_STATIC_CONSTANT
#undef NEEDS_STATIC_CONSTANT

#include <stdint.h>

// Tables live in CODE to save XDATA. Panel indices start at 1, MAC
// indices at 0. The unused panel slot 0 gets -1 (no endpoint).
static const __code int8_t port_to_mac[10] = {
    -1, 0, 1, 2, 3, 4, 5, 6, 7, 8
};

// Only the nine external slots have panel numbers. CPU MAC9 is omitted.
static const __code int8_t mac_to_port[9] = {
    1, 2, 3, 4, 5, 6, 7, 8, 9
};

// Follow RTLPlayground's port_to_sds() control mapping. MAC0..3 share
// SDS0 over QXGMII, but only MAC3 selects this lane in the table. The
// SFP state machine must leave SDS0 alone to keep all four copper links.
// MAC8 selects SDS1. A -1 here means no independent lane selector.
static const __code int8_t mac_to_sds[9] = {
    -1, -1, -1, 0, -1, -1, -1, -1, 1
};

// SMI addresses 0..3 reach RTL8224 ports, 4..7 reach internal PHYs.
// MAC8 has no copper PHY. smi_init() packs -1 as a five-bit 0x1F.
// In MAC order, 0..5 yield 0x0A418820 at 0x644C, then 6, 7 and
// 0x1F yield 0x00007CE6 at 0x6450.
static const __code int8_t mac_to_phy[9] = {
    0, 1, 2, 3, 4, 5, 6, 7, -1
};

#endif /* NEEDS_STATIC_CONSTANT */

// Compare the upper 24 bits of REG_CHIP_ID with 0x837300.
// Zero selects the non-N PHY and SerDes initialization path.
#define EXPECTED_ASIC_CHIP_NUM  0x83730000UL
#define IS_CHIPSET_N            0

// Inclusive limits for one-based panel labels and zero-based MACs.
#define MIN_PORT_NUM            1
#define MAX_PORT_NUM            9
#define MIN_EXT_MAC_NUM         0
#define MAX_EXT_MAC_NUM         8

// Every external slot is both covered at startup and used for service.
// Neither mask includes CPU MAC9.
#define TOTAL_MAC_MASK          0x01FFu
#define ACTIVE_MAC_MASK         0x01FFu

// Bits 0 and 1 select the fixed QXGMII link and the pluggable trunk.
#define TOTAL_SDS_MASK          0x03u
#define ACTIVE_SDS_MASK         0x03u

#define RTL8224_SDS             0u // ASIC lane linked to the external PHY.
#define RTL8224_PHY_ADDR        0u // SMI target for RTL8224 MMD30 accesses.

// Upstream uses EPHY_RTL8224(GPIO_NA). No software-controlled PHY
// reset pin is specified. GPIO30 already serves module detection here.
#define RTL8224_RESET_GPIO      0xFFu

// The only trunk is panel port 9, mapped to MAC8 and SDS1.
#define TRUNK_MAC               8u
#define TRUNK_SDS               1u

// 0x6330 allocates two bits per MAC. MAC0..7 use 01 for copper,
// while MAC8 uses 00 for the SFP/SerDes path.
#define PHY_TYPE_MASK           0x00005555UL
// Select all eight copper PHYs at 0x6334. The global polling mask
// in 0x632C[20:12] is programmed independently.
#define PHY_POLLING_MASK        0x00FFu
// Select the same eight SMI targets for the MMD31:0xA610 enable write.
#define PHY_ENABLE_MASK         0x00FFu

// 0x0C selects local PHY indices P2 and P3 in each four-PHY group.
// Internal MDI uses ASIC 0x0A90[3:0] (RTLPlayground's MDI_DEFAULT).
// The second macro is applied independently at the RTL8224 over MMD30.
#define PHY_MDI_REVERSE         0x0Cu
#define RTL8224_MDI_REVERSE 0x0Cu
#define MAC_EEE_ENABLED         1 // Request IEEE 802.3az on copper.

// The upstream profile leaves flash_sio unset. Select Dual I/O for
// mapped flash reads and instruction fetches.
#define FLASH_DIO_ENABLED       1

// The module is present when GPIO30 is low. High on GPIO37 signals
// loss of light. 0xFF marks an unconnected TX_DISABLE pin.
#define SFP_DETECT_GPIO         30u
#define SFP_LOS_GPIO            37u
#define SFP_TX_DISABLE_GPIO     0xFFu

// Panel button, released high and pressed low. Separate from PHY reset.
#define RESET_BUTTON_GPIO       54u

// GPIO40 carries SCL3 (shared pad with MDC1). GPIO39 carries SDA4.
// The I2C controller selects clock and data channels independently.
#define SFP_I2C_SCL             40u
#define SFP_I2C_SDA             39u
#define SFP_I2C_SCL_BUS         3u
#define SFP_I2C_SDA_BUS         4u

#endif /* MANBOMUX_SIRIVISION_MUX_H_GUARD */
