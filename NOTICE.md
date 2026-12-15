# Source and license notices

**ManboMux v0.1.2-rc3** includes the [GNU General Public License, version 2](LICENSE). The maintainer confirms code reuse from [RTLPlayground/firmware](https://github.com/RTLPlayground/firmware) and [RuijieNetworksCommunity/rtl837x-gsw-driver](https://github.com/RuijieNetworksCommunity/rtl837x-gsw-driver). Existing notices apply to their respective material.

## RTLPlayground firmware

The bank-switch assembly in [src/crtbank.asm](src/crtbank.asm) came directly from [RTLPlayground/firmware](https://github.com/RTLPlayground/firmware/blob/main/crtbank.asm). The ManboMux copy includes English comments added in RC0. [init/mac.c](init/mac.c) and [init/serdes.c](init/serdes.c) retain their complete upstream MIT notices. The following notice accompanies the RTLPlayground material covered by that license, including extracts and adaptations elsewhere in this tree.

```text
MIT License

Copyright (c) 2025 The RTLPlayground Contributors

Permission is hereby granted, free of charge, to any person obtaining a copy
of this software and associated documentation files (the "Software"), to deal
in the Software without restriction, including without limitation the rights
to use, copy, modify, merge, publish, distribute, sublicense, and/or sell
copies of the Software, and to permit persons to whom the Software is
furnished to do so, subject to the following conditions:

The above copyright notice and this permission notice shall be included in all
copies or substantial portions of the Software.

THE SOFTWARE IS PROVIDED "AS IS", WITHOUT WARRANTY OF ANY KIND, EXPRESS OR
IMPLIED, INCLUDING BUT NOT LIMITED TO THE WARRANTIES OF MERCHANTABILITY,
FITNESS FOR A PARTICULAR PURPOSE AND NONINFRINGEMENT. IN NO EVENT SHALL THE
AUTHORS OR COPYRIGHT HOLDERS BE LIABLE FOR ANY CLAIM, DAMAGES OR OTHER
LIABILITY, WHETHER IN AN ACTION OF CONTRACT, TORT OR OTHERWISE, ARISING FROM,
OUT OF OR IN CONNECTION WITH THE SOFTWARE OR THE USE OR OTHER DEALINGS IN THE
SOFTWARE.
```

The [upstream license](https://github.com/RTLPlayground/firmware/blob/main/LICENSE) and individual file declarations should be read together. The versions of [rtl837x_port.c][port], [rtl837x_phy.c][phy], [rtl837x_flash.c][flash], [rtl837x_igmp.c][igmp] and [rtl837x_stp.c][stp] inspected on upstream `main` mark their code as public domain. That statement is specific to the identified upstream files. Check the version actually used for each passage. The [acknowledgements](ACKNOWLEDGEMENTS.md) list other matches and their limits.

The SDCC MCS-51 [runtime example](https://sourceforge.net/p/sdcc/code/16757/tree/trunk/sdcc/device/lib/mcs51/crtbank.asm) shares the banking convention and a similar instruction pattern. Its header names Maarten Brock and Oleg Endo and specifies GPL version 2 or later with a conditional executable-linking exception. ManboMux obtained its trampoline from RTLPlayground. The comparison alone establishes no earlier chain of copying. Check any SDCC runtime files or objects separately before redistributing them.

## Realtek Linux driver and SDK material

Realtek Semiconductor Corporation and the respective driver authors retain rights in their work. **The maintainer identifies RuijieNetworksCommunity/rtl837x-gsw-driver as a direct code source.** The recorded study used commit `a1650c6ac6e658b7ee7594ec8283d94205a001fe`. The exact paths, copied ranges, version and applicable notices for each passage are still under review. The links below are concrete leads from the register study. They identify matching functions and field layouts without attributing a whole local file to any one driver.

| ManboMux area | Realtek RTL8373 driver evidence in the recorded RuijieNetworksCommunity snapshot |
| --- | --- |
| [ACL](hal/acl.c) | [Rule and care table][acl1], [actions][acl2], [reset][acl3], [miss policy][acl4] and [port lookup][acl5] |
| [VLAN](init/vlan.c) | [Table fields][vt], [egress filtering][v1], [ingress membership][v2], [frame admission][v3] and [tag mode][v4] |
| [Learning and reserved multicast](init/l2.c) | [Dynamic flush][flush], [compressed RMA selectors][rma] and [compound LLDP][lldp] |
| [Multicast and aggregation](init/misc.c) | [IGMP controls][igmp1], [port actions][igmp2], [router ports][igmp3], [lookup key][lut], [flood masks][flood] and [aggregation members][trk] |
| [MAC](init/mac.c), [PHY](init/phy.c), [SerDes](init/serdes.c) | [Model dispatch][dispatch], [non-N initialization][non], [PHY access][phyaccess] and the [register definitions][macros] |
| [Shared offsets](include/rtl837x_regs.h) and HAL | [Register descriptors][reglist], [field geometry][fields] and the [local register index](docs/registers.md) |

### Driver terms and scope of attribution

The [driver credits](ACKNOWLEDGEMENTS.md#realtek-linux-and-openwrt) and [register sources](ACKNOWLEDGEMENTS.md#register-sources) distinguish confirmed reuse from comparisons. The attribution does not extend a repository-level license to material whose individual terms have yet to be checked.

- [RuijieNetworksCommunity/rtl837x-gsw-driver](https://github.com/RuijieNetworksCommunity/rtl837x-gsw-driver) provides [GPL version 2 at the repository level](https://github.com/RuijieNetworksCommunity/rtl837x-gsw-driver/blob/master/LICENSE). Individual SDK files include Realtek notices. For example, [chip.h](https://github.com/RuijieNetworksCommunity/rtl837x-gsw-driver/blob/master/src/rtk-api/chip.h) identifies Realtek Semiconductor Corporation, 2008. Some legacy headers refer to separate authorization.
- [JiaY-shi/rtl83xx](https://github.com/JiaY-shi/rtl83xx) describes TP-Link GPL sources. The recorded snapshot had no single root license and includes Broadcom and Realtek notices.
- [hanwckf/rtl8372](https://gitee.com/hanwckf/rtl8372) has an [OpenWrt package recipe](https://gitee.com/hanwckf/rtl8372/blob/master/Makefile) declaring GPL-2.0. Its [switch source](https://gitee.com/hanwckf/rtl8372/blob/master/src/rtk-api/dal/rtl8373/dal_rtl8373_switch.c) and [ACL source](https://gitee.com/hanwckf/rtl8372/blob/master/src/rtk-api/dal/rtl8373/dal_rtl8373_acl.c) carry separate proprietary notices from Realtek Semiconductor Corp. (2012 and 2013, respectively). Those notices belong to the files examined in this comparison tree. Verify the actual files used from RuijieNetworksCommunity separately.

The three distributions share generated SDK material. Matching tables do not establish independent authorship, a grant for every file or the exact source of each copied passage. Conversely, finding a register in a GPL-covered file does not by itself assign that license to every implementation that uses the register.

### Comparisons and OEM observations

Direct reuse from JiaY-shi, hanwckf and the main OpenWrt tree remains unconfirmed. Reviewing or adapting an external driver packaged for OpenWrt is distinct from importing code from OpenWrt itself. The maintainer reports that the Xiaomi firmware was used for behavioral analysis and comparison, with no import of its register or patch tables. No OEM binaries or transaction logs are included.

### Before public redistribution

For each reused passage, record the original repository, revision, path, symbols, copyright, license or exception, and local changes. Restore all applicable notices. If a grant is unclear, establish the permission or remove or independently replace that material before release. Check the applicable terms against the [GPLv2 text in this tree](LICENSE). If distributing a binary, also review linked runtime objects and the source, build and installation materials required by the chosen terms.

[Credits and revision links](ACKNOWLEDGEMENTS.md) · [GPLv2](LICENSE) · [Release notes](CHANGELOG.md)

[acl1]: https://github.com/RuijieNetworksCommunity/rtl837x-gsw-driver/blob/a1650c6ac6e658b7ee7594ec8283d94205a001fe/src/rtk-api/dal/rtl8373/dal_rtl8373_acl.c#L672
[acl2]: https://github.com/RuijieNetworksCommunity/rtl837x-gsw-driver/blob/a1650c6ac6e658b7ee7594ec8283d94205a001fe/src/rtk-api/dal/rtl8373/dal_rtl8373_acl.c#L812
[acl3]: https://github.com/RuijieNetworksCommunity/rtl837x-gsw-driver/blob/a1650c6ac6e658b7ee7594ec8283d94205a001fe/src/rtk-api/dal/rtl8373/dal_rtl8373_acl.c#L1823
[acl4]: https://github.com/RuijieNetworksCommunity/rtl837x-gsw-driver/blob/a1650c6ac6e658b7ee7594ec8283d94205a001fe/src/rtk-api/dal/rtl8373/dal_rtl8373_acl.c#L1868
[acl5]: https://github.com/RuijieNetworksCommunity/rtl837x-gsw-driver/blob/a1650c6ac6e658b7ee7594ec8283d94205a001fe/src/rtk-api/dal/rtl8373/dal_rtl8373_acl.c#L1930
[dispatch]: https://github.com/RuijieNetworksCommunity/rtl837x-gsw-driver/blob/a1650c6ac6e658b7ee7594ec8283d94205a001fe/src/rtk-api/dal/rtl8373/dal_rtl8373_switch.c#L3276
[fields]: https://github.com/RuijieNetworksCommunity/rtl837x-gsw-driver/blob/a1650c6ac6e658b7ee7594ec8283d94205a001fe/src/rtk-api/dal/rtl8373/rtl8373_regField_list.c
[flash]: https://github.com/RTLPlayground/firmware/blob/main/rtl837x_flash.c
[flood]: https://github.com/RuijieNetworksCommunity/rtl837x-gsw-driver/blob/a1650c6ac6e658b7ee7594ec8283d94205a001fe/src/rtk-api/dal/rtl8373/dal_rtl8373_lut.c#L3660
[flush]: https://github.com/RuijieNetworksCommunity/rtl837x-gsw-driver/blob/a1650c6ac6e658b7ee7594ec8283d94205a001fe/src/rtk-api/dal/rtl8373/dal_rtl8373_lut.c#L1542
[igmp]: https://github.com/RTLPlayground/firmware/blob/main/rtl837x_igmp.c
[igmp1]: https://github.com/RuijieNetworksCommunity/rtl837x-gsw-driver/blob/a1650c6ac6e658b7ee7594ec8283d94205a001fe/src/rtk-api/dal/rtl8373/dal_rtl8373_igmp.c#L116
[igmp2]: https://github.com/RuijieNetworksCommunity/rtl837x-gsw-driver/blob/a1650c6ac6e658b7ee7594ec8283d94205a001fe/src/rtk-api/dal/rtl8373/dal_rtl8373_igmp.c#L257
[igmp3]: https://github.com/RuijieNetworksCommunity/rtl837x-gsw-driver/blob/a1650c6ac6e658b7ee7594ec8283d94205a001fe/src/rtk-api/dal/rtl8373/dal_rtl8373_igmp.c#L1147
[lldp]: https://github.com/RuijieNetworksCommunity/rtl837x-gsw-driver/blob/a1650c6ac6e658b7ee7594ec8283d94205a001fe/src/rtk-api/dal/rtl8373/dal_rtl8373_rma.c#L389
[lut]: https://github.com/RuijieNetworksCommunity/rtl837x-gsw-driver/blob/a1650c6ac6e658b7ee7594ec8283d94205a001fe/src/rtk-api/dal/rtl8373/dal_rtl8373_lut.c#L2456
[macros]: https://github.com/RuijieNetworksCommunity/rtl837x-gsw-driver/blob/a1650c6ac6e658b7ee7594ec8283d94205a001fe/src/rtk-api/dal/rtl8373/rtl8373_reg_definition.h
[non]: https://github.com/RuijieNetworksCommunity/rtl837x-gsw-driver/blob/a1650c6ac6e658b7ee7594ec8283d94205a001fe/src/rtk-api/dal/rtl8373/dal_rtl8373_switch.c#L2745
[phy]: https://github.com/RTLPlayground/firmware/blob/main/rtl837x_phy.c
[phyaccess]: https://github.com/RuijieNetworksCommunity/rtl837x-gsw-driver/blob/a1650c6ac6e658b7ee7594ec8283d94205a001fe/src/rtk-api/dal/rtl8373/dal_rtl8373_switch.c#L1227
[port]: https://github.com/RTLPlayground/firmware/blob/main/rtl837x_port.c
[reglist]: https://github.com/RuijieNetworksCommunity/rtl837x-gsw-driver/blob/a1650c6ac6e658b7ee7594ec8283d94205a001fe/src/rtk-api/dal/rtl8373/rtl8373_reg_list.c
[rma]: https://github.com/RuijieNetworksCommunity/rtl837x-gsw-driver/blob/a1650c6ac6e658b7ee7594ec8283d94205a001fe/src/rtk-api/dal/rtl8373/dal_rtl8373_rma.c#L43
[stp]: https://github.com/RTLPlayground/firmware/blob/main/rtl837x_stp.c
[trk]: https://github.com/RuijieNetworksCommunity/rtl837x-gsw-driver/blob/a1650c6ac6e658b7ee7594ec8283d94205a001fe/src/rtk-api/dal/rtl8373/dal_rtl8373_trunk.c#L47
[v1]: https://github.com/RuijieNetworksCommunity/rtl837x-gsw-driver/blob/a1650c6ac6e658b7ee7594ec8283d94205a001fe/src/rtk-api/dal/rtl8373/dal_rtl8373_vlan.c#L404
[v2]: https://github.com/RuijieNetworksCommunity/rtl837x-gsw-driver/blob/a1650c6ac6e658b7ee7594ec8283d94205a001fe/src/rtk-api/dal/rtl8373/dal_rtl8373_vlan.c#L559
[v3]: https://github.com/RuijieNetworksCommunity/rtl837x-gsw-driver/blob/a1650c6ac6e658b7ee7594ec8283d94205a001fe/src/rtk-api/dal/rtl8373/dal_rtl8373_vlan.c#L641
[v4]: https://github.com/RuijieNetworksCommunity/rtl837x-gsw-driver/blob/a1650c6ac6e658b7ee7594ec8283d94205a001fe/src/rtk-api/dal/rtl8373/dal_rtl8373_vlan.c#L726
[vt]: https://github.com/RuijieNetworksCommunity/rtl837x-gsw-driver/blob/a1650c6ac6e658b7ee7594ec8283d94205a001fe/src/rtk-api/dal/rtl8373/rtl8373_tableField_list.c#L28
