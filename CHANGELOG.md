# ManboMux release history

## v0.1.2-rc3

- The SDCC project now uses the name `manbo-mux`. The included [project configuration](sdcc-project.json) selects Sirivision by default.
- [LICENSE](LICENSE) contains the GNU GPL version 2 text. [NOTICE.md](NOTICE.md) records upstream terms and the remaining file-level checks.
- [Register sources](ACKNOWLEDGEMENTS.md#register-sources) and [SerDes patch tables](ACKNOWLEDGEMENTS.md#serdes-patch-tables) are documented in the acknowledgements. See the [hardware tests](#hardware-tests) for the scope of the v0.1.1 results.

## RC0 attribution revision · 15 December 2026

The attribution review identified RTLPlayground and RuijieNetworksCommunity as confirmed code sources and documented the Xiaomi comparison. Direct reuse from the other driver trees remained unconfirmed.

## v0.1.2-rc0 · 15 December 2026

**Source review candidate.** The firmware policy, startup order, register values, executable assembly and SDCC project configuration are carried forward from v0.1.1. Changes to the firmware files are limited to comments and whitespace. The new tests live outside the firmware source directories.

### Changes

- Translated the comments in the 22 firmware C files, 25 headers and one assembly file into English. Documented bit fields, address spaces, timers, sentinels and table entries. Marked unexplained presets and uncertain hardware effects.
- Corrected historical descriptions of Sirivision boot order, SFP loss-of-signal behavior, external MAC coverage and IGMP/MLD control. The RTL8224 ID check precedes the external mode read. Earlier shared SerDes setup already accesses logical PHY0.
- Added [wiring and policy documentation](README.md), an editable [SVG diagram](docs/topology.svg), [build notes](docs/build.md) and [87 ASIC register offsets](docs/registers.md). Recorded earlier board and isolation findings separately from the [hardware tests](#hardware-tests).
- Recorded [confirmed reuse and possible influences](ACKNOWLEDGEMENTS.md), preserved the [upstream notices](NOTICE.md) and compared four license options. RC0 left the choice open.
- Added a [host runner](tests/run.py) and [register-write test](tests/policy_test.c) for both board profiles. No target firmware binary is included.

### Verification performed for RC0

| Check | Result |
| --- | --- |
| File inventory against the v0.1.1 source baseline | All 48 firmware files retained at the original relative paths |
| C and header tokens after removing comments, including preprocessor directives | Matched the baseline |
| Host GCC 14.2.0 preprocessing | All 22 C units matched by token for each board, 44 comparisons total |
| Assembly, editor and build files | Assembly directives, labels and instructions matched. The project JSON, editor files and ignore rules were byte-identical |
| Original MIT notices | Both source blocks preserved byte for byte |
| Host syntax and selection guards | Both valid profiles passed. Missing and double selection were rejected |
| Policy tests with a register stub | Passed for both boards on the baseline and RC0. Also passed under the host undefined-behavior sanitizer |
| SDCC compilation, linking, flash packaging and hardware tests | No new run for RC0. The review environment lacked an SDCC installation and target boards |

The baseline for these comparisons was the v0.1.1 source tree. The hardware observations below apply to v0.1.1.

## v0.1.1 · 13 December 2026

### Hardware tests

The maintainer connected Xiaomi SW-106T-A port 6 to Sirivision SR-S25G2109F port 9 over one optical trunk. See the [front-panel map](README.md#wiring) for the access ports.

| Path | Observed result |
| --- | --- |
| LAN ↔ LAN, VID 114 | Forwarded in both directions |
| WAN ↔ WAN, VID 514 | Forwarded in both directions |
| LAN → WAN and WAN → LAN | Blocked in both directions |
| Access VLAN filtering | The nonzero VIDs tested were rejected |
| Sirivision 2 ↔ 3 and 4 ↔ 5 | Forwarded within the RTL8224 group and across the external and internal PHY groups |

The test record contains no exhaustive VID sweep, per-frame captures or reset-window measurements. See [board startup](docs/build.md#board-startup) and [isolation checks](README.md#isolation-checks) for follow-up checks.
