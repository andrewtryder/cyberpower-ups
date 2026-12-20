#include "internal/transport.hpp"
#include "internal/serial_discovery.hpp"
#include "internal/serial_posix.hpp"
#include "internal/serial_transport_posix.hpp"
#include "internal/unique_fd.hpp"

#include "cyberpower/protocol.hpp"

#include <dirent.h>
#include <errno.h>
#include <fcntl.h>
#include <string.h>
#include <termios.h>
#include <unistd.h>

#include <cstdlib>
#include <memory>
#include <string>
#include <vector>

namespace cyberpower::platform {
namespace {

class LinuxSerialTransport : public Transport {
 public:
  LinuxSerialTransport(int fd, DeviceInfo info) : fd_(fd), info_(std::move(info)) {}

  ~LinuxSerialTransport() override { fd_.reset(); }

  const DeviceInfo& info() const override { return info_; }

  Status read_status() override {
    Status status;
    status.transport = TransportKind::Serial;
    std::string response;
    status.error = transact(protocol::cmd::kStatus, response);
    status.raw = response;
    if (status.error != Error::Ok) {
      status.ok = false;
      status.message = error_message(status.error);
      return status;
    }
    status.frame = protocol::parse_v2e_status(response, false);
    status.error = status.frame.error;
    status.ok = status.frame.ok;
    if (!status.ok) {
      status.message = error_message(status.error);
      return status;
    }
    apply_serial_status_fields(status);
    return status;
  }

  Error transact(const std::string& command, std::string& response) override {
    return transact_serial_line(fd_.get(), command, response);
  }

 private:
  UniqueFd fd_;
  DeviceInfo info_;
};

}  // namespace

std::vector<DeviceInfo> list_serial() {
  std::vector<DeviceInfo> found;
  DIR* dir = ::opendir("/dev");
  if (dir == nullptr) return found;

  const char* generic_setting = std::getenv("CPUPS_INCLUDE_GENERIC_SERIAL");
  const bool include_generic = generic_setting != nullptr && std::string(generic_setting) == "1";

  while (dirent* ent = ::readdir(dir)) {
    const std::string name = ent->d_name;
    if (!serial_port_name_is_candidate(name, include_generic)) continue;
    DeviceInfo info;
    info.transport = TransportKind::Serial;
    info.path = std::string("/dev/") + name;
    info.product = name;
    found.push_back(std::move(info));
  }
  ::closedir(dir);
  return found;
}

std::unique_ptr<Transport> open_serial(const DeviceInfo& info, std::string& error) {
  UniqueFd fd(::open(info.path.c_str(), O_RDWR | O_NOCTTY | O_NONBLOCK));
  if (fd.get() < 0) {
    error = std::string("open failed: ") + strerror(errno);
    return nullptr;
  }
  termios tio{};
  if (tcgetattr(fd.get(), &tio) != 0) {
    error = "tcgetattr failed";
    return nullptr;
  }
  if (!configure_posix_termios(tio, protocol::kDefaultBaud, error)) {
    return nullptr;
  }
  if (tcsetattr(fd.get(), TCSANOW, &tio) != 0) {
    error = "tcsetattr failed";
    return nullptr;
  }
  tcflush(fd.get(), TCIOFLUSH);
  return std::make_unique<LinuxSerialTransport>(fd.release(), info);
}

}  // namespace cyberpower::platform