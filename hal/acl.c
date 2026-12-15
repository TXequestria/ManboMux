// See the Realtek RTL8373 DAL rule and action layouts in
// dal_rtl8373_acl.c. Driver provenance and revision links are in NOTICE.md.
#pragma codeseg HOME
#pragma constseg HOME
#include "acl.h"
#include "asic.h"
#include "vlan_policy.h"

// Match only the ingress MAC and parsed C/S tags. Admitted traffic still
// goes through PVID assignment, VLAN membership and port isolation.
// IP, ARP and PPPoE share this policy. The union of the VLANs minus the
// shared trunk yields the access ports on either board. TOTAL_MAC_MASK
// also includes inactive slots, and MAC4..7 is specific to Xiaomi.
#define ACC_PORT_MASK ((VLAN_114_MEMBER_MASK | VLAN_514_MEMBER_MASK) & ~TRUNK_MAC_MASK)

// RTL8373 SDK register names and bit positions.
// 0x4810 ACL_CTRL[0] requests a table reset.
// 0x4818 ACL_PORT_EN[9:0] enables lookup per MAC, including CPU MAC9.
// 0x481C ACL_PORT_UNMATCH_PERMIT[9:0] permits misses where a bit is set.
// REG_ACL_MISSDROP describes the policy achieved by clearing those bits.
#define REG_ACL_RESET 0x4810
#define REG_ACL_ENABLE 0x4818
#define REG_ACL_MISSDROP 0x481C

// Call after requesting isolation on every external MAC. TABLE_RST has
// no completion handshake here. ITA BUSY below belongs to a separate
// interface. Software replaces only slots 0..4 and relies on the reset
// to invalidate the other slots. The reset's full scope is unverified.
void acl_early_reset(void)
{
    uint32_t data = read_asic(REG_ACL_ENABLE);
    // 0x3FF covers all ten MAC slots. Only ACL lookup stops here.
    data &= ~0x3FFUL;
    write_asic(REG_ACL_ENABLE, data);
    // Write bit 0 to request the ACL reset. VLAN clearing is separate.
    write_asic(REG_ACL_RESET, 1UL);
    // Clear every miss-permit bit, including bit 9 for the CPU.
    data = read_asic(REG_ACL_MISSDROP);
    data &= ~0x3FFUL;
    write_asic(REG_ACL_MISSDROP, data);
}

// First of five 64-bit ACL_TEMPLATE_CTRL registers.
#define ACL_TEMPLATE_BASE 0x4820u

typedef struct acl_template
{
    uint8_t fields[8];
} acl_template;

// IDs 0..4 select templates with eight one-byte extractor IDs each.
// An eight-byte stride puts F7..F4 at the base and F3..F0 at base + 4.
// Each word packs four bytes at shifts 0, 8, 16 and 24, independently
// of the ITA staging order below. Widen before shifting on SDCC, where
// int is only 16 bits wide.
static void template_write(uint8_t id, acl_template template)
{
    if (id >= 5)
    {
        return;
    }
    uint16_t hi_addr = ACL_TEMPLATE_BASE + 8 * id;
    uint16_t lo_addr = hi_addr + 4;
    uint32_t bits_lo = (uint32_t)template.fields[0] |
                       (uint32_t)template.fields[1] << 8 |
                       (uint32_t)template.fields[2] << 16 |
                       (uint32_t)template.fields[3] << 24;
    uint32_t bits_hi = (uint32_t)template.fields[4] |
                       (uint32_t)template.fields[5] << 8 |
                       (uint32_t)template.fields[6] << 16 |
                       (uint32_t)template.fields[7] << 24;
    write_asic(hi_addr, bits_hi);
    write_asic(lo_addr, bits_lo);
}

// Match bits use (data, care) pairs. Exact 0 is (0, 1), exact 1 is
// (1, 0), and a wildcard is (1, 1). A set care bit alone can still
// require 0. Avoid (0, 0).
//
// Each half of the rule occupies five 32-bit ITA words. Words A..D
// contain F1:F0, F3:F2, F5:F4, F7:F6 (high:low). Word E holds metadata.
//   [31:22] reserved, [21] VALID in the data half
//   [20:11] ingress MAC bitmap, [10:8] L4 format, [7:6] L3 format
//   [5] PPPoE, [4] S-tag, [3] C-tag, [2:0] template ID
// These are the encodings used by this firmware. Pack the words explicitly
// since the C struct groups the inputs in a different order.
typedef struct acl_rule
{
    uint32_t meta_data;
    uint16_t fields_data[8];

    uint32_t meta_care;
    uint16_t fields_care[8];

    uint32_t action[3];
    uint32_t action_ctrl;
} acl_rule;

// ACT_CTRL[5] enables the forwarding action in action[1][19:17].
// Replacing [8:0] also clears NOT, bypass, GPIO, policing/logging,
// remarking, priority and VLAN actions inherited from a previous rule.
#define ACL_ACT_FORWARD (1UL << 5)

// One 32-bit ACL_ACT_CTRL register per slot, starting at slot 0.
#define ACL_ACTION_CTRL_BASE 0x4848u
#define ACL_ACTION_CTRL_STRIDE 4u
// Index bit 7 selects the data half. With bit 7 clear, write care.
#define ACL_DATA_OR_FLAG 0x80u

// ITA_CTRL0 and two windows of five words each (A..E, four bytes apart).
// The policy installer only stages writes. READ_BASE documents the peer window.
#define REG_ITA_CTRL 0x5CACu
#define REG_ITA_WRITE_BASE 0x5CB8u
#define REG_ITA_READ_BASE 0x5CCCu
#define ITA_RW_STRIDE 4u

// Reading bit 0 reports busy. Writing it starts the operation.
// Bit 1 selects a write, so a write command sets both low bits.
#define ITA_BUSY (1UL << 0)
#define ITA_EXEC (1UL << 0)
#define ITA_WRITE (1UL << 1)

// ITA_CTRL0[10:8] selects the table and [28:16] carries its index.
#define ITA_SELECTOR_SHIFT 8u
#define ITA_INDEX_SHIFT 16u

// Table codes 1 and 2 address separate rule and action storage.
// Code 3 is shared with the C-VLAN installer in init/vlan.c.
#define ITA_SEL_ACL_RULE 1u
#define ITA_SEL_ACL_ACTION 2u
#define ITA_SEL_CVLAN 3u

// ACL and VLAN share the ITA control and staging registers. Only the
// foreground code may access them. After the HAL finishes its SFR
// transaction the table engine may still be busy. Wait for 0x5CAC[0].
static void ita_wait(void)
{
    while (read_asic(REG_ITA_CTRL) & ITA_BUSY)
    {
    }
}

// Boot only, with lookup disabled and the slot presumed empty. Each
// slot takes three ITA writes and one direct action-control write.
// Publish VALID last. This sequence would leave an existing VALID bit
// live during an in-place update.
static void write_acl(uint8_t id, acl_rule rule)
{
    // ACL_ACT_CTRL defines 96 hardware slots, indexed 0..95.
    if (id >= 96)
    {
        return;
    }
    uint16_t offset;
    ita_wait();
    // 1. Rule table, index id. Pack two 16-bit care fields per word
    // in A..D (even field low, odd field high), then stage metadata in E.
    for (offset = 0; offset < 5; offset++)
    {
        uint32_t data;
        if (offset < 4)
        {
            data = (uint32_t)rule.fields_care[offset * 2] | (uint32_t)rule.fields_care[offset * 2 + 1] << 16;
        }
        else
        {
            data = rule.meta_care;
        }
        write_asic(REG_ITA_WRITE_BASE + ITA_RW_STRIDE * offset, data);
    }

    write_asic(REG_ITA_CTRL,
               ((uint32_t)id << ITA_INDEX_SHIFT) |
                   ((uint32_t)ITA_SEL_ACL_RULE << ITA_SELECTOR_SHIFT) |
                   ITA_WRITE |
                   ITA_EXEC);
    ita_wait();
    // 2. Action table, same index. Stage the three action words A..C.
    for (offset = 0; offset < 3; offset++)
    {
        write_asic(
            REG_ITA_WRITE_BASE + ITA_RW_STRIDE * offset,
            rule.action[offset]);
    }

    write_asic(REG_ITA_CTRL,
               ((uint32_t)id << ITA_INDEX_SHIFT) |
                   ((uint32_t)ITA_SEL_ACL_ACTION << ITA_SELECTOR_SHIFT) |
                   ITA_WRITE |
                   ITA_EXEC);

    ita_wait();
    // 3. Direct register. 0x1FF replaces the nine action controls
    // and preserves [31:9]. Each bit here controls an action.
    uint16_t addr =
        ACL_ACTION_CTRL_BASE + ACL_ACTION_CTRL_STRIDE * id;

    write_asic(addr,
               (read_asic(addr) & ~0x1FFUL) |
                   (rule.action_ctrl & 0x1FFUL));
    // 4. Rule table, index id | 0x80. Repeat the five-word packing
    // for data, including VALID in E. Wait for this write as well.
    for (offset = 0; offset < 5; offset++)
    {
        uint32_t data;
        if (offset < 4)
        {
            data = (uint32_t)rule.fields_data[offset * 2] | (uint32_t)rule.fields_data[offset * 2 + 1] << 16;
        }
        else
        {
            data = rule.meta_data;
        }
        write_asic(REG_ITA_WRITE_BASE + ITA_RW_STRIDE * offset, data);
    }

    write_asic(REG_ITA_CTRL,
               ((uint32_t)(id | ACL_DATA_OR_FLAG) << ITA_INDEX_SHIFT) |
                   ((uint32_t)ITA_SEL_ACL_RULE << ITA_SELECTOR_SHIFT) |
                   ITA_WRITE |
                   ITA_EXEC);
    ita_wait();
}

// -1 in each initializer converts to all ones at the field's width
// (16 or 32 bits). This unused macro has the width of unsigned int.
#define WILDCARD (-1u)

// Template 0 writes 0x05020100 to 0x4820 and 0x33060708 to 0x4824.
// Extractor 0x00 selects the low destination MAC bits. Wildcards are
// encoded in both rule halves. Only F0 participates in value comparisons.
// All installed rules ignore the values from F1..F7.
static const __code acl_template manbo_template = {
    .fields = {
        0x08, // C-tag TCI
        0x07, // S-tag TCI
        0x06, // EtherType
        0x33, // Field validity
        0x00, // DMAC[15:0]
        0x01, // DMAC[31:16]
        0x02, // DMAC[47:32]
        0x05  // SMAC[47:32]
    }};

// Common to slots 0..3
//   0xFFE00000 sets reserved bits [31:22] and data VALID [21].
//   The port mask starts at bit 11. 0x1F << 6 wildcards both L4 and L3.
//   Bit 5 (0x20) wildcards PPPoE. Bit 4 stays 0 to require S-tag absence.
//   Template ID [2:0] is exactly 0. With only the FWD class enabled,
//   three zero action words request ordinary forwarding without redirect.
//
// Slot 0 accepts access traffic with neither tag present. It ignores all
// eight extractor values, including C-TCI. With a one-hot ingress key,
// wildcarding the access bits while requiring zeros elsewhere admits
// any of the access MACs. An all-ones care word makes the zero C-tag
// bit an exact match for absence.
static const __code acl_rule allow_untagged_acc = {
    .fields_care = {-1, -1, -1, -1, -1, -1, -1, -1},
    .fields_data = {-1, -1, -1, -1, -1, -1, -1, -1},
    .action = {0, 0, 0},
    .meta_data = (0xFFE00000UL | ((uint32_t)ACC_PORT_MASK << 11) | (0x1FUL << 6) | 0x20UL),
    .meta_care = -1,
    .action_ctrl = ACL_ACT_FORWARD,
};

// Slot 1 accepts a priority tag on access. F0 data 0xF000 and care
// 0xFFFF ignore PCP/DEI [15:12] and require VID [11:0] = 0.
// The metadata value 0x28 adds C-tag presence (bit 3) to 0x20.
// Slots 0 and 1 use the access port's PVID to choose LAN or WAN.
static const __code acl_rule allow_acc_vlan0 = {
    .fields_data = {0xF000, -1, -1, -1, -1, -1, -1, -1},
    .fields_care = {-1, -1, -1, -1, -1, -1, -1, -1},
    .action = {0, 0, 0},
    .meta_data = (0xFFE00000UL | ((uint32_t)ACC_PORT_MASK << 11) | (0x1FUL << 6) | 0x28UL),
    // Clear care bit 3 so the set C-tag data bit must match exactly.
    .meta_care = ~(1UL<<3),
    .action_ctrl = ACL_ACT_FORWARD,
};

// Slots 2 and 3 require the trunk bit and C-tag bit to be set by
// clearing those care bits. Every other ingress bit must be zero.
// Parsed C present and S absent alone cannot establish the depth of
// the original tag stack. Keep both VID literals in sync with vlan_policy.h.
//
// Slot 2, LAN. 114 = 0x072. F0 (data, care) = (0xF072, 0xFF8D).
// OR with 0xF000 and complement the VID to ignore PCP/DEI only.
static const __code acl_rule allow_114_trunk = {
    .meta_data = (0xFFE00000UL | ((uint32_t)TRUNK_MAC_MASK << 11) | (0x1FUL << 6) | 0x28UL),
    .meta_care = (~((uint32_t)TRUNK_MAC_MASK << 11)) & (~(1UL << 3)),
    .fields_data = {0xF000 | 114,-1,-1,-1,-1,-1,-1,-1},
    .fields_care = {~114,-1,-1,-1,-1,-1,-1,-1},
    .action = {0,0,0},
    .action_ctrl = ACL_ACT_FORWARD
};

// Slot 3, WAN. 514 = 0x202. F0 (data, care) = (0xF202, 0xFDFD).
// As in slot 2, the twelve VID bits must match exactly.
static const __code acl_rule allow_514_trunk = {
    .meta_data = (0xFFE00000UL | ((uint32_t)TRUNK_MAC_MASK << 11) | (0x1FUL << 6) | 0x28UL),
    .meta_care = (~((uint32_t)TRUNK_MAC_MASK << 11)) & (~(1UL << 3)),
    .fields_data = {0xF000 | 514,-1,-1,-1,-1,-1,-1,-1},
    .fields_care = {~514,-1,-1,-1,-1,-1,-1,-1},
    .action = {0,0,0},
    .action_ctrl = ACL_ACT_FORWARD
};

// Slot 4 is an explicit catch-all. All match pairs are wildcards.
// Word B bit 17 sets FWD_ACT[19:17] to 1 (redirect). The destination
// mask is empty, which requests a drop. This rule overlaps the permits.
// Preserve the tested order. Arbitration for other combinations remains
// unverified. The separate miss policy at 0x481C applies only on a miss.
static const __code acl_rule drop_all = {
    .meta_data = -1,
    .meta_care = -1,
    .fields_care = {-1,-1,-1,-1,-1,-1,-1,-1},
    .fields_data = {-1,-1,-1,-1,-1,-1,-1,-1},
    .action = {0, 1UL << 17, 0},
    .action_ctrl = ACL_ACT_FORWARD
};

// The template and rule constants live in HOME code space. Install
// template 0 and the four permits before the final drop in slot 4.
void install_acl_policy(void)
{
    template_write(0, manbo_template);
    write_acl(0,allow_untagged_acc);
    write_acl(1,allow_acc_vlan0);
    write_acl(2,allow_114_trunk);
    write_acl(3,allow_514_trunk);
    write_acl(4,drop_all);
}

void acl_enable(void)
{
    ita_wait();

    uint32_t data = read_asic(REG_ACL_ENABLE);
    // 0x3FF enables lookup on all ten MAC slots, including inactive
    // ports and CPU MAC9. The rules still determine admission.
    data |= 0x3FFUL;
    write_asic(REG_ACL_ENABLE, data);
}
