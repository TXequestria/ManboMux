# Acknowledgements

ManboMux was designed, integrated and tested on hardware by **TX Equestria**. Thanks to the people who published working firmware, board descriptions, switch drivers, register definitions and toolchains for these devices.

The maintainer confirms that ManboMux **copied and adapted code from two repositories**, [RTLPlayground/firmware](https://github.com/RTLPlayground/firmware) and [RuijieNetworksCommunity/rtl837x-gsw-driver](https://github.com/RuijieNetworksCommunity/rtl837x-gsw-driver). See [register sources](#register-sources) and [SerDes patch tables](#serdes-patch-tables) for the comparisons. The tables separate known reuse from likely influences and technical comparisons. Matching hardware constants alone cannot establish who wrote a routine. See the [upstream notices](NOTICE.md) for file-specific terms and open questions.

## RTLPlayground

Special thanks to **The RTLPlayground Contributors** and the [RTLPlayground firmware project](https://github.com/RTLPlayground/firmware). The project history records [39a4a07e](https://github.com/RTLPlayground/firmware/tree/39a4a07e99103589678e46d93bc1277085f4ec5b) as the reference snapshot and [2f31e2cd](https://github.com/RTLPlayground/firmware/tree/2f31e2cd3d023e8a88ae282a8ab79315f275fb0d) as a later comparison. The PHY source specifically records the first revision. The individual links below point to browsable upstream files on `main`, which can change.

### Direct reuse, documented adaptations and matching tables

| Local code | Upstream work | Relationship |
| --- | --- | --- |
| [Bank trampoline](src/crtbank.asm) | [crtbank.asm][crt] | Taken directly from RTLPlayground, as confirmed by the maintainer. Section declarations and the call and return instructions match. |
| [MAC](init/mac.c) | [Initialization][init], [port control][port], [registers][regs] and [phy.h][phyh] | Adapted initialization, flow control and EEE sequences. The original MIT notice is retained. |
| [SerDes](init/serdes.c) and [mode definitions](include/init/serdes.h) | [SerDes source][serdes], [header][serdesh] and [initialization][init] | Adapted PCS sequences and presets. The original MIT notice is retained. |
| [PHY](init/phy.c) | [RTL8224 PHY code][phy] and [initialization][init] | The 20 command/value pairs preserve the upstream order after reversing the two columns. The sentinel is separate. The mode sequence also shares the `0x0FE0` mask and `0x000D` selection. |
| [L2](init/l2.c) and [VLAN](init/vlan.c) | [rtl837x_port.c][port] | Port flush, learning limit, isolation, VLAN creation and inverse tag mask. ManboMux omits the CPU from the service VLANs. |
| [Xiaomi](include/hardware/xiaomi_mux.h) and [Sirivision](include/hardware/sirivision_mux.h) | [MD09HT_V30.c][xiaomi], [S25G1109FP_V1_3.c][siri], [machine.h][machineh], [machine.c][machine] | Board wiring, lane control, PHY and SFP signals. ManboMux assigns its own WAN and LAN roles. |

### SerDes patch tables

The [eight local arrays](init/serdes.c) match all 117 ordered page, register and value triples in both [RTLPlayground][serdes] and the [Realtek SDK published by hanwckf][sdkpatch]. The 10G tables also match the recorded [RuijieNetworksCommunity][r1patch] and [JiaY-shi][r2patch] snapshots. The counts exclude end markers and cover both boards.

| ManboMux | RTLPlayground | Realtek SDK | Entries |
| --- | --- | --- | ---: |
| `patch_10g`, N / non-N | `patch_an_10p3125g_b` / `_a` | `an_10p3125g_chipb` / `_chipa` | 18 / 14 |
| `patch_2g5`, N / non-N | `patch_an_3p125g_b` / `_a` | `an_3p125g_chipb` / `_chipa` | 17 / 13 |
| `patch_1g`, shared | `patch_an_1p25g_a` and `_b` | `an_1p25g_chipa` and `_chipb` | 17 |
| `patch_100m`, N / non-N | `patch_an_125m_b` / `_a` | `an_125m_chipb` / `_chipa` | 17 / 13 |
| `patch_mac` | `patch_data_mac` | `dig_patch_mac` | 8 |

The 10 December 2026 SerDes snapshot already credited RTLPlayground and contained 77 of these entries across five arrays. It predates the archived Xiaomi comparison reports. Xiaomi uses the B preset and Sirivision the A preset for the switch ASIC. The [external RTL8224](init/phy.c) uses a separate 20-write sequence credited to RTLPlayground.

### Additional likely influences and comparisons

These entries give credit where the routines, order of operations or field choices are similar. The last column states the limits of each comparison.

| Local area | Related RTLPlayground files | Evidence |
| --- | --- | --- |
| [Flash](hal/flash.c) | [rtl837x_flash.c][flash] | Strong match in three helper names, the mapped-read modes and dummy cycles, `9` / `0x19` presets and status write. |
| [GPIO](hal/gpio.c), [I²C](hal/i2c.c) | [Pin control][pins], [pin declarations][pinsh], [boot][boot] | GPIO30/54 mux, pull selection order, SCL3/SDA4 and EEPROM trigger/status checks. ManboMux reads a byte at a time. |
| [SMI](init/smi.c), [switch startup](init/switch.c) | [boot.c][boot], [rtl837x_init.c][init] | Similar type/poll/MDC sequence, `0x1F` placeholder, temperature latch, LED29 and QXGMII sequence. |
| [SFP](init/sfp.c) | [sfp.c][sfp] | Nonzero nominal-rate ranges match `sfp_rate_to_sds_config`. The single-slot state machine and zero-rate fallback differ. |
| [ASIC access](hal/asic.c), [startup hook](src/pre_main_hook.c) | [SFR map][sfr], [controller access][main], [PHY access][phy] | Command and data windows, odd opcodes, page mapping and SMI packing agree. The [RTLPlayground startup sequence](https://github.com/RTLPlayground/firmware/blob/39a4a07e99103589678e46d93bc1277085f4ec5b/rtlplayground.c#L1641-L1649) also uses the `0xB9` / `0xBA` pair. Its bit meanings remain uncertain. |
| [Clock](hal/clock.c), [interrupts](hal/interrupt.c), [timer](hal/timer.c) | [rtlplayground.c][main], [rtl837x_sfr.h][sfr] | Timer2, vector 5, CPU idle and clock assumptions. The source of the Timer0/1 values is unclear. |
| [Chip check](hal/chip.c), [lockdown](hal/early_lockdown.c) | [Register map][regs], [boot.c][boot] | Same identification and NIC fields. ManboMux disables the NIC paths. A shared register alone gives weak evidence of reuse. |
| [Group and multicast controls](init/misc.c) | [rtl837x_igmp.c][igmp], [register map][regs] | Similar multicast lookup and flooding controls. Different port presets and engine policy. |
| [Static port states](init/stp.c) | [rtl837x_stp.c][stp] | Same two-bit fields. No STP protocol implementation is included in ManboMux. |

## Realtek, Linux and OpenWrt

Thanks to **Realtek Semiconductor Corporation**, the Linux networking community and the maintainers who made the following trees available. The hardware research used all three RTL837x driver distributions below. They share substantial SDK material. **RuijieNetworksCommunity is the confirmed driver source.** The extraction scripts also select this tree for the register catalog and the SDK links in the OEM comparison. Direct copying from JiaY-shi, hanwckf or the main OpenWrt tree remains unconfirmed. See the [driver comparison table](NOTICE.md#realtek-linux-driver-and-sdk-material) and [ASIC address index](docs/registers.md#asic-address-index).

| Research snapshot | Scope |
| --- | --- |
| [RuijieNetworksCommunity/rtl837x-gsw-driver · a1650c6a](https://github.com/RuijieNetworksCommunity/rtl837x-gsw-driver/tree/a1650c6ac6e658b7ee7594ec8283d94205a001fe) | **Confirmed code reuse.** Thanks to the contributors and [package maintainer air jinkela](https://github.com/RuijieNetworksCommunity/rtl837x-gsw-driver/blob/master/Makefile). Primary register and table source. Realtek RTL8373 DAL, [MDIO](https://github.com/RuijieNetworksCommunity/rtl837x-gsw-driver/blob/a1650c6ac6e658b7ee7594ec8283d94205a001fe/src/rtl837x_mdio.c) and [swconfig](https://github.com/RuijieNetworksCommunity/rtl837x-gsw-driver/blob/a1650c6ac6e658b7ee7594ec8283d94205a001fe/src/rtl837x_swconfig.c) integration. |
| [JiaY-shi/rtl83xx · 42755cad](https://github.com/JiaY-shi/rtl83xx/tree/42755cad58fdd6ca064e7bda1b5e3300e30b1481) | **Comparison.** Thanks to JiaY-shi and the [TP-Link source contributors](https://github.com/JiaY-shi/rtl83xx/blob/main/Makefile). RTL8372 driver and RTL8373 DAL under `src/rtl8372`, Broadcom integration and TP-Link GPL source history. |
| [hanwckf/rtl8372 · 749dbc62](https://gitee.com/hanwckf/rtl8372/tree/749dbc620462bdf46e83b90a7ce8a968247eac20) | **Comparison.** Thanks to [hanwckf](https://gitee.com/hanwckf/rtl8372/blob/master/Makefile) and [airjinkela](https://gitee.com/hanwckf/rtl8372/tree/master/src). OpenWrt switch packaging, SDK tables, MDIO and swconfig. |
| [OpenWrt · 8966964a](https://github.com/openwrt/openwrt/tree/8966964a68f59da94792d61421d2b991891e659d) and [firewall4 · 3722eadc](https://github.com/openwrt/firewall4/tree/3722eadc088c3ab81389596ca9796112b436583a) | **Research.** RTL8224 phylib, QXGMII and host networking research. The router runs separately from this firmware. |
| [Linux · c7e6e954](https://github.com/torvalds/linux/tree/c7e6e95444f8ce006354c276220cbcf1948d086a) | Comparison of PHY, SFP, DSA, bridge, regmap and offload interfaces. No claim that this firmware runs Linux or that mainline DSA supports these two boards. |

Thanks to the OpenWrt and Linux PHY contributors for two additional comparison points. [Damien Dejean's OpenWrt RTL8224 patch](https://github.com/openwrt/openwrt/commit/c99a30668d5f01832fb27fec644975b05ce527d7) helps decode the indirect command and data registers. Of its 16 explicit SerDes writes, 15 also appear in the 20-entry ManboMux sequence. At page `0x2E`, register `0x15`, the OpenWrt patch writes `0xF5F1`. ManboMux and RTLPlayground write `0xF5C1`. The [Linux Realtek PHY driver](https://kernel.googlesource.com/pub/scm/linux/kernel/git/torvalds/linux/%2B/bae28a1b11f422d0214654800d9425e042295c71/drivers/net/phy/realtek/realtek_main.c) provides another comparison for RTL8224 pair order and polarity. These two comparisons do not establish a direct import from either file.

## Register sources

The register catalog was extracted from the [Realtek RTL8373 DAL in RuijieNetworksCommunity][r1dal]. It covered 6,181 fields across 1,800 register IDs. The study used the [register list][reglist], [field descriptors][fields], [address macros][macros], [table list][tables] and [table fields][tablefields]. The [register guide](docs/registers.md#asic-address-index) links the firmware's offsets to those descriptors.

The 74 OEM-to-SDK comparisons used the same driver revision. Two addresses, `0x18CE` and `0x18DC`, remain unidentified. Earlier three-way comparisons used RTLPlayground as their firmware reference. The Xiaomi logs recorded emulated CPU requests. These observations helped distinguish writes missing from an early build from those deliberately omitted.

## Hardware and standards

- The [RTL8372N-CG Rev. 0.3 data sheet](https://atta.szlcsc.com/upload/public/pdf/source/20250828/667A9D6D82530D707342606ADDCA40CF.pdf), Xiaomi SW-106T-A firmware analysis and tests on both boards informed hardware research. The maintainer used the Xiaomi firmware as a behavioral comparison and confirms that **no Xiaomi OEM register or patch table was imported**. The [zero-rate SFP fallback](init/sfp.c) is an example of an observed behavior. It is separate from the register tables. [emesix's ONT-S207CW-62TS-SE notes](https://github.com/emesix/ONT-S207CW-62TS-SE/tree/59cea3e2b57c8793ceb2062f619a54aeec65293c) supplied a separate board comparison. No vendor firmware dump is included.
- Protocol references include [IEEE group MAC addresses](https://standards.ieee.org/products-programs/regauth/grpmac/public/), [IANA IEEE 802 numbers](https://www.iana.org/assignments/ieee-802-numbers/ieee-802-numbers.xhtml), SFF-8472 serial identification, [RFC 4541](https://www.rfc-editor.org/rfc/rfc4541.html), [RFC 4861](https://www.rfc-editor.org/rfc/rfc4861.html) and the [Linux bridge documentation](https://docs.kernel.org/networking/bridge.html).

The historical research also used RTLPlayground's [common definitions](https://github.com/RTLPlayground/firmware/blob/39a4a07e99103589678e46d93bc1277085f4ec5b/rtl837x_common.h), [trap handling](https://github.com/RTLPlayground/firmware/blob/39a4a07e99103589678e46d93bc1277085f4ec5b/rtl837x_trap.c), [LACP](https://github.com/RTLPlayground/firmware/blob/39a4a07e99103589678e46d93bc1277085f4ec5b/rtl837x_lacp.c), [storm controls](https://github.com/RTLPlayground/firmware/blob/39a4a07e99103589678e46d93bc1277085f4ec5b/rtl837x_storm.c), [command parser](https://github.com/RTLPlayground/firmware/blob/39a4a07e99103589678e46d93bc1277085f4ec5b/cmd_parser.c), [web interface](https://github.com/RTLPlayground/firmware/blob/39a4a07e99103589678e46d93bc1277085f4ec5b/html/app.js) and [image builder](https://github.com/RTLPlayground/firmware/blob/39a4a07e99103589678e46d93bc1277085f4ec5b/tools/imagebuilder.c). These are credits for the comparison work. The firmware does not ship the upstream CLI, web interface or image builder.

## Development tools

Thanks to Jari Komppa for [emu8051](https://github.com/jarikomppa/emu8051/tree/5dc681275151c4a5d7b85ec9ff4ceb1b25abd5a8), used in the first historical comparison, and to the authors of the [Keil 8051 instruction reference](https://www.keil.com/support/man/docs/is51/is51_instructions.asp). These were research tools.

Thanks to [SDCC](https://sdcc.sourceforge.net/) and its MCS-51 runtime contributors, including Maarten Brock and Oleg Endo for the [bank-switch example](https://sourceforge.net/p/sdcc/code/16757/tree/trunk/sdcc/device/lib/mcs51/crtbank.asm). [Dzantemir's SDCC-MDF](https://marketplace.visualstudio.com/items?itemName=Dzantemir.sdcc-mdf) supplied the project workflow and likely editor scaffolding. The archived upload configuration names [flashrom](https://www.flashrom.org/). The host checks use [GCC](https://gcc.gnu.org/) and [Python](https://www.python.org/).

## AI assistance

The maintainer thanks OpenAI's **GPT 6**, **GPT 6.2**, **GPT 6.2 sol**, **GPT 6.2 astra** and **GPT 6.3 astra** for assistance across the project with research, register interpretation, implementation, debugging, review and documentation. These are the model names supplied by the maintainer. The maintainer made the design decisions and performed the hardware tests.

[Back to ManboMux](README.md)

[boot]: https://github.com/RTLPlayground/firmware/blob/main/boot.c
[crt]: https://github.com/RTLPlayground/firmware/blob/main/crtbank.asm
[fields]: https://github.com/RuijieNetworksCommunity/rtl837x-gsw-driver/blob/a1650c6ac6e658b7ee7594ec8283d94205a001fe/src/rtk-api/dal/rtl8373/rtl8373_regField_list.c
[flash]: https://github.com/RTLPlayground/firmware/blob/main/rtl837x_flash.c
[igmp]: https://github.com/RTLPlayground/firmware/blob/main/rtl837x_igmp.c
[init]: https://github.com/RTLPlayground/firmware/blob/main/rtl837x_init.c
[machine]: https://github.com/RTLPlayground/firmware/blob/main/machine.c
[machineh]: https://github.com/RTLPlayground/firmware/blob/main/machine.h
[macros]: https://github.com/RuijieNetworksCommunity/rtl837x-gsw-driver/blob/a1650c6ac6e658b7ee7594ec8283d94205a001fe/src/rtk-api/dal/rtl8373/rtl8373_reg_definition.h
[main]: https://github.com/RTLPlayground/firmware/blob/main/rtlplayground.c
[phy]: https://github.com/RTLPlayground/firmware/blob/main/rtl837x_phy.c
[phyh]: https://github.com/RTLPlayground/firmware/blob/main/phy.h
[pins]: https://github.com/RTLPlayground/firmware/blob/main/rtl837x_pins.c
[pinsh]: https://github.com/RTLPlayground/firmware/blob/main/rtl837x_pins.h
[port]: https://github.com/RTLPlayground/firmware/blob/main/rtl837x_port.c
[reglist]: https://github.com/RuijieNetworksCommunity/rtl837x-gsw-driver/blob/a1650c6ac6e658b7ee7594ec8283d94205a001fe/src/rtk-api/dal/rtl8373/rtl8373_reg_list.c
[regs]: https://github.com/RTLPlayground/firmware/blob/main/rtl837x_regs.h
[r1dal]: https://github.com/RuijieNetworksCommunity/rtl837x-gsw-driver/tree/a1650c6ac6e658b7ee7594ec8283d94205a001fe/src/rtk-api/dal/rtl8373
[r1patch]: https://github.com/RuijieNetworksCommunity/rtl837x-gsw-driver/blob/a1650c6ac6e658b7ee7594ec8283d94205a001fe/src/rtk-api/dal/rtl8373/dal_rtl8373_switch.c#L58-L65
[r2patch]: https://github.com/JiaY-shi/rtl83xx/blob/42755cad58fdd6ca064e7bda1b5e3300e30b1481/src/rtl8372/dal/rtl8373/dal_rtl8373_switch.c#L87-L94
[sdkpatch]: https://gitee.com/hanwckf/rtl8372/blob/master/src/rtk-api/dal/rtl8373/dal_rtl8373_switch.c
[serdes]: https://github.com/RTLPlayground/firmware/blob/main/rtl837x_serdes.c
[serdesh]: https://github.com/RTLPlayground/firmware/blob/main/rtl837x_serdes.h
[sfp]: https://github.com/RTLPlayground/firmware/blob/main/sfp.c
[sfr]: https://github.com/RTLPlayground/firmware/blob/main/rtl837x_sfr.h
[siri]: https://github.com/RTLPlayground/firmware/blob/main/machine/pcb/S25G1109FP_V1_3.c
[stp]: https://github.com/RTLPlayground/firmware/blob/main/rtl837x_stp.c
[tablefields]: https://github.com/RuijieNetworksCommunity/rtl837x-gsw-driver/blob/a1650c6ac6e658b7ee7594ec8283d94205a001fe/src/rtk-api/dal/rtl8373/rtl8373_tableField_list.c
[tables]: https://github.com/RuijieNetworksCommunity/rtl837x-gsw-driver/blob/a1650c6ac6e658b7ee7594ec8283d94205a001fe/src/rtk-api/dal/rtl8373/rtl8373_table_list.c
[xiaomi]: https://github.com/RTLPlayground/firmware/blob/main/machine/pcb/MD09HT_V30.c
