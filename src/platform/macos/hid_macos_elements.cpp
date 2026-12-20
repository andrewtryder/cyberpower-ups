#include "hid_macos_internal.hpp"

#include <CoreFoundation/CoreFoundation.h>
#include <IOKit/hid/IOHIDManager.h>

namespace cyberpower::platform {

std::string cf_string(CFTypeRef value) {
  if (value == nullptr || CFGetTypeID(value) != CFStringGetTypeID()) return {};
  char buf[512];
  if (!CFStringGetCString(static_cast<CFStringRef>(value), buf, sizeof buf,
                          kCFStringEncodingUTF8)) {
    return {};
  }
  return buf;
}

int cf_int(CFTypeRef value) {
  if (value == nullptr || CFGetTypeID(value) != CFNumberGetTypeID()) return 0;
  int out = 0;
  CFNumberGetValue(static_cast<CFNumberRef>(value), kCFNumberIntType, &out);
  return out;
}

bool read_physical(IOHIDDeviceRef device, IOHIDElementRef element, double& out) {
  IOHIDValueRef value = nullptr;
  if (IOHIDDeviceGetValue(device, element, &value) != kIOReturnSuccess || value == nullptr)
    return false;
  out = IOHIDValueGetScaledValue(value, kIOHIDValueScaleTypePhysical);
  const CFIndex logical = IOHIDValueGetIntegerValue(value);
  if (out == 0.0 && logical != 0) out = static_cast<double>(logical);
  return true;
}

HidElement to_hid_element(IOHIDElementRef element) {
  HidElement desc;
  desc.page = IOHIDElementGetUsagePage(element);
  desc.usage = IOHIDElementGetUsage(element);
  const IOHIDElementType type = IOHIDElementGetType(element);
  if (type == kIOHIDElementTypeInput_Misc || type == kIOHIDElementTypeInput_Button ||
      type == kIOHIDElementTypeInput_Axis || type == kIOHIDElementTypeInput_ScanCodes) {
    desc.type = HidElementType::Input;
  } else if (type == kIOHIDElementTypeFeature) {
    desc.type = HidElementType::Feature;
  } else if (type == kIOHIDElementTypeOutput) {
    desc.type = HidElementType::Output;
  } else {
    desc.type = HidElementType::Other;
  }
  desc.logical_min = static_cast<int>(IOHIDElementGetLogicalMin(element));
  desc.logical_max = static_cast<int>(IOHIDElementGetLogicalMax(element));
  desc.report_id = IOHIDElementGetReportID(element);
  for (IOHIDElementRef parent = IOHIDElementGetParent(element); parent != nullptr;
       parent = IOHIDElementGetParent(parent)) {
    desc.ancestors.emplace_back(IOHIDElementGetUsagePage(parent), IOHIDElementGetUsage(parent));
  }
  return desc;
}

IOHIDElementRef find_control_element(IOHIDDeviceRef device, uint32_t page, uint32_t usage) {
  CFArrayRef elements = IOHIDDeviceCopyMatchingElements(device, nullptr, kIOHIDOptionsTypeNone);
  if (elements == nullptr) return nullptr;

  IOHIDElementRef best = nullptr;
  IOHIDElementType best_type = kIOHIDElementTypeInput_Misc;
  const CFIndex count = CFArrayGetCount(elements);
  for (CFIndex i = 0; i < count; ++i) {
    auto* element =
        static_cast<IOHIDElementRef>(const_cast<void*>(CFArrayGetValueAtIndex(elements, i)));
    if (IOHIDElementGetUsagePage(element) != page || IOHIDElementGetUsage(element) != usage)
      continue;
    const IOHIDElementType type = IOHIDElementGetType(element);
    if (type != kIOHIDElementTypeFeature && type != kIOHIDElementTypeOutput) continue;
    if (best == nullptr ||
        (type == kIOHIDElementTypeFeature && best_type != kIOHIDElementTypeFeature)) {
      best = element;
      best_type = type;
    }
  }
  if (best != nullptr) CFRetain(best);
  CFRelease(elements);
  return best;
}

}  // namespace cyberpower::platform