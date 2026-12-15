# Building the firmware

The project targets an 8051 core with banked code. [SDCC](https://sdcc.sourceforge.net/) and the [SDCC-MDF](https://marketplace.visualstudio.com/items?itemName=Dzantemir.sdcc-mdf) project configuration are the starting point. No SDCC compiler or flash utility is bundled.

## Select one target

1. Confirm the enclosure **and** PCB revision against the [board profiles](../include/hardware/). A matching ASIC ID cannot distinguish every wiring variant.
2. Open the repository root as the project folder. Set the SDCC path for your machine in VS Code. The [ignore rules](../.gitignore) keep local editor settings out of a fresh checkout.
3. Edit the `defines` array in [sdcc-project.json](../sdcc-project.json). Use exactly one row from this table. A macro defined as `0` is still defined.
4. Run **SDCC: Clean**, then **SDCC: Build** with the SDCC-MDF extension. Check the compiler log for the selected board and the large memory model. Keep artifacts for the two targets separate. Both use the same output name.

| PCB | Value of `defines` | Trunk |
| --- | --- | --- |
| Sirivision S25G1109FP V1.3 | `["SIRIVISIONMUX"]` | Port 9 |
| Xiaomi MD09HT V30 | `["XIAOMIMUX"]` | Port 6 |

The project name `manbo-mux` is independent of the target. The default is **Sirivision**. If your local IntelliSense profile uses a different board or memory model, align it with the compiler flags in the project file.

## Check the build log and map

| Setting | Value in the archived project |
| --- | --- |
| Target and memory | `generic-8051`, `--model-large`, `--iram-size 256`, `--xram-size 49151` |
| Code and optimization | `--code-size 65534`, `--opt-code-size` |
| Linker | `-Wl-bHOME=0x00000`, `-Wl-bBANK1=0x14000`, `-Wl-r` |
| Source directories | `src`, `hal`, `init` |
| Output directory and basename | `build/`, `firmware` |

- Check that the assembler included [crtbank.asm](../src/crtbank.asm) and resolved the two bank helpers in HOME. The local symbols are `__sdcc_banked_call` and `__sdcc_banked_ret`. The [SDCC 4.7 release notes](https://sourceforge.net/p/sdcc/wiki/SDCC%204.7.0%20Release/) describe a change to the helper names and an additional jump helper. Check the generated calls and the map before changing toolchains.
- Confirm [the startup hook](../src/pre_main_hook.c) binds `__XPAGE` to SFR `0x92` and `_PSBANK` to `0x96`. SFR `0xA0` is the ASIC command register on this target.
- Inspect [stp.c](../init/stp.c) in the map. Its pragmas spell `bank1` in lowercase while the other banked modules and the linker use `BANK1`. Confirm placement with the chosen linker.
- Record the SDCC build number, extension version, board macro and link map alongside hardware results. RTLPlayground documents [toolchain issues in its own build](https://github.com/RTLPlayground/firmware#readme).

## Board startup

[SMI setup](../init/smi.c) waits 250 ms after enabling MDC. On both boards, [main](../src/main.c) clears the VLAN table before [switch initialization](../init/switch.c). On Sirivision it also waits for 50 CPU wakeups, nominally about 250 ms.

- **Xiaomi** uses SDS0 for the trunk on port 6 and leaves port 5 disabled. Startup clears the full `REG_PIN_MUX_2` word.
- **Sirivision** uses SDS0 for four RTL8224 copper ports and SDS1 for the trunk on port 9. [GPIO setup](../hal/gpio.c) changes only bits 3 and 2 of that pin-mux word. The [RTL8224 ID check](../init/phy.c) precedes the external mode read. Shared SerDes setup has already accessed logical PHY0 at that point.

## Image preparation is separate

The archived project has no post-build hooks. Preparing a bootable image involves mapping the linked banks into flash, supplying the required CRC and filling the remaining space for the specific flash device. The exact packaging commands and validated recovery procedure are missing from this source baseline.

**Do not flash an unverified output.** The upload command in the project file invokes a programmer write. A successful compile or raw conversion of IHX to binary does not establish correct bank layout, CRC or flash size. Preserve a verified backup from the exact board and a working recovery path before replacing its contents.

## Host-only checks

Run `python3 tests/run.py` from the project root with GCC on the path. Set `CC` to a compatible compiler executable if needed. The runner writes temporary host executables outside the firmware build tree. It does not access a programmer or a board.

The [policy test](../tests/policy_test.c) seeds in-memory registers and stale VLAN entries, accepts register writes immediately, and checks expected values derived separately for each panel map. It calls selected initialization routines directly. It does not run `main()`, model the switch pipeline or simulate the 8051. Host integer widths, banking and timing differ from the target.

[Back to ManboMux](../README.md)
