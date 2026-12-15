#pragma codeseg BANK1
#pragma constseg BANK1

#include "l2.h"
#include "asic.h"
#include "rtl837x_regs.h"
#include "vlan_policy.h"

/* Register sequence adapted from RTLPlayground/firmware,
 * rtl837x_port.c (marked public domain), port_l2_forget(),
 * port_l2_setup() and port_isolate().
 * All accesses below are 32-bit ASIC register accesses.
 */
/* L2_TBL_FLUSH_MODE selects entries. L2_TBL_FLUSH_CMD holds the
 * target MAC bitmap [9:0] and command/status bits [17:16].
 */
#define L2_FLUSH_CONFIG       0x53DCu
#define L2_FLUSH_CONTROL      0x53D4u
#define L2_FLUSH_EXEC         (1UL << 16u)
/* The SDK names bit 16 FLUSH_ACT and bit 17 FLUSH_BUSY. The upstream
 * wait mask polls the whole byte [23:16], including reserved [23:18].
 * The reason for polling those extra bits is unknown.
 */
#define L2_FLUSH_WAIT_MASK    0x00FF0000UL

/* L2_LRN_PORT_CONSTRT_CTRL starts at MAC0. Each four-byte register
 * has a 13-bit learning limit [12:0]. Keep the upstream setting
 * 0x1040 (4160). The reason for this exact threshold is unknown.
 */
#define L2_LEARN_LIMIT_BASE   0x5384u
#define L2_LEARN_LIMIT_STRIDE 4u
#define L2_LEARN_LIMIT_PRESET 0x00001040UL
/* L2_LRN_PORT_CONSTRT_ACT is shared. Only bit 0 is forced high. */
#define L2_LEARN_LIMIT_ACTION 0x4F80u
#define L2_LIMIT_FLOOD_BIT    1UL

/* Two VLAN_L2_LRN_DIS slots, each with ACT[13], VID[12:1], VALID[0]. */
#define L2_VLAN_LEARN_DIS_0   0x4E30u
#define L2_VLAN_LEARN_DIS_1   0x4E34u

/*
 * RTL837X Reserved Multicast Address (RMA) controls.
 *
 * The 48 IEEE RMA addresses (01:80:C2:00:00:00-2F)
 * are mapped to 17 hardware selectors, followed by
 * CDP, CSSTP and compound LLDP selectors.
 *
 * Source: Realtek RTL8373 SDK,
 * dal_rtl8373_rma.c and rtl8373_reg_list.c.
 */
/* One 32-bit RMA_OP_CTRL word per selector, 17 + 3 = 20 words. */
#define RMA_CTRL_BASE         0x4ECCu
#define RMA_CTRL_STRIDE       4u
#define RMA_CTRL_COUNT        20u

/* Use register order. A destination suffix cannot index this table
 * directly because one selector can cover several suffixes (hex).
 *   0..7   00, 01, 02, 03, {04..07, 09..0C, 0F}, 08, 0D, 0E
 *   8..16  10, 11, 12, {13..17, 19, 1B..1F}, 18, 1A, 20, 21, 22..2F
 *  17..19  CDP, CSSTP, compound LLDP
 * The first eight selectors cover all 16 suffixes from 00 through 0F.
 * The LLDP word is at 0x4ECC + 19 * 4 = 0x4F18. This map gives no
 * assignment for suffixes 30..3F.
 */
#define RMA_DROP_COUNT        8u
#define RMA_LLDP_CTRL         0x4F18u

/* RMA_ACT[5:4] encodes forward (0), trap (1), drop (2) or
 * forward without CPU (3). The constants include the four-bit shift.
 */
#define RMA_ACT_MASK          0x30UL
#define RMA_ACT_FORWARD       0x00UL
#define RMA_ACT_TRAP          0x10UL
#define RMA_ACT_DROP          0x20UL
#define RMA_ACT_FWD_NO_CPU    0x30UL

/* Bits 3..0 respectively bypass storm control, keep the C-tag,
 * bypass VLAN filtering and bypass port isolation. Clear all four.
 */
#define RMA_DIS_STORM_CTRL    (1UL << 3)
#define RMA_CKEEP             (1UL << 2)
#define RMA_VLAN_LEAKY        (1UL << 1)
#define RMA_PISO_LEAKY        (1UL << 0)

#define RMA_POLICY_MASK       (RMA_ACT_MASK       | \
                               RMA_DIS_STORM_CTRL | \
                               RMA_CKEEP          | \
                               RMA_VLAN_LEAKY     | \
                               RMA_PISO_LEAKY)

/* RMA_CFG[3] enables compound LLDP. Preserve trap priority [2:0]. */
#define RMA_GLOBAL_CFG        0x4F1Cu
#define RMA_LLDP_ENABLE       (1UL << 3)

/* 0x1FF spans external MAC slots 0..8. CPU MAC9 must stay outside
 * TOTAL, and ACTIVE may only use slots selected by TOTAL.
 */
#if ((TOTAL_MAC_MASK & 0x1FFu) != TOTAL_MAC_MASK) || \
    ((ACTIVE_MAC_MASK & TOTAL_MAC_MASK) != ACTIVE_MAC_MASK)
#error "Invalid external MAC masks."
#endif

static void wait_flush_free(void) {
    while (read_asic(L2_FLUSH_CONTROL) & L2_FLUSH_WAIT_MASK) {
        /* No timeout. If the engine stalls, startup never reaches unlock. */
    }
}

static void l2_flush_dynamic(void) {
    wait_flush_free();

    /* FLUSH_TYPE[2] = 0 and FLUSH_MODE[1:0] = 0 request a dynamic
     * flush by port. TOTAL covers all external slots, including inactive
     * ones that could retain old entries. Bit 9 stays clear to exclude
     * the CPU. Static and multicast tables may retain entries.
     */
    write_asic(L2_FLUSH_CONFIG, 0UL);
    write_asic(L2_FLUSH_CONTROL,
               L2_FLUSH_EXEC | TOTAL_MAC_MASK);

    wait_flush_free();
}

/*
 * Install a static RMA policy for a transparent,
 * VLAN-aware Layer 2 switch.
 *
 * Manbo policy forbids relaying IEEE RMA 00-0F between ports.
 * IEEE suffixes 10-2F, CDP and CSSTP may be forwarded
 * within their authorized VLAN, excluding the CPU.
 *
 * This function must be called before unlock_forwarding().
 */
static void init_rma_policy(void) {
    uint16_t addr = RMA_CTRL_BASE;
    uint32_t data;

    /*
     * Disable compound LLDP classification.
     * LLDP frames should follow the ordinary DA-based
     * RMA policy instead of a separate protocol action.
     * Preserve the global trap priority and reserved bits.
     */
    data = read_asic(RMA_GLOBAL_CFG);
    data &= ~RMA_LLDP_ENABLE;
    write_asic(RMA_GLOBAL_CFG, data);

    /* Replace [5:0] with drop (0x20) or forward without CPU (0x30).
     * Both leave CKEEP and the three bypass bits clear. Arbitration
     * when multiple classifiers match remains unverified.
     */
    for (uint8_t i = 0; i < RMA_CTRL_COUNT; i++) {
        data = read_asic(addr);

        data &= ~RMA_POLICY_MASK;

        if (i < RMA_DROP_COUNT || addr == RMA_LLDP_CTRL) {
            /* Keep a drop action even if compound LLDP is later enabled. */
            data |= RMA_ACT_DROP;
        } else {
            data |= RMA_ACT_FWD_NO_CPU;
        }

        write_asic(addr, data);
        addr += RMA_CTRL_STRIDE;
    }
}

void l2_init(void) __banked {
    uint16_t addr = L2_LEARN_LIMIT_BASE;
    uint16_t mask = TOTAL_MAC_MASK;

    init_rma_policy();

    l2_flush_dynamic();

    /* Apply the same limit to every external slot in TOTAL. Consume
     * bit 0 and advance one MAC per iteration, including inactive slots.
     */
    while (mask != 0u) {
        if (mask & 1u) {
            write_asic(addr, L2_LEARN_LIMIT_PRESET);
        }
        addr += L2_LEARN_LIMIT_STRIDE;
        mask >>= 1u;
    }

    /* Upstream intends flooding when the limit is reached. LRN_ACT
     * spans [1:0]. Setting only bit 0 leaves the result at 01 or 11
     * depending on the previous bit 1, so the final action is uncertain.
     */
    write_asic(L2_LEARN_LIMIT_ACTION,
               read_asic(L2_LEARN_LIMIT_ACTION) | L2_LIMIT_FLOOD_BIT);

    /* Zeroing both slots clears VALID[0] and removes VID exceptions. */
    write_asic(L2_VLAN_LEARN_DIS_0, 0UL);
    write_asic(L2_VLAN_LEARN_DIS_1, 0UL);

    /* Keep the isolation rows closed through the rest of setup. */
}

/* The one-hot ingress MAC bit identifies a row. Exclude the source
 * itself, CPU MAC9 and all inactive slots from candidate destinations.
 */
static uint16_t forwarding_mask(uint16_t bit) {
    /* A row is indexed only by its ingress MAC. The shared trunk
     * therefore needs the union of both access groups. VLAN filtering
     * must narrow that union to the group selected by the arriving VID.
     */
    if (bit == TRUNK_MAC_MASK) {
        return ACTIVE_MAC_MASK & ~bit;
    }
    if (VLAN_114_UNTAGGED_MASK & bit) {
        return VLAN_114_MEMBER_MASK & ~bit;
    }
    if (VLAN_514_UNTAGGED_MASK & bit) {
        return VLAN_514_MEMBER_MASK & ~bit;
    }
    /* A slot with no assigned role has no allowed destinations. */
    return 0u;
}

void unlock_forwarding(void) __banked {
    uint16_t addr = REG_PORT_ISOLATION_BASE;
    uint16_t present = TOTAL_MAC_MASK;
    /* Start at MAC0 and shift this one-hot mask left for each row. */
    uint16_t bit = 1u;

    /* main() calls this after VLAN, L2 and ACL setup with exclusive
     * access to the ASIC window. Each row takes effect independently.
     * Advance the byte address and bit even when skipping an index so
     * the row stays aligned with the hardware MAC number. TOTAL stops
     * before CPU MAC9.
     */
    while (present != 0u) {
        if (present & 1u) {
            /* Replace the whole row. Inactive slots, including Xiaomi's
             * spare SFP+ cage, get an empty destination set.
             */
            write_asic(addr, (uint32_t)forwarding_mask(bit));
        }
        addr += PORT_ISOLATION_STRIDE;
        present >>= 1u;
        bit <<= 1u;
    }
}
