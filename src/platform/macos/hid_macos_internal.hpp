#pragma once

#include "internal/hid_mapping.hpp"

#include "cyberpower/ups.hpp"

#include <IOKit/hid/IOHIDManager.h>

#include <array>
#include <optional>
#include <string>
#include <vector>

namespace cyberpower::platform {

std::string cf_string(CFTypeRef value);
int cf_int(CFTypeRef value);
bool read_physical(IOHIDDeviceRef device, IOHIDElementRef element, double& out);
HidElement to_hid_element(IOHIDElementRef element);
IOHIDElementRef find_control_element(IOHIDDeviceRef device, uint32_t page, uint32_t usage);

IOHIDManagerRef make_manager(std::string& error);
void destroy_manager(IOHIDManagerRef manager);
std::vector<IOHIDDeviceRef> matched_devices(IOHIDManagerRef manager);
DeviceInfo info_from(IOHIDDeviceRef device);

// Characterized macOS Feature-report fallback when SetValue fails: 2 bytes,
// second byte is static_cast<uint8_t>(value) (truncates delays > 255).
std::array<uint8_t, 2> macos_feature_fallback_payload(uint8_t report_id, int value);

Error macos_write_control(IOHIDDeviceRef device, IOHIDElementRef element, uint32_t usage, int value,
                          std::optional<uint8_t> fallback_report_id);
Error macos_write_vendor_control(IOHIDDeviceRef device, uint32_t usage, int value);

}  // namespace cyberpower::platform