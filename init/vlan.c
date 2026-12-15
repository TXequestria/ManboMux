// Compare RTLPlayground's rtl837x_port.c and the Realtek RTL8373
// VLAN table fields and accessors linked in NOTICE.md.
#pragma codeseg BANK1
#pragma constseg BANK1
#include "vlan.h"
#include "asic.h"
#include "vlan_policy.h"
#include "rtl837x_regs.h"

/* ACL and C-VLAN share the indirect table access (ITA) window.
 * Reserve it from the initial idle check through command submission.
 * No ISR may interleave another table operation. Wait for BUSY to
 * clear before staging a new entry.
 *
 * ITA_WRITE_DATA0 word A holds one 32-bit VLAN entry. In ITA_CTRL0,
 * table selector [10:8] = 3 selects C-VLAN and the 12-bit VID occupies
 * [27:16] of the 13-bit index [28:16]. Bit 1 selects write, and bit 0
 * starts execution on write and reports busy on read.
 */
#define TABLE_DATA_INPUT_A 0x5CB8
#define TABLE_CONTROL 0x5CAC

static void wait_table_free(void)
{

    uint32_t data = read_asic(TABLE_CONTROL);
    while (data & 1)
    {
        data = read_asic(TABLE_CONTROL);
    }
}

static void vlan_delete(uint16_t vid)
{
    /* Ordinary VID range is 1..4094. Zero and 4095 are special. */
    if (vid < 1 || vid >= 4095)
    {
        return;
    }
    wait_table_free();
    /* VLAN_TBL has no separate VALID bit. A zero entry removes all
     * members and clears tag and learning settings for this VID.
     */
    write_asic(TABLE_DATA_INPUT_A, 0);
    /* Mask to 12 bits, place the VID at bit 16 and issue a table 3
     * write with both WRITE and EXECUTE set (binary 11).
     */
    uint32_t data = (((uint32_t)(vid & 0b111111111111UL)) << 16) |
                    (0x03 << 8) | (0b11);
    write_asic(TABLE_CONTROL, data);
}

static void vlan_create(
    uint16_t vid,
    uint16_t member_mask,
    uint16_t untagged_mask)
{
    /* Leave priority VID 0 and reserved VID 4095 out of the table. */
    if (vid < 1 || vid >= 4095)
    {
        return;
    }
    wait_table_free();
    /* Follow RTLPlayground. Find members that require a tag and
     * complement that set across all external MAC slots. UNTAGSET
     * determines wire format only. A nonmember can have this bit set
     * without acquiring forwarding rights.
     */
    untagged_mask = TOTAL_MAC_MASK & ~(member_mask & ~untagged_mask);
    uint32_t data;
    /* Two ten-bit masks (0x3FF) cover MAC0..9. MBR occupies [9:0]
     * and UNTAGSET occupies [19:10]. CPU MAC9 is absent from both.
     */
    data = ((uint32_t)(member_mask & 0x3FF)) | (((uint32_t)(untagged_mask & 0x3FF)) << 10);
    /* SDK VLAN_TBL[25] selects independent VLAN learning (IVL), so
     * both VIDs can learn the same MAC separately. SVLAN_CHK_IVL_SVL
     * [24] stays clear. FID_MSTI[23:20] = 0 selects instance 0 in stp.c.
     */
    data |= (1UL << 25);
    write_asic(TABLE_DATA_INPUT_A, data);
    /* Same command as deletion. Only the staged entry differs. */
    data = (((uint32_t)(vid & 0b111111111111UL)) << 16) |
           (0x03 << 8) | (0b11);
    write_asic(TABLE_CONTROL, data);
}

/* 1919 is a valid VID that this project deliberately leaves empty.
 * After clearing 1..4094, create only 114 and 514. Use 1919 as the
 * fallback PVID for the trunk, unused slots and CPU. It carries no
 * management traffic. The number itself is a project convention.
 */
#define INVALID_VLAN 1919

static void vlan_set_pvid(void)
{
    wait_table_free();
    uint16_t odd_pvid;
    uint16_t even_pvid;
    uint16_t vlan_114_untagged_mask = VLAN_114_UNTAGGED_MASK;
    uint16_t vlan_514_untagged_mask = VLAN_514_UNTAGGED_MASK;
    /* The five VLAN_PORT_PB_VLAN words starting at 0x4E1C cover MACs
     * 0..9 in pairs. In each access mask, 1 tests the current even MAC
     * and 2 tests its odd neighbor. Keep the physical slot numbering
     * even when a board leaves some MACs unwired.
     */
    uint16_t addr = 0x4E1C;
    for (uint8_t round = 0; round < 5; round++)
    {

        if (vlan_114_untagged_mask & 1)
        {
            even_pvid = VLAN_114;
        }
        else if (vlan_514_untagged_mask & 1)
        {
            even_pvid = VLAN_514;
        }
        else
        {
            even_pvid = INVALID_VLAN;
        }
        if (vlan_114_untagged_mask & 2)
        {
            odd_pvid = VLAN_114;
        }
        else if (vlan_514_untagged_mask & 2)
        {
            odd_pvid = VLAN_514;
        }
        else
        {
            odd_pvid = INVALID_VLAN;
        }
        uint32_t data = read_asic(addr);
        /* Preserve [31:24]. Replace even PVID [11:0] and odd [23:12]. */
        data &= 0xFF000000UL;
        data |= ((((uint32_t)odd_pvid) << 12) | (uint32_t)even_pvid);
        write_asic(addr, data);
        /* Advance one 32-bit word and consume two bits in each mask. */
        addr += 4;
        vlan_114_untagged_mask >>= 2;
        vlan_514_untagged_mask >>= 2;
    }
}

void vlan_clear_all(void) __banked
{
    /* Clear 1..4094 only. The next ITA wait covers the final write. */
    for (uint16_t vid = 1; vid < 4095u; vid++)
    {
        vlan_delete(vid);
    }
}

/* Egress tag mode and acceptable frame type each use two bits per
 * MAC. The ingress membership filter takes one bit per MAC.
 */
#define VLAN_PORT_EGR_TAG 0x6738u
#define INGRESS_ACCEPT_MODE 0x4E10u
#define INGRES_MEMBERSHIP_FILTER 0x4E18
static void vlan_filter_policy(void)
{
    /* 0x3FF enables ingress membership checks for all ten MAC slots.
     * Frame type admission is a separate per-port check.
     */
    uint32_t data = read_asic(INGRES_MEMBERSHIP_FILTER);
    data |= 0x3FFUL;
    write_asic(INGRES_MEMBERSHIP_FILTER, data);
    data = read_asic(INGRESS_ACCEPT_MODE);
    /* Preserve [31:20]. Ten copies of binary 10 (0xAAAAA) initially
     * admit only frames classified as untagged on every MAC.
     */
    data &= 0xFFF00000UL;
    data |= 0x000AAAAAUL;

    /* Clear just the trunk's two bits and set 01 (tagged only). */
    data &= ~(0b11UL << (2u * TRUNK_MAC));
    data |= 0b01UL << (2u * TRUNK_MAC);

    write_asic(INGRESS_ACCEPT_MODE, data);
    /* Follow RTLPlayground and select SDK ORIGINAL (00) by clearing
     * all ten egress mode fields [19:0]. The VLAN table's UNTAGSET
     * should leave the service VID on the trunk and strip it on access.
     */
    data = read_asic(VLAN_PORT_EGR_TAG);
    data &= ~0x000FFFFFUL;
    write_asic(VLAN_PORT_EGR_TAG, data);
}

void vlan_install_policy(void) __banked
{
    vlan_create(VLAN_114, VLAN_114_MEMBER_MASK, VLAN_114_UNTAGGED_MASK);
    vlan_create(VLAN_514, VLAN_514_MEMBER_MASK, VLAN_514_UNTAGGED_MASK);
    vlan_set_pvid();
    vlan_filter_policy();
}

#define VLAN_CONTROL 0x4E14u
void vlan_enable(void) __banked
{
    wait_table_free();
    /* Write 0x04 to set CVLAN_FILTER[2] for egress membership
     * checking. TABLE_RST[3] stays clear. VID4095_TYPE[1] and
     * VID0_TYPE[0] both select the UNTAG class. A single VID 0 tag
     * should use the access PVID. Policy calls for rejecting VID 4095, but the
     * actual result depends on whether the ACL sees the original tag.
     * The ordering of those checks remains unverified.
     */
    write_asic(VLAN_CONTROL, 1UL << 2);
}
