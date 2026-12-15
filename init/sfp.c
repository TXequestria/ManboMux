// Nonzero rate thresholds match sfp_rate_to_sds_config() in
// RTLPlayground's sfp.c. The zero-rate fallback reflects an observation
// of Xiaomi SFP behavior. No OEM register or patch table was imported.
#pragma codeseg BANK1
#pragma constseg BANK1
#include "sfp.h"
#include "serdes.h"
#include "i2c.h"
#include "gpio.h"
#include "hardware.h"
#include "asic.h"

/* Manage the BSP's single trunk slot after policy installation.
 * On Sirivision, SDS0 already serves the RTL8224. Retry only the trunk
 * lane so that hot-plug events never rerun switch_init() or change policy. */
typedef enum sfp_fsm_state
{
    ABSENT,
    POWERING_UP,
    PROBING,
    CONFIGURED
} sfp_fsm_state;
static __xdata sfp_fsm_state state = ABSENT;

/* Read the module's nominal signaling rate from its serial ID EEPROM.
 * A copper module can negotiate a different speed on its RJ45 side. */
#define SFP_EEPROM_ADDR 0x50u /* Seven-bit I2C device address. */
#define SFP_REG_ENCODING 0x0Bu /* Byte 11, line encoding. */
#define SFP_REG_RATE 0x0Cu /* Byte 12, nominal rate in units of 100 MBd. */
#define REG_SDS_MODES 0x7B20u /* ASIC SDS_MODE_SEL, two 5-bit main modes. */
#define REG_MAC_LINK_STATUS 0x63E8u /* ASIC MAC_LINK_STS, two link bitmaps. */

void sfp_poll(void) __banked
{
    /* is_on tracks software requests to the PCS. Module presence,
     * link status and forwarding permission are independent conditions. */
    static __xdata bool is_on = false;
    static __xdata uint8_t counter = 0;
    static __xdata uint8_t link_down_counter = 0;
    /* Count main-loop calls. At a nominal 5 ms per wakeup, 10 calls give
     * a 50 ms sampling interval and 100 give a 500 ms power-up wait.
     * Blocking work can lengthen both intervals. Missed ticks are not replayed. */
    counter++;
    if (counter < 10)
    {
        return;
    }
    else if (state == POWERING_UP && counter < 100)
    {
        return;
    }
    counter = 0;
    uint8_t detect = gpio_read(SFP_DETECT_GPIO);
    /* Only 0 and 1 are GPIO levels. Keep the current state on an invalid read. */
    if (detect > 1)
    {
        return;
    }
    /* The presence signal is active low. High means removed. Request
     * PCS OFF once for a running lane. Slot power stays on for the next probe. */
    if (detect == 1)
    {
        link_down_counter = 0;
        if (state != ABSENT)
        {
            state = ABSENT;
        }
        if (is_on)
        {
            sds_pcs_config(TRUNK_SDS, SDS_OFF, true);
            is_on = false;
        }
        return;
    }
    /* On first detection, allow the module to power up before querying it. */
    if (state == ABSENT)
    {
        link_down_counter = 0;
        state = POWERING_UP;
        return;
    }
    /* On Xiaomi, GPIO 0xFF yields GPIO_INVALID. Only 1 means loss of
     * signal on Sirivision. While LOS is high in CONFIGURED, keep the
     * existing mode and clear the link-down counter on each sample. */
    uint8_t los = gpio_read(SFP_LOS_GPIO);

    if ((los == 1) && (state == CONFIGURED))
    {
        // Re-probing on LOS alone is disabled.

        link_down_counter = 0;
        return;
    }
    if (state == POWERING_UP)
    {
        state = PROBING;
    }
    uint32_t data;
    data = read_asic(REG_MAC_LINK_STATUS);
    /* Read LINK_STS_9_0[9:0] using the MAC index (3 or 8).
     * MAC_LINK_STS_9_0[25:16] is a separate field. The lane ID is 0 or 1. */
    bool link_up = (data & (1UL << TRUNK_MAC)) != 0;
    if (!link_up && state == CONFIGURED)
    {
        /* After 100 qualifying down samples (about 5 s), request OFF
         * and return. The next probe uses EEPROM again. There is no
         * stepwise fallback to lower rates. */
        link_down_counter++;

        if (link_down_counter >= 100u)
        {
            state = PROBING;
            link_down_counter = 0;
            if (is_on)
            {
                is_on = false;
                sds_pcs_config(TRUNK_SDS, SDS_OFF, true);
            }
        }

        return;
    }
    /* Clear the count on recovery or probing. Skip EEPROM reads on a
     * configured link that is up and has an active software request. */
    link_down_counter = 0;
    if (state == CONFIGURED && link_up && is_on)
    {
        return;
    }
    /* Each lane occupies five bits. Shift by 0 or 5 and retain 0x1F.
     * SDS0 can read as SGMII while off, so also check is_on below. */
    data = read_asic(REG_SDS_MODES);
    uint8_t old_mode = (uint8_t)((data >> (TRUNK_SDS * 5u)) & 0x1FUL);
    int16_t rate = i2c_read(SFP_EEPROM_ADDR,
                            SFP_REG_RATE);

    /* Retry later on a signed read error. A successful byte read of
     * 0xFF is nonnegative and enters the 10G branch below. */
    if (rate < 0)
    {
        return;
    }
    sds_mode new_mode;
    /* Consult Encoding only at zero rate, as observed on the OEM path.
     * These code groups are host-side PCS heuristics. The reasons for
     * their exact boundaries are unknown. A failed encoding read selects
     * OFF, whereas a failed rate read above simply defers the probe. */
    if (rate == 0)
    {
        int16_t encoding = i2c_read(SFP_EEPROM_ADDR, SFP_REG_ENCODING);
        switch (encoding)
        {
        case 1: /* Encoding code 1 selects 1000BASE-X. */
            new_mode = SDS_1000BASEX;
            break;
        case 2: /* Codes 2 and 3 both select 100BASE-FX. Fall through. */
        case 3:
            new_mode = SDS_100FX;
            break;
        case 0: /* Codes 0, 4, 5 and 6 all select 10GBASE-R. */
        case 4:
        case 5:
        case 6:
            new_mode = SDS_10GBASER;
            break;
        default:
            /* Negative means read error. Other unrecognized codes still try 10G. */
            if (encoding < 0)
            {
                new_mode = SDS_OFF;
            }
            else
            {
                new_mode = SDS_10GBASER;
            }
        }
    }
    else if (rate < 3) /* Rate codes 1..2 select 100BASE-FX. */
    {
        new_mode = SDS_100FX;
    }
    else if (rate == 12 || rate == 13) /* 1.2 or 1.3 GBd maps to 1000BASE-X. */
    {
        new_mode = SDS_1000BASEX;
    }
    else if (rate > 24 && rate < 33) /* Codes 25..32 select 2500BASE-X. */
    {
        new_mode = SDS_2500BASEX;
    }
    else if (rate >= 0x62) /* Codes 98..255 select 10GBASE-R. */
    {
        new_mode = SDS_10GBASER;
    }
    /* Unsupported rate ranges 3..11, 14..24 and 33..97 leave the PCS off. */
    else
    {
        new_mode = SDS_OFF;
    }
    /* Reuse a matching mode only when the PCS was requested on and the
     * link is up. If already off, keep probing without repeating shutdown. */
    if (new_mode != SDS_OFF && (uint8_t)new_mode == old_mode && link_up && is_on)
    {
        state = CONFIGURED;
        return;
    }
    if (new_mode == SDS_OFF && !is_on)
    {
        state = PROBING;
        return;
    }
    /* Pass true for in-band negotiation in modes that use it.
     * A true return means the sequence finished. Link training may
     * still be in progress and is checked on later samples. */
    bool result = sds_pcs_config(TRUNK_SDS, new_mode, true);
    if (result && new_mode != SDS_OFF)
    {
        is_on = true;
        state = CONFIGURED;
    }
    else
    {
        state = PROBING;
    }
    if (result && new_mode == SDS_OFF)
    {
        is_on = false;
    }
}
