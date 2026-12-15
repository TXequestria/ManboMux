# Reading the register annotations

A number in a comment can describe four different things. A field location comes from the shared RTL8373 descriptors. An encoded action may require the setter or getter in the driver. A preset records what the firmware writes. A hardware result needs a measurement on the relevant board. Similar register names across variants do not establish that all four agree.

## Start with the address space

| Example | Access path | Interpretation |
| --- | --- | --- |
| `0xA0` | 8051 SFR | Command latch. The startup file moves the paged XDATA register to `0x92`. |
| `0x7B20` | `read_asic` | A 32-bit ASIC word holding both SerDes modes and USX submodes. |
| `PHY0 / MMD30 / 0x7B20` | `read_phy` | A 16-bit external RTL8224 mode word on Sirivision. The similar address does not select the ASIC. |
| `page 0x21 / reg 0x10` | `write_serdes` | A 16-bit write to one ASIC lane. The HAL takes register before page, opposite the table order. |
| `0xC842` | RTL8224 MMD30 indirect command | The external patch uses `0xC000 OR (0x10 << 7) OR (0x21 << 1)` for this pair. The data word is separate. |
| `0x03` | Selector in ASIC `0x5CAC` | C-VLAN table. Other selectors here are `1` for ACL rule halves and `2` for actions. |
| `0x50 / 0x0C` | SFP I²C | Seven-bit device address and EEPROM byte offset for the nominal signaling rate. |

## Reconstructing the policy

Bit `m` names ASIC MAC `m`. Both boards clear all nine external slots (`0x1FF`). Masks that also cover the CPU have ten bits (`0x3FF`). The nine-bit `0x1FF` in ACL action control is unrelated to ports.

| Quantity | Xiaomi | Sirivision |
| --- | --- | --- |
| LAN access only | `0x030` | `0x0FE` |
| WAN access only | `0x0C0` | `0x001` |
| Trunk | `0x008` | `0x100` |
| LAN members | `0x038` | `0x1FE` |
| WAN members | `0x0C8` | `0x101` |
| Active MACs | `0x0F8` | `0x1FF` |
| Hardware UNTAG bitmap for either VID | `0x1F7` | `0x0FF` |
| VLAN 114 data word | `0x0207DC38` | `0x0203FDFE` |
| VLAN 514 data word | `0x0207DCC8` | `0x0203FD01` |

[The VLAN encoder](../init/vlan.c) places the members in bits 9–0, UNTAG in 19–10 and independent VLAN learning in bit 25. UNTAG includes nonmembers because the encoder subtracts tagged members from the full external mask. Only members can gain an egress path.

On **Xiaomi port 6**, the trunk is MAC3. Its [isolation row](../init/l2.c) allows `0x0F0`. Intersecting that row with `0x038` leaves `0x030` for LAN. With `0x0C8` it leaves `0x0C0` for WAN. On **Sirivision port 9**, MAC8 has a row of `0x0FF`. The corresponding intersections are `0x0FE` and `0x001`. Normal learning and link state can still reduce the actual destinations.

### ACL words to check when changing a VID

The [ingress ACL](../hal/acl.c) matches the C-tag control information in field F0. At each bit, the pair (data, care) encodes exact zero as (0,1), exact one as (1,0) and a wildcard as (1,1). PCP and DEI occupy the top nibble. The low twelve bits contain the VID. The rule metadata also specifies the ingress group and parsed tag presence.

| Slot | Intended match | F0 data | F0 care |
| --- | --- | --- | --- |
| 0 | Access, untagged | `0xFFFF` | `0xFFFF` |
| 1 | Access, C-tag VID 0 | `0xF000` | `0xFFFF` |
| 2 | Trunk, C-tag VID 114 | `0xF072` | `0xFF8D` |
| 3 | Trunk, C-tag VID 514 | `0xF202` | `0xFDFD` |
| 4 | Catch-all drop by empty redirect | `0xFFFF` | `0xFFFF` |

The service VIDs also appear as literals in slots 2 and 3. Keep them in sync with [vlan_policy.h](../include/vlan_policy.h) and the [expected test words](../tests/policy_test.c). The register stub can detect changes to these encodings. Wire tests still have to establish parser behavior and rule priority.

## What remains unknown

- The [SerDes tables](../init/serdes.c) specify ordered writes. The individual analog fields and tuning rationale remain unknown. An omitted register does not imply a zero write.
- [PHY setup](../init/phy.c) changes bit 11 between `0x2858` and `0x2058`. The remaining MMD31 preset bits and the physical effects of the ASIC `0x02F4` / `0x02F8` writes remain unclear.
- The minimum reliable delays for PHY startup, PCS resets and module power-up are unknown. Fifty calls to `cpu_idle()` count wakeups, with no guaranteed elapsed interval.
- The [flash controller](../hal/flash.c) uses configuration bytes `0x09` and `0x19`. The SFR bit functions and timing margins have not been established.
- The shared descriptor map establishes field positions. It does not settle reset values, access side effects, per-revision behavior or the priority of special packet paths.

## Where the definitions came from

The research scripts extracted the field catalog from the Realtek RTL8373 DAL distributed by RuijieNetworksCommunity. The acknowledgements cover the [register sources](../ACKNOWLEDGEMENTS.md#register-sources), [SerDes patch tables](../ACKNOWLEDGEMENTS.md#serdes-patch-tables) and [RTL8224 comparison](../ACKNOWLEDGEMENTS.md#realtek-linux-and-openwrt).

## ASIC address index

The table below links local constants to the RTL8373 register descriptors in the [RuijieNetworksCommunity snapshot](https://github.com/RuijieNetworksCommunity/rtl837x-gsw-driver/tree/a1650c6ac6e658b7ee7594ec8283d94205a001fe/src/rtk-api/dal/rtl8373). Links use the research CSV's recorded revision. The second learning-exception slot uses the descriptor at `0x4E30` with index 1. This index includes definitions kept for reference even when the firmware never writes them.

| ASIC byte offset | ManboMux symbol or use | SDK register descriptor |
| --- | --- | --- |
| `0x0004` | [`REG_CHIP_ID`](../include/rtl837x_regs.h) | [`MODEL_NAME_INFO`](https://github.com/RuijieNetworksCommunity/rtl837x-gsw-driver/blob/a1650c6ac6e658b7ee7594ec8283d94205a001fe/src/rtk-api/dal/rtl8373/rtl8373_reg_list.c#L28) |
| `0x000C` | [`REG_CHIP_INFO`](../include/rtl837x_regs.h) | [`CHIP_INFO`](https://github.com/RuijieNetworksCommunity/rtl837x-gsw-driver/blob/a1650c6ac6e658b7ee7594ec8283d94205a001fe/src/rtk-api/dal/rtl8373/rtl8373_reg_list.c#L44) |
| `0x0010` | [`REG_CHIP_UUID`](../include/rtl837x_regs.h) | [`CHIP_UUID_REG`](https://github.com/RuijieNetworksCommunity/rtl837x-gsw-driver/blob/a1650c6ac6e658b7ee7594ec8283d94205a001fe/src/rtk-api/dal/rtl8373/rtl8373_reg_list.c#L52) |
| `0x0014` | [`REG_CHIP_LOT_NO`](../include/rtl837x_regs.h) | [`CHIP_LOT_NO_REG0`](https://github.com/RuijieNetworksCommunity/rtl837x-gsw-driver/blob/a1650c6ac6e658b7ee7594ec8283d94205a001fe/src/rtk-api/dal/rtl8373/rtl8373_reg_list.c#L60) |
| `0x0024` | [`REG_RESET`](../include/rtl837x_regs.h) | [`RST_GLB_CTRL_0`](https://github.com/RuijieNetworksCommunity/rtl837x-gsw-driver/blob/a1650c6ac6e658b7ee7594ec8283d94205a001fe/src/rtk-api/dal/rtl8373/rtl8373_reg_list.c#L92) |
| `0x003C` | [`REG_OUTPUT_L`](../hal/gpio.c) | [`GPIO_OUT0`](https://github.com/RuijieNetworksCommunity/rtl837x-gsw-driver/blob/a1650c6ac6e658b7ee7594ec8283d94205a001fe/src/rtk-api/dal/rtl8373/rtl8373_reg_list.c#L3324) |
| `0x0040` | [`REG_OUTPUT_H`](../hal/gpio.c) | [`GPIO_OUT1`](https://github.com/RuijieNetworksCommunity/rtl837x-gsw-driver/blob/a1650c6ac6e658b7ee7594ec8283d94205a001fe/src/rtk-api/dal/rtl8373/rtl8373_reg_list.c#L3332) |
| `0x0044` | [`REG_INPUT_L`](../hal/gpio.c) | [`GPIO_IN0`](https://github.com/RuijieNetworksCommunity/rtl837x-gsw-driver/blob/a1650c6ac6e658b7ee7594ec8283d94205a001fe/src/rtk-api/dal/rtl8373/rtl8373_reg_list.c#L3340) |
| `0x0048` | [`REG_INPUT_H`](../hal/gpio.c) | [`GPIO_IN1`](https://github.com/RuijieNetworksCommunity/rtl837x-gsw-driver/blob/a1650c6ac6e658b7ee7594ec8283d94205a001fe/src/rtk-api/dal/rtl8373/rtl8373_reg_list.c#L3348) |
| `0x004C` | [`REG_DIRECTION_L`](../hal/gpio.c) | [`GPIO_OE0`](https://github.com/RuijieNetworksCommunity/rtl837x-gsw-driver/blob/a1650c6ac6e658b7ee7594ec8283d94205a001fe/src/rtk-api/dal/rtl8373/rtl8373_reg_list.c#L3356) |
| `0x0050` | [`REG_DIRECTION_H`](../hal/gpio.c) | [`GPIO_OE1`](https://github.com/RuijieNetworksCommunity/rtl837x-gsw-driver/blob/a1650c6ac6e658b7ee7594ec8283d94205a001fe/src/rtk-api/dal/rtl8373/rtl8373_reg_list.c#L3364) |
| `0x02F4` | [`REG_SDS_PHY_INIT_02F4`](../init/serdes.c) | [`TM0_CTRL_DUMY_0`](https://github.com/RuijieNetworksCommunity/rtl837x-gsw-driver/blob/a1650c6ac6e658b7ee7594ec8283d94205a001fe/src/rtk-api/dal/rtl8373/rtl8373_reg_list.c#L13372) |
| `0x02F8` | [`REG_SDS_PHY_INIT_02F8`](../init/serdes.c) | [`TM0_CTRL_DUMY_1`](https://github.com/RuijieNetworksCommunity/rtl837x-gsw-driver/blob/a1650c6ac6e658b7ee7594ec8283d94205a001fe/src/rtk-api/dal/rtl8373/rtl8373_reg_list.c#L13380) |
| `0x0338` | [`REG_TM_CTRL2`](../include/rtl837x_regs.h) | [`TM1_CTRL2`](https://github.com/RuijieNetworksCommunity/rtl837x-gsw-driver/blob/a1650c6ac6e658b7ee7594ec8283d94205a001fe/src/rtk-api/dal/rtl8373/rtl8373_reg_list.c#L3492) |
| `0x0340` | [`REG_TM_RESULT`](../include/rtl837x_regs.h) | [`TM1_RESULT0`](https://github.com/RuijieNetworksCommunity/rtl837x-gsw-driver/blob/a1650c6ac6e658b7ee7594ec8283d94205a001fe/src/rtk-api/dal/rtl8373/rtl8373_reg_list.c#L3508) |
| `0x0350` | [`REG_TM_RESULT_POWERON`](../include/rtl837x_regs.h) | [`TM1_RESULT4`](https://github.com/RuijieNetworksCommunity/rtl837x-gsw-driver/blob/a1650c6ac6e658b7ee7594ec8283d94205a001fe/src/rtk-api/dal/rtl8373/rtl8373_reg_list.c#L3540) |
| `0x0414` | [`REG_I2C_MST_IF_CTRL`](../hal/i2c.c) | [`I2C_MST_IF_CTRL`](https://github.com/RuijieNetworksCommunity/rtl837x-gsw-driver/blob/a1650c6ac6e658b7ee7594ec8283d94205a001fe/src/rtk-api/dal/rtl8373/rtl8373_reg_list.c#L3252) |
| `0x0418` | [`REG_I2C_CTRL`](../hal/i2c.c) | [`I2C_MST1_CTRL1`](https://github.com/RuijieNetworksCommunity/rtl837x-gsw-driver/blob/a1650c6ac6e658b7ee7594ec8283d94205a001fe/src/rtk-api/dal/rtl8373/rtl8373_reg_list.c#L3260) |
| `0x041C` | [`REG_I2C_CTRL2`](../hal/i2c.c) | [`I2C_MST1_CTRL2`](https://github.com/RuijieNetworksCommunity/rtl837x-gsw-driver/blob/a1650c6ac6e658b7ee7594ec8283d94205a001fe/src/rtk-api/dal/rtl8373/rtl8373_reg_list.c#L3268) |
| `0x0420` | [`REG_I2C_IN`](../hal/i2c.c) | [`I2C_MST1_MEMADDR_CTRL`](https://github.com/RuijieNetworksCommunity/rtl837x-gsw-driver/blob/a1650c6ac6e658b7ee7594ec8283d94205a001fe/src/rtk-api/dal/rtl8373/rtl8373_reg_list.c#L3276) |
| `0x0424` | [`REG_I2C_OUT`](../hal/i2c.c) | [`I2C_MST1_DATA_CTRL`](https://github.com/RuijieNetworksCommunity/rtl837x-gsw-driver/blob/a1650c6ac6e658b7ee7594ec8283d94205a001fe/src/rtk-api/dal/rtl8373/rtl8373_reg_list.c#L3284) |
| `0x0A90` | [`REG_PHY_MDI_REVERSE`](../include/rtl837x_regs.h) | [`CFG_PHY_MDI_REVERSE`](https://github.com/RuijieNetworksCommunity/rtl837x-gsw-driver/blob/a1650c6ac6e658b7ee7594ec8283d94205a001fe/src/rtk-api/dal/rtl8373/rtl8373_reg_list.c#L1268) |
| `0x0A94` | [`REG_PHY_TX_POLARITY_SWAP`](../include/rtl837x_regs.h) | [`CFG_PHY_TX_POLARITY_SWAP`](https://github.com/RuijieNetworksCommunity/rtl837x-gsw-driver/blob/a1650c6ac6e658b7ee7594ec8283d94205a001fe/src/rtk-api/dal/rtl8373/rtl8373_reg_list.c#L1276) |
| `0x0B7C` | [`REG_MAC_AUX_INIT`](../init/mac.c) | [`RS_LAYER_CONFIG`](https://github.com/RuijieNetworksCommunity/rtl837x-gsw-driver/blob/a1650c6ac6e658b7ee7594ec8283d94205a001fe/src/rtk-api/dal/rtl8373/rtl8373_reg_list.c#L1764) |
| `0x1238` | [`REG_MAC_PORT_CTRL_BASE`](../init/mac.c) | [`MAC_L2_PORT_CTRL`](https://github.com/RuijieNetworksCommunity/rtl837x-gsw-driver/blob/a1650c6ac6e658b7ee7594ec8283d94205a001fe/src/rtk-api/dal/rtl8373/rtl8373_reg_list.c#L5252) |
| `0x125C` | [`REG_MAC_EEE_BASE`](../init/mac.c) | [`EEE_CTRL`](https://github.com/RuijieNetworksCommunity/rtl837x-gsw-driver/blob/a1650c6ac6e658b7ee7594ec8283d94205a001fe/src/rtk-api/dal/rtl8373/rtl8373_reg_list.c#L9452) |
| `0x4810` | [`REG_ACL_RESET`](../hal/acl.c) | [`ACL_CTRL`](https://github.com/RuijieNetworksCommunity/rtl837x-gsw-driver/blob/a1650c6ac6e658b7ee7594ec8283d94205a001fe/src/rtk-api/dal/rtl8373/rtl8373_reg_list.c#L10988) |
| `0x4818` | [`REG_ACL_ENABLE`](../hal/acl.c) | [`ACL_PORT_EN`](https://github.com/RuijieNetworksCommunity/rtl837x-gsw-driver/blob/a1650c6ac6e658b7ee7594ec8283d94205a001fe/src/rtk-api/dal/rtl8373/rtl8373_reg_list.c#L11004) |
| `0x481C` | [`REG_ACL_MISSDROP`](../hal/acl.c) | [`ACL_PORT_UNMATCH_PERMIT`](https://github.com/RuijieNetworksCommunity/rtl837x-gsw-driver/blob/a1650c6ac6e658b7ee7594ec8283d94205a001fe/src/rtk-api/dal/rtl8373/rtl8373_reg_list.c#L11012) |
| `0x4820` | [`ACL_TEMPLATE_BASE`](../hal/acl.c) | [`ACL_TEMPLATE_CTRL`](https://github.com/RuijieNetworksCommunity/rtl837x-gsw-driver/blob/a1650c6ac6e658b7ee7594ec8283d94205a001fe/src/rtk-api/dal/rtl8373/rtl8373_reg_list.c#L11020) |
| `0x4848` | [`ACL_ACTION_CTRL_BASE`](../hal/acl.c) | [`ACL_ACT_CTRL`](https://github.com/RuijieNetworksCommunity/rtl837x-gsw-driver/blob/a1650c6ac6e658b7ee7594ec8283d94205a001fe/src/rtk-api/dal/rtl8373/rtl8373_reg_list.c#L11028) |
| `0x4E10` | [`INGRESS_ACCEPT_MODE`](../init/vlan.c) | [`VLAN_PORT_AFT`](https://github.com/RuijieNetworksCommunity/rtl837x-gsw-driver/blob/a1650c6ac6e658b7ee7594ec8283d94205a001fe/src/rtk-api/dal/rtl8373/rtl8373_reg_list.c#L10172) |
| `0x4E14` | [`VLAN_CONTROL`](../init/vlan.c) | [`VLAN_CTRL`](https://github.com/RuijieNetworksCommunity/rtl837x-gsw-driver/blob/a1650c6ac6e658b7ee7594ec8283d94205a001fe/src/rtk-api/dal/rtl8373/rtl8373_reg_list.c#L10180) |
| `0x4E18` | [`INGRES_MEMBERSHIP_FILTER`](../init/vlan.c) | [`VLAN_PORT_IGR_FLTR`](https://github.com/RuijieNetworksCommunity/rtl837x-gsw-driver/blob/a1650c6ac6e658b7ee7594ec8283d94205a001fe/src/rtk-api/dal/rtl8373/rtl8373_reg_list.c#L10188) |
| `0x4E1C` | [`vlan_set_pvid()`](../init/vlan.c) | [`VLAN_PORT_PB_VLAN`](https://github.com/RuijieNetworksCommunity/rtl837x-gsw-driver/blob/a1650c6ac6e658b7ee7594ec8283d94205a001fe/src/rtk-api/dal/rtl8373/rtl8373_reg_list.c#L10196) |
| `0x4E30` | [`L2_VLAN_LEARN_DIS_0`](../init/l2.c) | [`VLAN_L2_LRN_DIS`](https://github.com/RuijieNetworksCommunity/rtl837x-gsw-driver/blob/a1650c6ac6e658b7ee7594ec8283d94205a001fe/src/rtk-api/dal/rtl8373/rtl8373_reg_list.c#L10228) |
| `0x4E34` | [`L2_VLAN_LEARN_DIS_1`](../init/l2.c) | [`VLAN_L2_LRN_DIS[1]`](https://github.com/RuijieNetworksCommunity/rtl837x-gsw-driver/blob/a1650c6ac6e658b7ee7594ec8283d94205a001fe/src/rtk-api/dal/rtl8373/rtl8373_reg_list.c#L10228) |
| `0x4ECC` | [`RMA_CTRL_BASE`](../init/l2.c) | [`RMA_OP_CTRL_00`](https://github.com/RuijieNetworksCommunity/rtl837x-gsw-driver/blob/a1650c6ac6e658b7ee7594ec8283d94205a001fe/src/rtk-api/dal/rtl8373/rtl8373_reg_list.c#L10316) |
| `0x4F18` | [`RMA_LLDP_CTRL`](../init/l2.c) | [`RMA_OP_CTRL_LLDP`](https://github.com/RuijieNetworksCommunity/rtl837x-gsw-driver/blob/a1650c6ac6e658b7ee7594ec8283d94205a001fe/src/rtk-api/dal/rtl8373/rtl8373_reg_list.c#L10468) |
| `0x4F1C` | [`RMA_GLOBAL_CFG`](../init/l2.c) | [`RMA_CFG`](https://github.com/RuijieNetworksCommunity/rtl837x-gsw-driver/blob/a1650c6ac6e658b7ee7594ec8283d94205a001fe/src/rtk-api/dal/rtl8373/rtl8373_reg_list.c#L10476) |
| `0x4F38` | [`LAG_MEMBER_CTRL_BASE`](../init/misc.c) | [`TRK_MBR_CTRL`](https://github.com/RuijieNetworksCommunity/rtl837x-gsw-driver/blob/a1650c6ac6e658b7ee7594ec8283d94205a001fe/src/rtk-api/dal/rtl8373/rtl8373_reg_list.c#L10532) |
| `0x4F78` | [`RTL837X_IPV4_PORT_MC_LM_ACT`](../init/misc.c) | [`IPV4_PORT_MC_LM_ACT`](https://github.com/RuijieNetworksCommunity/rtl837x-gsw-driver/blob/a1650c6ac6e658b7ee7594ec8283d94205a001fe/src/rtk-api/dal/rtl8373/rtl8373_reg_list.c#L10684) |
| `0x4F7C` | [`RTL837X_IPV6_PORT_MC_LM_ACT`](../init/misc.c) | [`IPV6_PORT_MC_LM_ACT`](https://github.com/RuijieNetworksCommunity/rtl837x-gsw-driver/blob/a1650c6ac6e658b7ee7594ec8283d94205a001fe/src/rtk-api/dal/rtl8373/rtl8373_reg_list.c#L10692) |
| `0x4F80` | [`L2_LEARN_LIMIT_ACTION`](../init/l2.c) | [`L2_LRN_PORT_CONSTRT_ACT`](https://github.com/RuijieNetworksCommunity/rtl837x-gsw-driver/blob/a1650c6ac6e658b7ee7594ec8283d94205a001fe/src/rtk-api/dal/rtl8373/rtl8373_reg_list.c#L10740) |
| `0x50C0` | [`REG_PORT_ISOLATION_BASE`](../include/rtl837x_regs.h) | [`PORT_ISO_PORT_PMSK`](https://github.com/RuijieNetworksCommunity/rtl837x-gsw-driver/blob/a1650c6ac6e658b7ee7594ec8283d94205a001fe/src/rtk-api/dal/rtl8373/rtl8373_reg_list.c#L10908) |
| `0x5290` | [`REG_IGMP_CTRL`](../init/misc.c) | [`IGMP_CTRL`](https://github.com/RuijieNetworksCommunity/rtl837x-gsw-driver/blob/a1650c6ac6e658b7ee7594ec8283d94205a001fe/src/rtk-api/dal/rtl8373/rtl8373_reg_list.c#L10844) |
| `0x529C` | [`RTL837X_IGMP_ROUTER_PORT`](../init/misc.c) | [`IGMP_ROUTER_PORT_CRTL`](https://github.com/RuijieNetworksCommunity/rtl837x-gsw-driver/blob/a1650c6ac6e658b7ee7594ec8283d94205a001fe/src/rtk-api/dal/rtl8373/rtl8373_reg_list.c#L10868) |
| `0x52A0` | [`RTL837X_IGMP_PORT_CFG`](../init/misc.c) | [`IGMP_PORT_CTRL`](https://github.com/RuijieNetworksCommunity/rtl837x-gsw-driver/blob/a1650c6ac6e658b7ee7594ec8283d94205a001fe/src/rtk-api/dal/rtl8373/rtl8373_reg_list.c#L10876) |
| `0x5310` | [`MSTP_STATES`](../init/stp.c) | [`MSPT_STATE`](https://github.com/RuijieNetworksCommunity/rtl837x-gsw-driver/blob/a1650c6ac6e658b7ee7594ec8283d94205a001fe/src/rtk-api/dal/rtl8373/rtl8373_reg_list.c#L10572) |
| `0x5350` | [`RTL837X_L2_CTRL`](../init/misc.c) | [`L2_CTRL`](https://github.com/RuijieNetworksCommunity/rtl837x-gsw-driver/blob/a1650c6ac6e658b7ee7594ec8283d94205a001fe/src/rtk-api/dal/rtl8373/rtl8373_reg_list.c#L10580) |
| `0x5368` | [`IPV4_UNKN_MC_FLD_PMSK`](../init/misc.c) | [`IPV4_UNKN_MC_FLD_PMSK`](https://github.com/RuijieNetworksCommunity/rtl837x-gsw-driver/blob/a1650c6ac6e658b7ee7594ec8283d94205a001fe/src/rtk-api/dal/rtl8373/rtl8373_reg_list.c#L10644) |
| `0x536C` | [`IPV6_UNKN_MC_FLD_PMSK`](../init/misc.c) | [`IPV6_UNKN_MC_FLD_PMSK`](https://github.com/RuijieNetworksCommunity/rtl837x-gsw-driver/blob/a1650c6ac6e658b7ee7594ec8283d94205a001fe/src/rtk-api/dal/rtl8373/rtl8373_reg_list.c#L10652) |
| `0x5384` | [`L2_LEARN_LIMIT_BASE`](../init/l2.c) | [`L2_LRN_PORT_CONSTRT_CTRL`](https://github.com/RuijieNetworksCommunity/rtl837x-gsw-driver/blob/a1650c6ac6e658b7ee7594ec8283d94205a001fe/src/rtk-api/dal/rtl8373/rtl8373_reg_list.c#L10724) |
| `0x53D4` | [`L2_FLUSH_CONTROL`](../init/l2.c) | [`L2_TBL_FLUSH_CMD`](https://github.com/RuijieNetworksCommunity/rtl837x-gsw-driver/blob/a1650c6ac6e658b7ee7594ec8283d94205a001fe/src/rtk-api/dal/rtl8373/rtl8373_reg_list.c#L10748) |
| `0x53DC` | [`L2_FLUSH_CONFIG`](../init/l2.c) | [`L2_TBL_FLUSH_MODE`](https://github.com/RuijieNetworksCommunity/rtl837x-gsw-driver/blob/a1650c6ac6e658b7ee7594ec8283d94205a001fe/src/rtk-api/dal/rtl8373/rtl8373_reg_list.c#L10764) |
| `0x5CAC` | [`REG_ITA_CTRL`](../hal/acl.c), [`TABLE_CONTROL`](../init/vlan.c) | [`ITA_CTRL0`](https://github.com/RuijieNetworksCommunity/rtl837x-gsw-driver/blob/a1650c6ac6e658b7ee7594ec8283d94205a001fe/src/rtk-api/dal/rtl8373/rtl8373_reg_list.c#L10092) |
| `0x5CB8` | [`REG_ITA_WRITE_BASE`](../hal/acl.c), [`TABLE_DATA_INPUT_A`](../init/vlan.c) | [`ITA_WRITE_DATA0`](https://github.com/RuijieNetworksCommunity/rtl837x-gsw-driver/blob/a1650c6ac6e658b7ee7594ec8283d94205a001fe/src/rtk-api/dal/rtl8373/rtl8373_reg_list.c#L10116) |
| `0x5CCC` | [`REG_ITA_READ_BASE`](../hal/acl.c) | [`ITA_READ_DATA0`](https://github.com/RuijieNetworksCommunity/rtl837x-gsw-driver/blob/a1650c6ac6e658b7ee7594ec8283d94205a001fe/src/rtk-api/dal/rtl8373/rtl8373_reg_list.c#L10124) |
| `0x5FD4` | [`REG_MAC_GLOBAL_INIT`](../init/mac.c) | [`MAC_L2_GLOBAL_CTRL0`](https://github.com/RuijieNetworksCommunity/rtl837x-gsw-driver/blob/a1650c6ac6e658b7ee7594ec8283d94205a001fe/src/rtk-api/dal/rtl8373/rtl8373_reg_list.c#L5236) |
| `0x603C` | [`REG_CPU_TAG_AWARE_PORT_MASK`](../include/rtl837x_regs.h) | [`CPU_TAG_AWARE_CTRL`](https://github.com/RuijieNetworksCommunity/rtl837x-gsw-driver/blob/a1650c6ac6e658b7ee7594ec8283d94205a001fe/src/rtk-api/dal/rtl8373/rtl8373_reg_list.c#L10084) |
| `0x6040` | [`REG_HW_CONF`](../include/rtl837x_regs.h) | [`DW8051_CFG`](https://github.com/RuijieNetworksCommunity/rtl837x-gsw-driver/blob/a1650c6ac6e658b7ee7594ec8283d94205a001fe/src/rtk-api/dal/rtl8373/rtl8373_reg_list.c#L10156) |
| `0x6048` | [`REG_MIRROR_CTRL`](../include/rtl837x_regs.h) | [`MIR_SET_CTRL`](https://github.com/RuijieNetworksCommunity/rtl837x-gsw-driver/blob/a1650c6ac6e658b7ee7594ec8283d94205a001fe/src/rtk-api/dal/rtl8373/rtl8373_reg_list.c#L10924) |
| `0x604C` | [`REG_MIRROR_CONF`](../include/rtl837x_regs.h) | [`MIR_SET_PMSK`](https://github.com/RuijieNetworksCommunity/rtl837x-gsw-driver/blob/a1650c6ac6e658b7ee7594ec8283d94205a001fe/src/rtk-api/dal/rtl8373/rtl8373_reg_list.c#L10932) |
| `0x632C` | [`REG_SMI_GLB_CTRL`](../include/rtl837x_regs.h) | [`SMI_GLB_CTRL`](https://github.com/RuijieNetworksCommunity/rtl837x-gsw-driver/blob/a1650c6ac6e658b7ee7594ec8283d94205a001fe/src/rtk-api/dal/rtl8373/rtl8373_reg_list.c#L4692) |
| `0x6330` | [`REG_SMI_MAC_TYPE`](../include/rtl837x_regs.h) | [`SMI_MAC_TYPE_CTRL`](https://github.com/RuijieNetworksCommunity/rtl837x-gsw-driver/blob/a1650c6ac6e658b7ee7594ec8283d94205a001fe/src/rtk-api/dal/rtl8373/rtl8373_reg_list.c#L4700) |
| `0x6334` | [`REG_SMI_PORT_POLLING`](../include/rtl837x_regs.h) | [`SMI_PORT_POLLING_SEL`](https://github.com/RuijieNetworksCommunity/rtl837x-gsw-driver/blob/a1650c6ac6e658b7ee7594ec8283d94205a001fe/src/rtk-api/dal/rtl8373/rtl8373_reg_list.c#L4708) |
| `0x63E8` | [`REG_MAC_LINK_STATUS`](../init/sfp.c) | [`MAC_LINK_STS`](https://github.com/RuijieNetworksCommunity/rtl837x-gsw-driver/blob/a1650c6ac6e658b7ee7594ec8283d94205a001fe/src/rtk-api/dal/rtl8373/rtl8373_reg_list.c#L4924) |
| `0x644C` | [`REG_SMI_PORT0_5_ADDR`](../include/rtl837x_regs.h) | [`SMI_PORT0_5_ADDR_CTRL`](https://github.com/RuijieNetworksCommunity/rtl837x-gsw-driver/blob/a1650c6ac6e658b7ee7594ec8283d94205a001fe/src/rtk-api/dal/rtl8373/rtl8373_reg_list.c#L5108) |
| `0x6450` | [`REG_SMI_PORT6_9_ADDR`](../include/rtl837x_regs.h) | [`SMI_PORT6_9_ADDR_CTRL`](https://github.com/RuijieNetworksCommunity/rtl837x-gsw-driver/blob/a1650c6ac6e658b7ee7594ec8283d94205a001fe/src/rtk-api/dal/rtl8373/rtl8373_reg_list.c#L5116) |
| `0x6454` | [`REG_SMI_CTRL`](../include/rtl837x_regs.h) | [`SMI_CTRL`](https://github.com/RuijieNetworksCommunity/rtl837x-gsw-driver/blob/a1650c6ac6e658b7ee7594ec8283d94205a001fe/src/rtk-api/dal/rtl8373/rtl8373_reg_list.c#L5124) |
| `0x65D8` | [`REG_LED_GLB_ACTIVE`](../init/switch.c) | [`LED_GLB_ACTIVE`](https://github.com/RuijieNetworksCommunity/rtl837x-gsw-driver/blob/a1650c6ac6e658b7ee7594ec8283d94205a001fe/src/rtk-api/dal/rtl8373/rtl8373_reg_list.c#L2940) |
| `0x6738` | [`VLAN_PORT_EGR_TAG`](../init/vlan.c) | [`VLAN_PORT_EGR_TAG`](https://github.com/RuijieNetworksCommunity/rtl837x-gsw-driver/blob/a1650c6ac6e658b7ee7594ec8283d94205a001fe/src/rtk-api/dal/rtl8373/rtl8373_reg_list.c#L10220) |
| `0x7124` | [`REG_MAC_FC_BASE`](../init/mac.c) | [`FC_PORT_ACT_CTRL`](https://github.com/RuijieNetworksCommunity/rtl837x-gsw-driver/blob/a1650c6ac6e658b7ee7594ec8283d94205a001fe/src/rtk-api/dal/rtl8373/rtl8373_reg_list.c#L12156) |
| `0x7854` | [`REG_NIC_INT_STS`](../include/rtl837x_regs.h) | [`NIC_INT_STS`](https://github.com/RuijieNetworksCommunity/rtl837x-gsw-driver/blob/a1650c6ac6e658b7ee7594ec8283d94205a001fe/src/rtk-api/dal/rtl8373/rtl8373_reg_list.c#L9932) |
| `0x7858` | [`REG_NIC_INT_MSK`](../include/rtl837x_regs.h) | [`NIC_INT_MSK`](https://github.com/RuijieNetworksCommunity/rtl837x-gsw-driver/blob/a1650c6ac6e658b7ee7594ec8283d94205a001fe/src/rtk-api/dal/rtl8373/rtl8373_reg_list.c#L9940) |
| `0x785C` | [`REG_CPU_RX_CTRL`](../include/rtl837x_regs.h) | [`NIC_RX_CTRL`](https://github.com/RuijieNetworksCommunity/rtl837x-gsw-driver/blob/a1650c6ac6e658b7ee7594ec8283d94205a001fe/src/rtk-api/dal/rtl8373/rtl8373_reg_list.c#L9948) |
| `0x7860` | [`REG_CPU_TX_CTRL`](../include/rtl837x_regs.h) | [`NIC_TX_CTRL`](https://github.com/RuijieNetworksCommunity/rtl837x-gsw-driver/blob/a1650c6ac6e658b7ee7594ec8283d94205a001fe/src/rtk-api/dal/rtl8373/rtl8373_reg_list.c#L9956) |
| `0x7B20` | [`REG_SDS_MODES`](../include/rtl837x_regs.h), [`REG_SDS_MODES`](../init/sfp.c) | [`SDS_MODE_SEL`](https://github.com/RuijieNetworksCommunity/rtl837x-gsw-driver/blob/a1650c6ac6e658b7ee7594ec8283d94205a001fe/src/rtk-api/dal/rtl8373/rtl8373_reg_list.c#L2484) |
| `0x7F8C` | [`REG_PIN_MUX_0`](../include/rtl837x_regs.h) | [`IO_MUX_SEL_0`](https://github.com/RuijieNetworksCommunity/rtl837x-gsw-driver/blob/a1650c6ac6e658b7ee7594ec8283d94205a001fe/src/rtk-api/dal/rtl8373/rtl8373_reg_list.c#L1052) |
| `0x7F90` | [`REG_PIN_MUX_1`](../include/rtl837x_regs.h) | [`IO_MUX_SEL_1`](https://github.com/RuijieNetworksCommunity/rtl837x-gsw-driver/blob/a1650c6ac6e658b7ee7594ec8283d94205a001fe/src/rtk-api/dal/rtl8373/rtl8373_reg_list.c#L1060) |
| `0x7F94` | [`REG_PIN_MUX_2`](../include/rtl837x_regs.h) | [`IO_MUX_SEL_2`](https://github.com/RuijieNetworksCommunity/rtl837x-gsw-driver/blob/a1650c6ac6e658b7ee7594ec8283d94205a001fe/src/rtk-api/dal/rtl8373/rtl8373_reg_list.c#L1068) |
| `0x7F9C` | [`REG_PULL_ENABLE_L`](../hal/gpio.c) | [`FORCE_PU_PD_EN_0`](https://github.com/RuijieNetworksCommunity/rtl837x-gsw-driver/blob/a1650c6ac6e658b7ee7594ec8283d94205a001fe/src/rtk-api/dal/rtl8373/rtl8373_reg_list.c#L1172) |
| `0x7FA0` | [`REG_PULL_ENABLE_H`](../hal/gpio.c) | [`FORCE_PU_PD_EN_1`](https://github.com/RuijieNetworksCommunity/rtl837x-gsw-driver/blob/a1650c6ac6e658b7ee7594ec8283d94205a001fe/src/rtk-api/dal/rtl8373/rtl8373_reg_list.c#L1180) |
| `0x7FA4` | [`REG_PULL_UP_L`](../hal/gpio.c) | [`FORCE_PU_0`](https://github.com/RuijieNetworksCommunity/rtl837x-gsw-driver/blob/a1650c6ac6e658b7ee7594ec8283d94205a001fe/src/rtk-api/dal/rtl8373/rtl8373_reg_list.c#L1188) |
| `0x7FA8` | [`REG_PULL_UP_H`](../hal/gpio.c) | [`FORCE_PU_1`](https://github.com/RuijieNetworksCommunity/rtl837x-gsw-driver/blob/a1650c6ac6e658b7ee7594ec8283d94205a001fe/src/rtk-api/dal/rtl8373/rtl8373_reg_list.c#L1196) |
| `0x7FAC` | [`REG_PULL_DOWN_L`](../hal/gpio.c) | [`FORCE_PD_0`](https://github.com/RuijieNetworksCommunity/rtl837x-gsw-driver/blob/a1650c6ac6e658b7ee7594ec8283d94205a001fe/src/rtk-api/dal/rtl8373/rtl8373_reg_list.c#L1204) |
| `0x7FB0` | [`REG_PULL_DOWN_H`](../hal/gpio.c) | [`FORCE_PD_1`](https://github.com/RuijieNetworksCommunity/rtl837x-gsw-driver/blob/a1650c6ac6e658b7ee7594ec8283d94205a001fe/src/rtk-api/dal/rtl8373/rtl8373_reg_list.c#L1212) |

[Sources and acknowledgements](../ACKNOWLEDGEMENTS.md) · [Back to ManboMux](../README.md)
