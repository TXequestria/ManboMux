# ManboMux

**One cable carries the WAN to the router and brings the LAN back.**

ManboMux is experimental 8051 firmware for two RTL837x switches. It gives each front-panel port a fixed job and carries two independent Ethernet networks over one tagged SFP+ link.

**v0.1.2-rc3** is a source release candidate based on the [v0.1.1 hardware tests](CHANGELOG.md#hardware-tests). The firmware incorporates code from [RTLPlayground/firmware](https://github.com/RTLPlayground/firmware) and [RuijieNetworksCommunity/rtl837x-gsw-driver](https://github.com/RuijieNetworksCommunity/rtl837x-gsw-driver). See [LICENSE](LICENSE) for the GPLv2 text and [NOTICE.md](NOTICE.md) for upstream terms and open questions. This archive contains no flash image.

## Why build it?

The new OpenWrt router was too big for the wiring cabinet. The ISP modem and the home cabling had to stay there, with the router in another room. There is only one link between them, yet the router needs a WAN connection to the modem and a separate LAN connection back to the rooms.

Two VLAN-aware switches solve the cabling problem. ManboMux makes the port assignments part of the firmware. An Ethernet frame can take an authorized path, be dropped, or affect ordinary MAC learning. It should never give its sender permission to change the wiring policy. There is no management account, web UI, command service or management VLAN on the wire. Even the person who wrote the firmware gets no privileged network path.

**Advanced silicon. Minimal authority. Deliberately dumb.**

## Wiring

![Sirivision port 9 connects to Xiaomi port 6. LAN uses VLAN 114 and WAN uses VLAN 514.](docs/topology.svg)

The diagram shows one possible placement. Read **front-panel numbers** from the enclosure. The internal MAC indices in source code use a different numbering scheme.

| Supported board | LAN access · VID 114 | WAN access · VID 514 | Tagged SFP+ trunk | Disabled |
| --- | --- | --- | --- | --- |
| [Sirivision SR-S25G2109F](include/hardware/sirivision_mux.h) · S25G1109FP V1.3 · RTL8373 + RTL8224 | 2–8 | 1 | 9 · MAC8 / SDS1 | None |
| [Xiaomi SW-106T-A](include/hardware/xiaomi_mux.h) · MD09HT V30 · RTL8372N | 1–2 | 3–4 | 6 · MAC3 / SDS0 | 5 |

1. Connect the modem to Sirivision **1** and room clients to **2–8**.
2. Join Sirivision **9** to Xiaomi **6** with the optical link. Keep both ends under your control. A device on this trunk can send traffic into either domain.
3. Connect one Xiaomi LAN port, for example **1**, to the router's LAN interface. Connect one Xiaomi WAN port, for example **3**, to the router's WAN interface. Leave **5** unused.

The router handles routing, firewalling and any PPPoE session. Both Xiaomi WAN sockets share the same outside network. Keep ordinary clients off those sockets. Avoid cabling loops. The firmware sets fixed forwarding states and runs no spanning tree protocol.

## What happens to a frame?

| Ingress | Intended admission | Eligible egress |
| --- | --- | --- |
| LAN access | Untagged or one priority C-tag with VID 0, assigned PVID 114 | Other LAN access ports untagged, trunk tagged 114 |
| WAN access | Untagged or one priority C-tag with VID 0, assigned PVID 514 | Other WAN access ports untagged, trunk tagged 514 |
| Trunk | One C-tag with VID 114 or 514 | Matching access ports, untagged |
| Disabled slot or CPU MAC9 | No service access | No service membership |

The trunk has no native VLAN. **1919** is an ordinary VID deliberately left without members. It supplies a fallback PVID for the trunk, unused slots and the CPU. Access ports reject nonzero C-tag VIDs under the policy, even when the VID equals the port's PVID.

For example, a frame from the modem arrives on Sirivision port 1. Its PVID selects 514. The frame crosses the trunk tagged 514 and can leave Xiaomi port 3 untagged toward the router. If the router forwards the packet to a LAN client, it sends a new Ethernet frame over the separate 114 path. The two switches never need to route IP packets.

## How it works

- [Startup](src/main.c) requests empty isolation rows before bringing up links. It clears ordinary VLAN entries, configures the board, installs the two VLANs and their port rules, then enables ACL lookup before opening the authorized rows.
- [Ingress ACL](hal/acl.c) uses four allow rules, a catch-all drop and a drop-on-miss setting. It checks ingress MAC, parsed tag presence and VID. PCP and DEI do not select a domain.
- [VLAN policy](include/vlan_policy.h) requires the member sets to overlap only at the trunk and to cover exactly the active ports. [VLAN setup](init/vlan.c) enables membership checks, independent learning and egress tag handling.
- [Port isolation](init/l2.c) caps destinations per ingress MAC. A trunk row covers both access groups, so VLAN membership must narrow that row for each tagged frame. The [register guide](docs/registers.md) works through the masks.
- [SFP polling](init/sfp.c) handles module changes on the trunk. Sirivision keeps SDS0 dedicated to its four external copper PHYs, even when the SFP+ on SDS1 is removed. The ASIC continues forwarding under the installed policy while the CPU sleeps.

### Limits of the evidence

The maintainer reported bidirectional same-domain forwarding, blocked cross-domain traffic in both directions and successful access filtering on the tested v0.1.1 paths. The home setup also completed PPPoE dialing and obtained a LAN address. Supported board profiles do not imply support for every PCB revision, optical module or copper transceiver.

Fail-closed startup is a design goal. Software reaches the isolation registers after C runtime initialization and writes them one row at a time. It does not verify every write by reading it back. Reset intervals, retained ASIC state, uncommon tag stacks, reserved VID 4095 and overlapping control-frame classifications need further wire-level testing. The ACL sees the ASIC's parsed fields. Those fields alone cannot prove how many tags were on the wire.

### Isolation checks

On an isolated bench, verify same-domain delivery in both directions and capture the trunk tags and the opposite domain at the same time. Silence on a forbidden port is inconclusive if the expected receiver also saw no traffic. Repeat during startup and SFP reinsertion, with both VLANs active. Record the ingress port, tag and actual egress ports for each case.

## Build and check

[Build notes](docs/build.md) cover the SDCC-MDF project, banked code and image preparation. The supplied [project configuration](sdcc-project.json) selects **SIRIVISIONMUX**. For Xiaomi, replace it with **XIAOMIMUX** and perform a clean build. Define exactly one board everywhere.

For a quick check with Python 3 and host GCC, run this from the repository root.

```sh
python3 tests/run.py
```

The test compiles the policy routines against an in-memory register stub for each board. It also syntax-checks the firmware C files with SDCC extensions stubbed out. It cannot verify a target image, electrical timing or frames on the wire.

## Release and credits

- [Release history](CHANGELOG.md) · [Hardware tests](CHANGELOG.md#hardware-tests) · [Board startup](docs/build.md#board-startup) · [Isolation checks](#isolation-checks)
- [Register sources](ACKNOWLEDGEMENTS.md#register-sources) · [SerDes patch tables](ACKNOWLEDGEMENTS.md#serdes-patch-tables) · [Upstream notices](NOTICE.md) · [GPLv2](LICENSE)

Created and tested on hardware by **TX Equestria**. See the [acknowledgements](ACKNOWLEDGEMENTS.md) for contributors and [AI assistance](ACKNOWLEDGEMENTS.md#ai-assistance).
