# Protocol & Reverse-Engineering Notes

Technical detail recovered from PowerPanel Personal’s native driver (`libppbedrvc.dylib`). This document is for contributors and anyone digging into the wire format. For build instructions and the public API, see [README.md](README.md).

**Why reverse-engineer it:** that dylib is an **x86_64-only** binary. On Apple Silicon Macs, PowerPanel’s native path requires Rosetta (or is unavailable as a clean arm64 stack). This project recovers the protocol so a native C++ library can talk to the UPS over HID/serial without linking the proprietary driver. Independent work; not affiliated with Cyber Power Systems.

---

## Confidence Legend

Every recovered constant in the headers is tagged:

| Tag | Meaning |
| --- | --- |
| **High** | Immediate evidence (cstring, cross-reference, or straight-line disassembly) |
| **Medium** | Layout is High; the English name is inferred |
| **Low** | Partial evidence |
| **Speculative** | Plausible, but not confirmed |

---

## What the Original Driver Is

`libppbedrvc.dylib` is the JNI native half of PowerPanel Personal. The shipping binary examined here is **x86_64** (not a universal / arm64 slice).

It exports:

```text
Java_com_cyberpowersystems_ppbe_agent_core_converse_DriverTransaction_{start,stop,request}
```

and links against IOKit, CoreFoundation, and libstdc++.

Interesting C++ namespaces recovered from the binary:

| Namespace | Key classes |
| --- | --- |
| `cyberpower::ppbe::driver` | `Driver`, `Service`, `ProxyManager`, `Transaction` |
| `cyberpower::device::macosx` | `DeviceManagerImp`, `HidDeviceImp`, `SerialDeviceImp` |
| `cyberpower::hid::macosx` | `HidOperatorImp` |
| `cyberpower::rs232::macosx` | `SerialCommImp` |
| `cyberpower::ups::protocol` | `v1`, `v2e`, `v3`, `titan`, `modbus` |
| `cyberpower::ups::complete` | `HidUps`, `V1Ups`, `V2eUps`, `V3Ups`, `TitanUps` |

Event names found as strings (High confidence):

`IpcEventReceive`, `FeedbackConverseEvent`, `AppInitEvent`, `SynchronizeEvent`, `TrivialNumberedEvent`, `StopQueueEvent`, `TimerEvent`, `ReceiveConverseEvent`.

This library does **not** recreate the in-process event bus.

---

## Text Protocol (v1 / v2e / titan)

Commands are ASCII and terminated with CR (`0x0D`). `v2e::Responser::Delimiter()` and `titan::Responser::Delimiter()` both `return 0x0D` (High). v2e `ExactLength()` returns `-1` (variable).

### Serial settings

`SerialCommImp::Initialize` programs the port and then calls `cfsetispeed` / `cfsetospeed` with **2400** (High). `SetBaudrate` also accepts 1200, 4800, and 9600.

Default termios image:

| Field | Value | Meaning |
| --- | --- | --- |
| `c_iflag` | `5` | `IGNBRK \| IGNPAR` |
| `c_oflag` | `0` | — |
| `c_lflag` | `0` | raw |
| `c_cflag` | `0x8B00` | `CLOCAL \| CREAD \| CS8` — 8N1 |
| `VMIN` | `0` | — |

### Commands recovered from constructor string references (High)

| Command | Literal | Used by |
| --- | --- | --- |
| Status | `D\r` | v1 and v2e `StatusRequester` |
| Rating | `F\r` | v1 `FormularRequester`, titan `RatingInformationRequester` |
| Toggle buzzer | `B\r` | v1 `ToggleBuzzerRequester` |
| Quick battery test | `T\r` | v2e and titan |
| Cancel battery / self-test | `CT\r` | v1, v2e, titan |
| Calibrate | `TL\r` | v2e and titan |
| Cancel schedule | `C\r` | v2e and titan |
| Turn off/on fragment | `CS\r` | v1 `TurnOffOnRequester` |
| Indicator test | `TI\r` | v2e |
| Buzzer test | `TB\r` | v2e |
| Bypass current | `DN\r` | v2e |
| Bypass frequency | `DG\r` | v2e |
| Input frequency | `DF\r` | v2e |
| Bypass voltage | `DY\r` | v2e |
| Input voltage | `DI\r` | v2e |
| Titan status | `Q4\r` | titan `StatusRequester` |
| Titan model | `MD\r` | titan |
| Titan info | `I\r` | titan |
| Titan parameters | `QP\r` | titan |
| Titan fault | `QF\r` | titan |

Fragments, not complete commands (High that the literal is referenced, Low for the rest of the grammar): `CS:`, `RP`, `WI`, `C57:`.

### Status response (`D`)

`StatusResponser::operator()` requires length ≥ 3, a leading `#`, and a trailing CR (High). The body is repeating `<Tag><number>` tokens. The number charset is `.k0123456789`, or `.k0123456789abcdef` when the responser was constructed in hex mode (High).

`TurnToNumber` multiplies by **1000** (`0x3E8`). A trailing `k` multiplies by 1000 again (High). Tags `C` and `R` then compute `(scaled * 60) / 1000`, which is minutes converted to seconds if the field is in minutes. The arithmetic is High; the word “minutes” is Medium.

Switch cases recovered from the jump table (letter and stored offset are High; the name is Medium):

| Tag | Object offset | Stored as | Medium name |
| --- | --- | --- | --- |
| `I` | `0x40` | nominal × 1000 | input voltage |
| `O` | `0x44` | nominal × 1000 | output voltage |
| `Y` | `0x48` | nominal × 1000 | (unnamed) |
| `L` | `0x4c` | nominal × 1000 | load percent |
| `B` | `0x50` | nominal × 1000 | battery percent |
| `V` | `0x54` | nominal × 1000 | (unnamed) |
| `T` | `0x58` | nominal × 1000 | temperature |
| `F` | `0x5c` | nominal × 1000 | frequency |
| `H` | `0x60` | nominal × 1000 | battery voltage |
| `G` | `0x64` | nominal × 1000 | (unnamed) |
| `R` | `0x68` | seconds | runtime |
| `C` | `0x6c` | seconds | second time field |
| `Q` | `0x70` | nominal × 1000 | (unnamed) |
| `J` | `0x74` | nominal × 1000 | (unnamed) |
| `E` | `0x78` | nominal × 1000 | (unnamed) |
| `N` | `0x7c` | nominal × 1000 | (unnamed) |
| `P` | special | two-part / bitset parse | status bits |
| `W` | — | tail passed to `OutletStateResponser` | outlet state |

`P` and several bit masks inside the parser were not fully named. Unknown tags are kept on `Status::frame.fields`.

Empty input stores error `0xC8` (200, `RESP_ERR_EMPTY`). A bad frame stores `0xC9` (201, `RESP_ERR_FORMAT_ESSENTIAL`). Later paths store `0xD1` (209) and `0xD3` (211). Those four immediates fix the `RESP_ERR_*` enum at base 200 (High). The `UPS_ERR_*` names are High; their numeric base is Medium (cstring order, starting at 0).

---

## v3 Binary Protocol

`Crc8::Calc` is CRC-8, polynomial `0xD5`, init 0, no reflection (High). This is the same polynomial as CRC-8/DVB-S2.

`VerifyPacket` (High):

- length at least 3
- `(first_byte & 0x3F) == length - 2`
- bit 7 of the first byte must be clear
- bit 6 is a “last chunk” flag (`SendRequest` does `shl 6` of that flag)
- the last byte is the checksum

Handshake bytes: `0x40` / `0xC0`. `CheckHandShake` returns status 2 (`NO_HANDSHAKE`) otherwise (High). `WriteHandShake` writes that one byte. A short write stores status 5 (`WRITE_FAIL`).

---

## HID

USB vendor id **0x0764** (High). The enumerator builds matching dictionaries for product ids **0x0005**, **0x0501**, and **0x0601** (High). `UsageMapping::Initialize` branches on product id **0x051D** and maps a long table of HID elements (High). This library matches the whole vendor so the other model branches are still visible.

Usages used for the status snapshot (page/usage High; English names from the USB HID Usage Tables, Medium):

> [!IMPORTANT]
> The numbers below are HID **usage IDs** — they are **not** HID report IDs. Report IDs are assigned by the report descriptor and must be read at runtime via `IOHIDElementGetReportID`. Do not hardcode report IDs for any page other than PID 0x0601 (where the descriptor values are confirmed).

### Power Device page (0x84)

| Page | Usage | Name | Confidence |
| --- | --- | --- | --- |
| `0x84` | `0x30` | Voltage (parent collection: `0x1A` input, `0x1C` output, `0x12` battery) | High |
| `0x84` | `0x32` | Frequency | High |
| `0x84` | `0x35` | PercentLoad (older firmware alias) | High |
| `0x84` | `0x65` | PercentLoad (**RE-confirmed** from `UsageMapping::Initialize`) | High |
| `0x84` | `0x36` | Temperature (older firmware; superseded by `0x85/0x67`) | High |
| `0x84` | `0xFD` | ACPresent (**RE-confirmed** in `Initialize @ 0x972A1`) | High |
| `0x84` | `0xFE` | FirmwareVersion / iProduct string | High |

### Battery System page (0x85) — RE-confirmed primary usages

| Page | Usage | Name | Confidence |
| --- | --- | --- | --- |
| `0x85` | `0x2C` | RemainingCapacity (**RE-confirmed**; preferred over `0x66`) | High |
| `0x85` | `0x8B` | RunTimeToEmpty (**RE-confirmed**; preferred over `0x68`) | High |
| `0x85` | `0x8C` | CycleCount | High |
| `0x85` | `0x8D` | FullChargeCapacity | High |
| `0x85` | `0x8E` | DesignCapacity | High |
| `0x85` | `0x67` | Temperature (Battery System; overwrites `0x84/0x36`) | High |
| `0x85` | `0x4B` | NeedReplacement (Standard USB-IF HID Power Device 1.12 usage) | High |
| `0x85` | `0x29` | RemainingCapacityLimit (percent / capacity threshold) | High |
| `0x85` | `0x2B` | AtRate (instantaneous current rate) | High |
| `0x85` | `0x68` | Charging (**RE-confirmed**) | High |
| `0x85` | `0x66` | Discharging (**RE-confirmed**) | High |

> [!NOTE]
> **Battery Replacement Disambiguation (0x4B vs 0x29 / 0x2B)**:
> In the USB-IF HID Power Device 1.12 specification:
> - `0x85/0x4B` is `NeedReplacement` (a 1-bit boolean flag indicating battery replacement is required).
> - `0x85/0x29` is `RemainingCapacityLimit` (a percentage threshold integer, e.g. 10% or 20%).
> - `0x85/0x2B` is `AtRate`.
> On hardware such as the CP1500PFCLCDa, Feature Report `0x07` byte 4 contains `20` (the low-capacity limit threshold), not a boolean replacement fault. Neither `0x29` nor `0x2B` should ever be interpreted as `NeedReplacement`.
> This library maps `0x85/0x4B` to `need_replacement` when boolean flags are parsed. Report `0x07` on CP1500PFCLCDa is decoded directly as capacity and cycle count, leaving `need_replacement` absent unless a verified `0x4B` indicator is present.

### Usage → `Status` mapping precedence (`map_element`)

Elements are processed in descriptor order; **later** mappings can overwrite scalar fields in `apply_readings()` when multiple usages contribute to the same `Status` member.

| Field | Preferred usage | Legacy / alternate | Notes |
| --- | --- | --- | --- |
| `battery_percent` | `0x85/0x2C` | `0x85/0x66` when `logical_max > 1` | Legacy percent only if `0x2C` absent |
| `runtime_seconds` | `0x85/0x8B` | `0x85/0x68` when `logical_max > 1` | Legacy numeric runtime |
| `temperature_c` | `0x85/0x67` (non-capacity range) | `0x84/0x36` | `0x67` may be legacy full capacity by descriptor range |
| `load_percent` | `0x84/0x65` | `0x84/0x35` | Second `0x65` ignored if load already set |
| `need_replacement` | `0x85/0x4B` flag only | — | `0x29` / `0x2B` are not replacement faults |

### macOS control writes (characterization)

`IOHIDDeviceSetValue` is attempted first when a matching element exists. On failure (or missing element with a known CP1500 report id fallback), the transport issues a **2-byte** Feature report: `{report_id, static_cast<uint8_t>(value)}`. Vendor delay setters therefore silently truncate values outside `0…255` until descriptor-backed writes are verified.

### Linux hidraw Feature Reports (CP1500PFCLCDa Profile)

On Linux via `hidraw`, reading status without a full descriptor parser uses validated Feature report transfers matching the verified CP1500PFCLCDa (VID `0x0764`, PID `0x0601`) layout:

| Report ID | Size | Fields Decoded |
| --- | --- | --- |
| `0x0B` | 2 bytes | Input AC Present flag (byte 1, bit 0), Charging (bit 1), Discharging (bit 2) |
| `0x08` | 4 bytes | Battery remaining % (byte 1), Runtime to empty (16-bit LE, bytes 2..3, seconds) |
| `0x0F` | 3 bytes | Input AC voltage (16-bit LE, 1 V units) |
| `0x12` | 3 bytes | Output AC voltage (16-bit LE, 1 V units) |
| `0x13` | 2 bytes | Output load % (byte 1) |
| `0x0A` | 3 bytes | Battery pack voltage (16-bit LE, 0.1 V units) |
| `0x07` | 7 bytes | Battery info (field semantics partly unresolved; **current decoder** uses byte index 3 for cycle count — see fixtures/hid/cp1500pfclcda/report_07_online.json) |
| `0x02` | 2 bytes | Sensitivity level (byte 1: 1=High, 2=Medium, 3=Low) |

All feature report reads on Linux validate that the returned report ID matches the request and the byte length meets or exceeds the required payload size. Unsupported device models return `Error::NotSupported`.

> [!NOTE]
> **Linux device identity:** Enumeration records VID/PID in `DeviceInfo`, and `open_hid()` opens the stored `hidraw` path. A future hardening change should re-validate `HIDIOCGRAWINFO` on the opened descriptor before issuing Feature reads or writes. Until that is implemented and physically verified, callers must reopen after reconnect and must not reuse stale paths.

### Battery System page (0x85) — older / alternative usages (kept for firmware compat)

| Page | Usage | Name | Confidence |
| --- | --- | --- | --- |
| `0x85` | `0x66` | RemainingCapacity (older firmware; preferred only if `> 1`) | Medium |
| `0x85` | `0x67` | FullChargeCapacity (older firmware alternate slot) | Medium |
| `0x85` | `0x68` | RunTimeToEmpty (older firmware alternate slot) | Medium |
| `0x85` | `0x44`, `0xD1` | Charging (alternate / `0xFF01`) | Medium |
| `0x85` | `0x45`, `0xD2` | Discharging (alternate / `0xFF01`) | Medium |
| `0x85` / `0xFF01` | `0xD0` | ACPresent (alternate) | Medium |

### Vendor page 0xFF86 — configuration usages (High page/usage)

This page is mapped heavily in `UsageMapping::Initialize`. The semantic names are derived from `HidUps::Sleep`, `SetupVoltageSensitivity`, and the surrounding data flows (Medium English names).

**Report IDs for 0xFF86 usages must be read from the device descriptor at runtime.** The library uses `find_control_element` → `IOHIDElementGetReportID` and does not fall back to hardcoded IDs for this page.

| Page | Usage | Access | Name | Units | Confidence |
| --- | --- | --- | --- | --- | --- |
| `0xFF86` | `0x61` | Read | VoltageSensitivity | 1/2/3 | High usage; Medium encoding |
| `0xFF86` | `0x72` | Write | SetVoltageSensitivity | 1/2/3 | High usage; Medium encoding |
| `0xFF86` | `0x16` | Read/Write | ShutdownDelay | seconds | High |
| `0xFF86` | `0x52` | Read/Write | RestoreDelay | seconds | High |

Sensitivity value encoding (Medium — inferred from 3-value alarm pattern):

| Value | Meaning |
| --- | --- |
| `1` | High sensitivity (tighter input transfer window) |
| `2` | Medium |
| `3` | Low sensitivity |

### Firmware version

`HID 0x84/0xFE` is intended to map to the firmware string on some models. However, on CP1500PFCLCDa, it surfaces as a standard USB string index that resolves to the USB iProduct string descriptor, which is simply the product name (e.g. `CP1500PFCLCDa`) and not the true firmware version (`CR01802CBH11`). Therefore, this library avoids blindly copying the product name into the firmware version field unless it matches a true firmware version pattern.

### HID controls (alarm / test)

Controls are **not** serial text commands. `HidUps` writes Power Device usages via `IOHIDDeviceSetValue` / `SetValueMultiple` (High: driver call sites). Report IDs come from the report descriptor element, not from hardcoded blobs.

| Control | Page | Usage | Confidence |
| --- | --- | --- | --- |
| Audible Alarm Control | `0x84` | `0x5A` | High |
| Test | `0x84` | `0x58` | High |

Values (High for 1..3 from `HidUps` / capability mapping; English names Medium):

| Action | Value |
| --- | --- |
| Disable alarm | 1 |
| Enable alarm | 2 |
| Mute alarm | 3 |
| Quick self-test | 1 |
| Deep / battery test | 2 |
| Cancel / abort test | 3 |

On **CP1500PFCLCDa** (VID `0x0764`, PID `0x0601`) the live report descriptor maps Feature reports (High):

| Action | Report type | Report ID | Value |
| --- | --- | --- | --- |
| Disable / Enable / Mute alarm | Feature | `0x0C` | 1 / 2 / 3 |
| Quick / Deep / Abort test | Feature | `0x14` | 1 / 2 / 3 |

This library prefers `IOHIDDeviceSetValue` with the resolved element’s report ID, and falls back to `IOHIDDeviceSetReport` Feature `[report_id][value]` (using the PID `0x0601` IDs only when the element is missing). Serial-only commands (`TI`, `TB`, named `TL`) stay `NotSupported` on HID; `calibrate()` maps to Test(2) as the closest HID equivalent (Medium).

The macOS backend opens the device with `IOHIDDeviceOpen`, registers an input-report callback so the element cache fills, and reads elements with `IOHIDDeviceGetValue` plus `IOHIDValueGetScaledValue`. If PowerPanel Personal already has the device seized, open fails.

---

## Models

Comparison strings found in the binary include:

`CPS1000EI`, `CPS2000EI`, `CPS600E`, `CPS1000E`, `CPS1500PIE`, `CPS3500PIE`, `CPS5000PIE`, `CPS7500PIE`, `CPS1500PRO`, `CPS3500PRO`, `CPS5000PRO`, `CPS7500PRO`, plus a longer OR / PR / OL / PP list.

Model-specific code in the original driver picks among v1, v2e, v3, titan, and HID usage tables. This library currently speaks **v2e `D`** on serial and **standard HID usages** on USB.

---

## Serial Port Names

Serial nodes the driver names explicitly include `cu.wchusbserial`. The CLI also lists `cu.usbserial`, `cu.usbmodem`, and `cu.SLAB` (Low; not spelled in the binary).

`src/platform/windows/transport_stub.cpp` compiles the same protocol against an empty enumerator. It does not open a handle.
