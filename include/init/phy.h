#ifndef MANBOMUX_INIT_PHY_H_GUARD
#define MANBOMUX_INIT_PHY_H_GUARD

/* Apply the internal TX polarity preset on N silicon after sds_disable_all().
 * The Sirivision board has a separate RTL8224 initialization path. */
void phy_tx_polarity_init(void) __banked;

/* Set four internal MDI reversal bits to match the PCB wiring. */
void phy_mdi_init(void) __banked;

/* Run from the foreground after SMI setup and before MAC setup. The initial
 * disable mask is broader than the enable mask on Xiaomi. Early port isolation
 * still limits forwarding independently of PHY state. */
void phy_disable_all(void) __banked;

/* Restore the selected copper PHYs after MAC and EEE setup. This neither
 * waits for link nor changes the port isolation table. */
void phy_enable_all(void) __banked;

#ifdef SIRIVISIONMUX
/* Check the PHY ID, set the external QXGMII mode and apply the SDS0 patch. */
void phy_rtl8224_config(void) __banked;
/* Set the external MDI wiring after configuring the ASIC end of QXGMII. */
void phy_rtl8224_mdi_init(void) __banked;
#endif

#endif
