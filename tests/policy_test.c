/*
 * Host smoke test for the register writes requested by the policy code.
 * The stub completes every command immediately. It does not model frame
 * parsing, forwarding, timing, startup assembly or the SDCC memory model.
 */
#include <assert.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

#include "acl.h"
#include "asic.h"
#include "early_lockdown.h"
#include "l2.h"
#include "misc.h"
#include "stp.h"
#include "vlan.h"

#ifdef NDEBUG
#error "This test needs assertions."
#endif

/* Independent expectations in MAC order. VLAN words include IVL, untag
 * bits for all external slots except the trunk, and the member bitmap.
 * ACL metadata follows slots 0..3, then the shared trunk care word.
 */
#if defined(XIAOMIMUX) && !defined(SIRIVISIONMUX)
static const char board[] = "Xiaomi";
static const uint16_t pvid[] = {1919, 1919, 1919, 1919, 114, 114, 514, 514, 1919, 1919};
static const uint16_t isolation[] = {0, 0, 0, 0xF0, 0x28, 0x18, 0x88, 0x48, 0};
static const uint32_t lan = 0x0207DC38, wan = 0x0207DCC8;
static const uint32_t active = 0x0F8, admission = 0xAAA6A, mst0 = 0x0FFC0;
static const uint32_t meta[] = {0xFFE787E0, 0xFFE787E8, 0xFFE047E8, 0xFFE047E8};
static const uint32_t trunk_care = 0xFFFFBFF7;
#elif defined(SIRIVISIONMUX) && !defined(XIAOMIMUX)
static const char board[] = "Sirivision";
static const uint16_t pvid[] = {514, 114, 114, 114, 114, 114, 114, 114, 1919, 1919};
static const uint16_t isolation[] = {0x100, 0x1FC, 0x1FA, 0x1F6, 0x1EE, 0x1DE, 0x1BE, 0x17E, 0xFF};
static const uint32_t lan = 0x0203FDFE, wan = 0x0203FD01;
static const uint32_t active = 0x1FF, admission = 0x9AAAA, mst0 = 0x3FFFF;
static const uint32_t meta[] = {0xFFE7FFE0, 0xFFE7FFE8, 0xFFE807E8, 0xFFE807E8};
static const uint32_t trunk_care = 0xFFF7FFF7;
#else
#error "Select exactly one board."
#endif

/* One word per aligned offset in the 16-bit ASIC address space.
 * A 12-bit VID indexes the VLAN table. Each of the five installed
 * rules has five care words, five data words and three action words.
 * ASIC register names and field layouts are indexed in docs/registers.md.
 */
static uint32_t regs[0x10000 / 4], vlans[4096];
static uint32_t care[5][5], data[5][5], action[5][3];
static unsigned rule_writes, action_writes, vlan_writes;

uint32_t read_asic(uint16_t addr)
{
    assert(addr % 4 == 0);
    return regs[addr / 4];
}

void write_asic(uint16_t addr, uint32_t value)
{
    assert(addr % 4 == 0);
    regs[addr / 4] = value;
    if (addr == 0x53D4) {  /* L2 flush by external port */
        assert(value == 0x101FF);
        regs[addr / 4] &= ~0x10000u;
    }
    if (addr != 0x5CAC) return;

    const uint32_t *staged = &regs[0x5CB8 / 4];
    unsigned index = (value >> 16) & 0x1FFF;
    assert((value & 3) == 3);  /* write + execute */
    switch ((value >> 8) & 7) {
    case 1: {  /* ACL rule, bit 7 distinguishes data and care */
        unsigned slot = index & 0x7F;
        assert(index < 256 && slot < 5);
        memcpy((index & 0x80) ? data[slot] : care[slot], staged, sizeof data[0]);
        rule_writes++;
        break;
    }
    case 2:  /* ACL action */
        assert(index < 5);
        memcpy(action[index], staged, sizeof action[0]);
        action_writes++;
        break;
    case 3:  /* C-VLAN */
        assert(index > 0 && index < 4095);
        vlans[index] = staged[0];
        vlan_writes++;
        break;
    default:
        assert(0 && "Unexpected table selector");
    }
    regs[addr / 4] &= ~1u;  /* clear EXECUTE/BUSY */
}

static void check_vlans(void)
{
    assert(vlan_writes == 4094 + 2);
    for (unsigned vid = 1; vid < 4095; vid++) {
        assert(vlans[vid] == (vid == 114 ? lan : vid == 514 ? wan : 0));
    }
    for (unsigned m = 0; m < 10; m++) {
        uint32_t pair = read_asic(0x4E1C + 4 * (m / 2));
        assert(((pair >> (12 * (m % 2))) & 0xFFF) == pvid[m]);
    }
    assert((read_asic(0x4E10) & 0xFFFFF) == admission);
    assert(read_asic(0x4E14) == 4);
    assert((read_asic(0x4E18) & 0x3FF) == 0x3FF);
    assert((read_asic(0x6738) & 0xFFFFF) == 0);
}

static void check_acl(void)
{
    /* Field 0 packs priority VID 0, LAN 114 and WAN 514 in slots 1..3. */
    static const uint16_t tci[] = {0xFFFF, 0xF000, 0xF072, 0xF202, 0xFFFF};
    static const uint16_t tci_care[] = {0xFFFF, 0xFFFF, 0xFF8D, 0xFDFD, 0xFFFF};
    const uint32_t meta_care[] = {UINT32_MAX, 0xFFFFFFF7, trunk_care, trunk_care, UINT32_MAX};

    assert(rule_writes == 10 && action_writes == 5);
    assert(read_asic(0x4820) == 0x05020100 && read_asic(0x4824) == 0x33060708);
    assert((read_asic(0x4818) & 0x3FF) == 0x3FF);
    assert((read_asic(0x481C) & 0x3FF) == 0);
    for (unsigned i = 0; i < 5; i++) {
        assert(data[i][0] == (0xFFFF0000u | tci[i]));
        assert(care[i][0] == (0xFFFF0000u | tci_care[i]));
        for (unsigned word = 1; word < 4; word++) {
            assert(data[i][word] == UINT32_MAX && care[i][word] == UINT32_MAX);
        }
        assert(data[i][4] == (i < 4 ? meta[i] : UINT32_MAX));
        assert(care[i][4] == meta_care[i]);
        assert((read_asic(0x4848 + 4 * i) & 0x1FF) == 0x20);
        assert(action[i][0] == 0 && action[i][2] == 0);
        assert(action[i][1] == (i == 4 ? 0x20000u : 0));  /* empty redirect */
    }
}

static void check_l2(void)
{
    assert(read_asic(0x5310) == mst0);
    assert((read_asic(0x4F1C) & 8) == 0);
    for (unsigned i = 0; i < 20; i++) {
        unsigned op = (i < 8 || i == 19) ? 0x20 : 0x30;
        assert((read_asic(0x4ECC + 4 * i) & 0x3F) == op);
    }
    for (unsigned i = 0; i < 4; i++) assert(read_asic(0x4F38 + 4 * i) == 0);
    assert(read_asic(0x5290) == (UINT32_MAX ^ 0x00060001u));
    assert((read_asic(0x5350) & 8) == 0);
    assert(read_asic(0x529C) == 0xFFFF0000);
    assert(read_asic(0x4F78) == 0 && read_asic(0x4F7C) == 0);
    assert(read_asic(0x5368) == active && read_asic(0x536C) == active);
    for (unsigned m = 0; m < 9; m++) {
        assert((read_asic(0x52A0 + 4 * m) & 0x7FFF) == 0x6155);
        assert(read_asic(0x5384 + 4 * m) == 0x1040);
        assert(read_asic(0x50C0 + 4 * m) == isolation[m]);
    }
    assert(read_asic(0x50C0 + 4 * 9) == UINT32_MAX);  /* CPU row untouched */
}

int main(void)
{
    /* Seed stale entries, except for idle command registers and controls
     * that the test expects the firmware to set from zero.
     */
    memset(regs, 0xFF, sizeof regs);
    memset(vlans, 0xFF, sizeof vlans);
    memset(action, 0xFF, sizeof action);
    regs[0x5CAC / 4] = regs[0x53D4 / 4] = regs[0x4E18 / 4] = 0;
    early_lockdown();
    /* Seeded ones ensure that all isolation, mirror and NIC writes matter. */
    for (unsigned m = 0; m < 9; m++) assert(read_asic(0x50C0 + 4 * m) == 0);
    assert(read_asic(0x6048) == 0);                       /* Mirror control */
    assert(read_asic(0x785C) == (UINT32_MAX ^ 1u));      /* NIC RX */
    assert(read_asic(0x7860) == (UINT32_MAX ^ 1u));      /* NIC TX */
    assert(read_asic(0x603C) == (UINT32_MAX ^ 0x1FFu));  /* External CPU tags */
    assert(read_asic(0x6040) == (UINT32_MAX ^ 0x1000u)); /* Global NIC enable */
    acl_early_reset();
    assert(read_asic(0x4810) == 1 && (read_asic(0x4818) & 0x3FF) == 0);
    vlan_clear_all();
    for (unsigned vid = 1; vid < 4095; vid++) assert(vlans[vid] == 0);

    vlan_install_policy();
    vlan_enable();
    l2_init();
    stp_setup();
    disable_lag();
    multicast_flood_config();
    igmp_setup();
    install_acl_policy();
    acl_enable();
    for (unsigned m = 0; m < 9; m++) assert(read_asic(0x50C0 + 4 * m) == 0);
    unlock_forwarding();

    check_vlans();
    check_acl();
    check_l2();
    printf("%s policy register writes passed.\n", board);
    return 0;
}
