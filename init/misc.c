// See RTLPlayground's rtl837x_igmp.c for related lookup setup and
// Realtek's dal_rtl8373_igmp.c for controls. Our port presets differ.
/* Configure link aggregation membership and multicast defaults.
 * l2.c sets the 20 RMA selectors. Separate paths such as RLDP/RLPP
 * and precedence when a reserved address also matches another protocol
 * remain unverified.
 */
#pragma codeseg BANK1
#pragma constseg BANK1

#include "misc.h"
#include "asic.h"
#include "vlan_policy.h"
#include "rtl837x_regs.h"

/* IGMP_CTRL controls the IGMP/MLD engine and its exceptions.
 * Bits 17 and 18 allow control traffic to bypass VLAN filtering and
 * port isolation, respectively. Multicast data has separate controls.
 */
#define REG_IGMP_CTRL 0x5290u
#define IGMP_MLD_ENABLE (1UL << 0)
#define IGMP_MLD_VLAN_LEAKY (1UL << 17)
#define IGMP_MLD_PISO_LEAKY (1UL << 18)

/* TRK_MBR_CTRL holds four link aggregation groups (0..3) at a
 * four-byte stride. Empty each member bitmap [9:0] to prevent a group
 * from substituting another physical egress port. The SDK's TRK name
 * here refers to aggregation, independent of our tagged VLAN trunk.
 */
#define LAG_MEMBER_CTRL_BASE 0x4F38u
#define LAG_GROUP_COUNT 4u
#define LAG_REGISTER_STRIDE 4u

void disable_lag(void) __banked
{
    uint16_t addr = LAG_MEMBER_CTRL_BASE;
    for (uint8_t i = 0; i < LAG_GROUP_COUNT; i++)
    {
        write_asic(addr, 0);
        addr += LAG_REGISTER_STRIDE;
    }
}

/* L2_CTRL selects the lookup key. IGMP_PORT_CTRL has one four-byte
 * word per MAC starting at MAC0. IGMP_ROUTER_PORT_CRTL is global.
 */
#define RTL837X_L2_CTRL 0x5350
#define RTL837X_IGMP_PORT_CFG 0x52A0u
#define IGMP_PORT_CFG_STRIDE 4u
#define RTL837X_IGMP_ROUTER_PORT 0x529Cu
void igmp_setup(void) __banked
{
    /* Clear 0x00060001 to disable processing [0] and both control
     * traffic exceptions [18:17]. Preserve FAST_LEAVE_EN and all other
     * fields. This write leaves the independent multicast data controls
     * at 0x5088 and 0x508C untouched. Their polarity is uncertain.
     */
    uint32_t igmp_ctrl = read_asic(REG_IGMP_CTRL);

    igmp_ctrl &= ~(IGMP_MLD_ENABLE |
                   IGMP_MLD_VLAN_LEAKY |
                   IGMP_MLD_PISO_LEAKY);

    write_asic(REG_IGMP_CTRL, igmp_ctrl);
    /* Clear LUT_IPMC_HASH at 0x5350[3] to select MAC-based multicast
     * lookup. The preceding write cleared the IGMP/MLD enable bit.
     */
    uint32_t data = read_asic(RTL837X_L2_CTRL);
    data &= (~((uint32_t)(1u << 3)));
    write_asic(RTL837X_L2_CTRL, data);
    uint16_t addr = RTL837X_IGMP_PORT_CFG;
    /* For external MACs 0..8, replace [14:0] with 0x6155. Skip CPU9.
     * [9:0] = 0x155 requests flood (01) for IGMPv1, v2, v3, MLDv1
     * and MLDv2 in order from the least significant pair.
     * [14:13] = 11 sets ALLOW_QUERY and ALLOW_REPORT.
     * [12:10] = 000 clears ALLOW_LEAVE, ALLOW_MRP and ALLOW_MC_DATA.
     * Which controls remain effective with the engine off is unverified.
     */
    for (uint8_t i = 0; i < MAX_MAC_NUM; i++)
    {
        data = read_asic(addr);
        /* Preserve [31:15], including MAX_GROUP_NUM[23:16]. */
        data &= 0xFFFF8000UL;
        data |= 0b110000101010101UL;
        write_asic(addr, data);
        addr += IGMP_PORT_CFG_STRIDE;
    }
    /* Clear the static router mask [9:0] and reserved [15:10].
     * Preserve the dynamic router allow mask [25:16]. This mask
     * specifies where dynamic learning is allowed.
     */
    data = read_asic(RTL837X_IGMP_ROUTER_PORT);
    data &= 0xFFFF0000UL;
    write_asic(RTL837X_IGMP_ROUTER_PORT, data);
}

/* Each protocol has a per-port lookup-miss action register and a
 * separate ten-bit bitmap of candidate flood destinations.
 */
#define RTL837X_IPV4_PORT_MC_LM_ACT 0x4F78
#define RTL837X_IPV6_PORT_MC_LM_ACT 0x4F7C
#define IPV4_UNKN_MC_FLD_PMSK 0x5368
#define IPV6_UNKN_MC_FLD_PMSK 0x536C
void multicast_flood_config(void) __banked
{
    /* Zero sets all ten two-bit actions [19:0] to 00, selecting
     * the corresponding flood mask on a lookup miss. Both masks
     * include every active external MAC. On trunk ingress, isolation
     * permits both access groups, so VLAN membership must restrict
     * delivery to the group selected by the VID.
     */
    write_asic(RTL837X_IPV4_PORT_MC_LM_ACT, 0);
    write_asic(RTL837X_IPV6_PORT_MC_LM_ACT, 0);
    write_asic(IPV4_UNKN_MC_FLD_PMSK, ACTIVE_MAC_MASK);
    write_asic(IPV6_UNKN_MC_FLD_PMSK, ACTIVE_MAC_MASK);
}
