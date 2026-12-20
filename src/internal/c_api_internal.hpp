#pragma once

// Helpers shared by the C API translation units.

#include "cyberpower/ups.h"
#include "cyberpower/ups.hpp"

#include <string>
#include <utility>

namespace cyberpower::capi {

// malloc-backed copy of `text` (freed by the matching cp_*_free). May return nullptr.
char* dup_cstr(const std::string& text);

// Releases dynamically allocated strings in `status` (message, raw, firmware_version).
void free_status_strings(cp_status* status);

// Fills `out` from `status`; frees any prior strings in `out`. Release with cp_ups_status_free.
void fill_status(cp_status* out, const cyberpower::Status& status);

struct Session {
  cyberpower::Ups ups;
  explicit Session(cyberpower::Ups opened) : ups(std::move(opened)) {}
};

inline Session* as_session(cp_ups* ups) { return reinterpret_cast<Session*>(ups); }

}  // namespace cyberpower::capi