// Compare the two-bit MSPT_STATE fields in the Realtek register map
// and RTLPlayground's rtl837x_stp.c. Only fixed states are used here.
#pragma codeseg bank1
#pragma constseg bank1

#include "stp.h"
#include <stdint.h>
#include "vlan_policy.h"
#include "asic.h"

/* Both VLANs select FID_MSTI = 0. Write only the first instance's
 * port states at the base of the SDK's 16-word MSPT_STATE array.
 * This fixed topology runs no STP state machine. See l2.c for BPDU
 * and other reserved destination handling.
 */
#define MSTP_STATES 0x5310u

static void stp_disable(void) {
    uint32_t data = 0;
    uint16_t mask = ACTIVE_MAC_MASK;

    /* Each MAC m occupies [2*m+1:2*m]. Consume one ACTIVE bit per
     * iteration for external slots 0..8. Set 11 (forwarding) for active
     * ports only. Inactive slots and CPU MAC9 [19:18] retain 00 in data.
     * Use a 32-bit literal so MAC8's field [17:16] survives the shift.
     */
    for (uint8_t mac = 0; mac < 9u; mac++) {
        if (mask & 1u) {
            data |= 0b11UL << (2u * mac);
        }

        mask >>= 1u;
    }

    write_asic(MSTP_STATES, data);
}

void stp_setup(void) __banked {
    stp_disable();
}
