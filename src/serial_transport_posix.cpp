#include "internal/serial_transport_posix.hpp"
#include "internal/serial_write.hpp"
#include "internal/transport.hpp"

#include "cyberpower/protocol.hpp"

#include <errno.h>
#include <poll.h>
#include <unistd.h>
#include <cstdio>

namespace cyberpower::platform {

std::string escape_serial_for_dump(const std::string& text) {
  std::string out;
  out.reserve(text.size());
  for (unsigned char c : text) {
    if (c == '\r') {
      out += "\\r";
    } else if (c == '\n') {
      out += "\\n";
    } else if (c >= 0x20 && c < 0x7f) {
      out.push_back(static_cast<char>(c));
    } else {
      char buf[8];
      std::snprintf(buf, sizeof buf, "\\x%02x", c);
      out += buf;
    }
  }
  return out;
}

Error transact_serial_line(int fd, const std::string& command, std::string& response,
                           int timeout_ms) {
  std::string wire = command;
  if (wire.empty() || wire.back() != protocol::kFrameDelimiter) {
    wire.push_back(protocol::kFrameDelimiter);
  }
  dump_raw_line(std::string("serial tx ") + escape_serial_for_dump(wire));
  const Error write_error = write_all_nonblocking(fd, wire.data(), wire.size(), 1500);
  if (write_error != Error::Ok) return write_error;

  response.clear();
  int waited = 0;
  while (waited < timeout_ms) {
    pollfd pfd{};
    pfd.fd = fd;
    pfd.events = POLLIN;
    const int pr = ::poll(&pfd, 1, 100);
    waited += 100;
    if (pr < 0) {
      if (errno == EINTR) continue;
      return Error::Io;
    }
    if (pr == 0) continue;
    char buf[256];
    const ssize_t n = ::read(fd, buf, sizeof buf);
    if (n < 0) {
      if (errno == EAGAIN || errno == EINTR) continue;
      return Error::Io;
    }
    if (n == 0) continue;
    response.append(buf, buf + n);
    const auto cut = response.find(protocol::kFrameDelimiter);
    if (cut != std::string::npos) {
      response.resize(cut + 1);
      dump_raw_line(std::string("serial rx ") + escape_serial_for_dump(response));
      return Error::Ok;
    }
  }
  if (!response.empty()) {
    dump_raw_line(std::string("serial rx (incomplete) ") + escape_serial_for_dump(response));
  }
  return response.empty() ? Error::RespEmpty : Error::Timeout;
}

void apply_serial_status_fields(cyberpower::Status& status) {
  auto apply_field = [&](char tag, std::optional<double>& dest) {
    const auto it = status.frame.fields.find(tag);
    if (it == status.frame.fields.end()) return;
    dest = protocol::nominal_from_stored(tag, it->second.stored);
  };
  apply_field('B', status.battery_percent);
  apply_field('I', status.input_voltage_v);
  apply_field('O', status.output_voltage_v);
  apply_field('L', status.load_percent);
  apply_field('F', status.frequency_hz);
  apply_field('T', status.temperature_c);
  apply_field('H', status.battery_voltage_v);
  apply_field('R', status.runtime_seconds);
}

}  // namespace cyberpower::platform