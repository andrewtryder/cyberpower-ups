# Changelog

## [0.9.0](https://github.com/andrewtryder/cyberpower-ups/compare/v0.8.0...v0.9.0) (2026-12-20)

### Highlights

- Architecture and safety remediation ([#11](https://github.com/andrewtryder/cyberpower-ups/pull/11)): C ABI exception containment, golden protocol fixtures, offline test split, macOS HID modularization, shared POSIX serial transport, CMake/`pkg-config` packaging and CI hardening. Public `cp_*` signatures and C struct layouts are unchanged.

### Bug Fixes

* **c-api:** contain exceptions and clarify status string ownership ([1e7cc40](https://github.com/andrewtryder/cyberpower-ups/commit/1e7cc4043642e183314c818cadf21cff03335d9f))
* **ci:** correct multi-config relocation test and formatting ([092fa1b](https://github.com/andrewtryder/cyberpower-ups/commit/092fa1bb4bd3686fea66d574070e0f8e0c9b33c6))
* **ci:** pass pkg-config path into relocation test on Windows ([7ae9dc6](https://github.com/andrewtryder/cyberpower-ups/commit/7ae9dc6289e9fad5cd02a92e8ee73ef7413e5c23))
* **ci:** verify pkg-config executable before registering relocation test ([1f7c59e](https://github.com/andrewtryder/cyberpower-ups/commit/1f7c59e02ff5a32cc8fae52252edf03c6e14cbce))

## [0.8.0](https://github.com/andrewtryder/cyberpower-ups/compare/v0.7.0...v0.8.0) (2026-11-11)


### Features

* **linux:** add native HID and serial transports ([40fa241](https://github.com/andrewtryder/cyberpower-ups/commit/40fa241dfd9635c2bb2df184cebd608e708a8bf4))


### Bug Fixes

* **linux:** harden HID and serial transports ([#3](https://github.com/andrewtryder/cyberpower-ups/issues/3)) ([b146faf](https://github.com/andrewtryder/cyberpower-ups/commit/b146faf438f8bbf8166df944122e63407934305a))

## [0.7.0](https://github.com/andrewtryder/cyberpower-ups/releases/tag/v0.7.0) (2026-09-28)

### Highlights
- Safer macOS serial discovery: generic USB-serial devices are no longer probed by default, preventing `cpups` from sending status commands to unrelated hardware. Set `CPUPS_INCLUDE_GENERIC_SERIAL=1` only to explicitly include generic ports.
- Safer C monitoring semantics: ordinary `volatile int` is no longer presented as thread synchronization. Use `cp_ups_monitor_with_stop_token()` for thread-safe stopping, or the signal-only `sig_atomic_t` monitor variant when stopping from a signal handler.
- Improved robustness across v2e parsing, HID compatibility mapping, nonblocking serial writes, hardware-setting validation, buzzer error propagation, and installed-package linking.

## [0.6.0](https://github.com/andrewtryder/cyberpower-ups/releases/tag/v0.6.0) (2026-09-28)

### Highlights
- HID Mapping Fixes: Fixed a regression in HID macOS mapping. Feature elements are now correctly allowed for status reads, and legacy usages for battery and runtime are prioritized over newer dummy usages on CP1500PFCLCDa.
- Extended Fields & Config Writes: Exposes configuration writes on vendor page 0xFF86, including voltage sensitivity, shutdown delay, and restore delay.
- Firmware String: Removed the fallback that blindly copied the USB iProduct string into the firmware version field.

## [0.5.0](https://github.com/andrewtryder/cyberpower-ups/releases/tag/v0.5.0) (2026-09-28)

### Highlights
- Native HID controls, Makefile convenience targets, and clearer docs for Apple Silicon.
- HID alarm / self-test for models like CP1500PFCLCDa (PID `0x0601`): Feature reports alarm `0x0C` values 1/2/3 and test `0x14` values 1/2/3 via `IOHIDDeviceSetValue` (SetReport fallback). `cpups --buzzer`, `--test`, `--cancel-test`, `--mute` / `--enable-alarm` / `--disable-alarm` work on HID; serial text path unchanged.
- Makefile wrapper around CMake (`make`, `make test`, `make run`, `make monitor`, `make install`, `make clean` / `distclean`).
- Docs: why the project exists (native arm64-capable C++17 stack with no proprietary dylib).
