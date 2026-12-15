#ifndef MANBOMUX_INIT_SERDES_H_GUARD
#define MANBOMUX_INIT_SERDES_H_GUARD

#include <stdint.h>
#include <stdbool.h>

/* Derived from RTLPlayground (MIT). See the notice in init/serdes.c.
 * Most values map directly to a five-bit SDS_MODE_SEL field. The SFP
 * code maps EEPROM rates to these mode codes before calling the PCS.
 * Two requests need special handling in sds_pcs_config(). */
typedef enum sds_mode {
    SDS_10G_QXGMII = 0x00, /* API selector only. SDS0 uses mode 0x0D, USX submode 2. */
    SDS_SGMII     = 0x02,
    SDS_1000BASEX = 0x04,
    SDS_100FX     = 0x05,
    SDS_2G5_SGMII = 0x12,
    SDS_2500BASEX = 0x16,
    SDS_10GBASER  = 0x1A,
    SDS_OFF       = 0x1F   /* SDS1 uses 0x1F. Xiaomi SDS0 uses 0x02 with RX forced off. */
} sds_mode;

/* At boot, run after smi_init() and before sds_disable_all(). */
void sds_init(void) __banked;

/* Write the upstream global mode preset at boot. Individual lanes
 * still need the power sequence in sds_pcs_config(). */
void sds_disable_all(void) __banked;

/* Initialize the timers, SMI and SerDes first. Call from the foreground
 * only. This function blocks and cannot be reentered.
 *
 * Xiaomi requests OFF for both lanes at boot. Sirivision requires QXGMII
 * on SDS0 for the RTL8224 and requests OFF for SDS1. Only the trunk lane
 * is reconfigured on hot-plug (Xiaomi SDS0 or Sirivision SDS1).
 *
 * sds_id is 0 or 1. en_inband selects in-band autonegotiation on QXGMII,
 * SGMII and BASE-X. OFF, 100FX and 10GBASE-R ignore it.
 * Invalid requests return false before any register access. A true return
 * means the sequence finished. Track the last power request separately
 * from the mode field, and check actual link status at the MAC.
 * This function leaves VLAN membership and port isolation unchanged. */
bool sds_pcs_config(uint8_t sds_id, sds_mode mode,
                    bool en_inband) __banked;

#endif
