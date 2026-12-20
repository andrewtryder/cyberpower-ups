#include "hid_macos_internal.hpp"

#include "cyberpower/protocol.hpp"
#include "internal/transport.hpp"

#include <cstdio>

namespace cyberpower::platform {

std::array<uint8_t, 2> macos_feature_fallback_payload(uint8_t report_id, int value) {
  return {report_id, static_cast<uint8_t>(value)};
}

Error macos_write_control(IOHIDDeviceRef device, IOHIDElementRef element, uint32_t usage, int value,
                          std::optional<uint8_t> fallback_report_id) {
  if (device == nullptr) return Error::Io;

  if (element != nullptr) {
    IOHIDValueRef hid_value =
        IOHIDValueCreateWithIntegerValue(kCFAllocatorDefault, element, 0, value);
    if (hid_value == nullptr) return Error::Io;
    const IOReturn set_rc = IOHIDDeviceSetValue(device, element, hid_value);
    CFRelease(hid_value);
    if (set_rc == kIOReturnSuccess) {
      if (raw_dump_sink() != nullptr) {
        char line[96];
        std::snprintf(line, sizeof line, "hid setvalue usage=0x%04x value=%d report_id=%u", usage,
                      value, static_cast<unsigned>(IOHIDElementGetReportID(element)));
        dump_raw_line(line);
      }
      return Error::Ok;
    }
  }

  uint8_t report_id = 0;
  if (element != nullptr) {
    report_id = static_cast<uint8_t>(IOHIDElementGetReportID(element));
  } else if (fallback_report_id.has_value()) {
    report_id = *fallback_report_id;
  } else {
    return Error::NotSupported;
  }

  const auto payload = macos_feature_fallback_payload(report_id, value);
  const IOReturn report_rc = IOHIDDeviceSetReport(device, kIOHIDReportTypeFeature, report_id,
                                                  payload.data(), payload.size());
  if (raw_dump_sink() != nullptr) {
    char line[128];
    std::snprintf(line, sizeof line,
                  "hid setreport feature id=0x%02x usage=0x%04x value=%d rc=0x%x", report_id, usage,
                  value, static_cast<unsigned>(report_rc));
    dump_raw_line(line);
  }
  return report_rc == kIOReturnSuccess ? Error::Ok : Error::Io;
}

Error macos_write_vendor_control(IOHIDDeviceRef device, uint32_t usage, int value) {
  IOHIDElementRef elem = find_control_element(device, protocol::kPageVendorFf86, usage);
  const Error rc = macos_write_control(device, elem, usage, value, std::nullopt);
  if (elem != nullptr) CFRelease(elem);
  return rc;
}

}  // namespace cyberpower::platform