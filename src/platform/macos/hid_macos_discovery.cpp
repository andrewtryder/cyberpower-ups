#include "hid_macos_internal.hpp"

#include "cf_handle.hpp"

#include "cyberpower/protocol.hpp"

#include <CoreFoundation/CoreFoundation.h>
#include <IOKit/hid/IOHIDManager.h>

#include <memory>
#include <vector>

namespace cyberpower::platform {

IOHIDManagerRef make_manager(std::string& error) {
  IOHIDManagerRef manager = IOHIDManagerCreate(kCFAllocatorDefault, kIOHIDOptionsTypeNone);
  if (manager == nullptr) {
    error = "IOHIDManagerCreate failed";
    return nullptr;
  }
  int vendor = protocol::kVendorId;
  CfHandle<CFNumberRef> vendor_num(CFNumberCreate(kCFAllocatorDefault, kCFNumberIntType, &vendor));
  CFMutableDictionaryRef match = CFDictionaryCreateMutable(
      kCFAllocatorDefault, 0, &kCFTypeDictionaryKeyCallBacks, &kCFTypeDictionaryValueCallBacks);
  CFDictionarySetValue(match, CFSTR(kIOHIDVendorIDKey), vendor_num.get());
  IOHIDManagerSetDeviceMatching(manager, match);
  CFRelease(match);
  IOHIDManagerScheduleWithRunLoop(manager, CFRunLoopGetCurrent(), kCFRunLoopDefaultMode);
  if (IOHIDManagerOpen(manager, kIOHIDOptionsTypeNone) != kIOReturnSuccess) {
    IOHIDManagerUnscheduleFromRunLoop(manager, CFRunLoopGetCurrent(), kCFRunLoopDefaultMode);
    CFRelease(manager);
    error = "IOHIDManagerOpen failed";
    return nullptr;
  }
  CFRunLoopRunInMode(kCFRunLoopDefaultMode, 0.05, false);
  return manager;
}

void destroy_manager(IOHIDManagerRef manager) {
  IOHIDManagerUnscheduleFromRunLoop(manager, CFRunLoopGetCurrent(), kCFRunLoopDefaultMode);
  IOHIDManagerClose(manager, kIOHIDOptionsTypeNone);
  CFRelease(manager);
}

std::vector<IOHIDDeviceRef> matched_devices(IOHIDManagerRef manager) {
  std::vector<IOHIDDeviceRef> out;
  CFSetRef devices = IOHIDManagerCopyDevices(manager);
  if (devices == nullptr) return out;
  std::vector<const void*> items(static_cast<std::size_t>(CFSetGetCount(devices)));
  CFSetGetValues(devices, items.data());
  for (const void* item : items) {
    out.push_back(static_cast<IOHIDDeviceRef>(const_cast<void*>(item)));
  }
  CFRelease(devices);
  return out;
}

DeviceInfo info_from(IOHIDDeviceRef device) {
  DeviceInfo info;
  info.transport = TransportKind::Hid;
  info.vendor_id =
      static_cast<uint16_t>(cf_int(IOHIDDeviceGetProperty(device, CFSTR(kIOHIDVendorIDKey))));
  info.product_id =
      static_cast<uint16_t>(cf_int(IOHIDDeviceGetProperty(device, CFSTR(kIOHIDProductIDKey))));
  info.location_id = cf_int(IOHIDDeviceGetProperty(device, CFSTR(kIOHIDLocationIDKey)));
  info.product = cf_string(IOHIDDeviceGetProperty(device, CFSTR(kIOHIDProductKey)));
  info.serial_number = cf_string(IOHIDDeviceGetProperty(device, CFSTR(kIOHIDSerialNumberKey)));
  info.path = "hid:" + std::to_string(info.vendor_id) + ":" + std::to_string(info.product_id) +
              ":" + std::to_string(info.location_id);
  return info;
}

std::vector<DeviceInfo> list_hid() {
  std::string error;
  IOHIDManagerRef manager = make_manager(error);
  if (manager == nullptr) return {};
  std::vector<DeviceInfo> found;
  for (IOHIDDeviceRef device : matched_devices(manager)) found.push_back(info_from(device));
  destroy_manager(manager);
  return found;
}

}  // namespace cyberpower::platform