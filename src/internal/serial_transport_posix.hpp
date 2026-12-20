#pragma once

#include "cyberpower/ups.hpp"

#include <string>

namespace cyberpower::platform {

std::string escape_serial_for_dump(const std::string& text);

Error transact_serial_line(int fd, const std::string& command, std::string& response,
                           int timeout_ms = 1500);

void apply_serial_status_fields(cyberpower::Status& status);

}  // namespace cyberpower::platform