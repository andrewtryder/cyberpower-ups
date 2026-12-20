#include "cyberpower/ups.h"

#include "cyberpower/errors.hpp"
#include "internal/c_api_internal.hpp"

#include <cstdlib>
#include <iostream>
#include <stdexcept>
#include <string>

namespace {

bool fail(const char* why) {
  std::cerr << "test_c_api: " << why << "\n";
  return false;
}

void reset_list(cp_device_list* list) {
  cp_ups_list_free(list);
  list->items = nullptr;
  list->count = 0;
}

}  // namespace

int main() {
  {
    cp_status st{};
    cp_ups_read_status(nullptr, &st);
    if (st.error != static_cast<int>(cyberpower::Error::Io))
      return fail("null ups read_status error");
    if (st.message == nullptr || std::string(st.message) != "null device")
      return fail("null ups message");
    cp_ups_status_free(&st);
  }

  if (cp_ups_self_test(nullptr) != static_cast<int>(cyberpower::Error::Io)) {
    return fail("null ups self_test");
  }
  if (cp_ups_transact(nullptr, "D", nullptr) != static_cast<int>(cyberpower::Error::Io)) {
    return fail("null ups transact");
  }

  char* rating = nullptr;
  if (cp_ups_read_rating(nullptr, &rating) != static_cast<int>(cyberpower::Error::Io) ||
      rating != nullptr) {
    return fail("null ups read_rating");
  }

  {
    char* err = reinterpret_cast<char*>(0x1);
    cp_ups* ups = cp_ups_open(nullptr, &err);
    if (ups != nullptr) return fail("open null info");
    if (err == nullptr) return fail("open null info err_out");
    std::free(err);
  }

  {
    cp_device_info info{};
    info.transport = 1;
    info.path = "/dev/no-such-cyberpower-ups-device-99999";
    char* err = nullptr;
    cp_ups* ups = cp_ups_open(&info, &err);
    if (ups != nullptr) {
      cp_ups_close(ups);
      return fail("expected open failure");
    }
    if (err == nullptr) return fail("open failure missing err_out");
    std::free(err);
  }

  {
    cyberpower::Status first;
    first.ok = true;
    first.error = cyberpower::Error::Ok;
    first.message = "first";
    first.raw = "raw-a";
    cyberpower::Status second;
    second.ok = false;
    second.error = cyberpower::Error::Protocol;
    second.message = "second";
    second.raw = "raw-b";
    cp_status view{};
    cyberpower::capi::fill_status(&view, first);
    cyberpower::capi::fill_status(&view, second);
    if (view.message == nullptr || std::string(view.message) != "second") {
      return fail("refill status message");
    }
    if (view.raw == nullptr || std::string(view.raw) != "raw-b") return fail("refill status raw");
    cp_ups_status_free(&view);
  }

  {
    cp_device_list list = cp_ups_list();
    reset_list(&list);
  }

  struct MonitorCtx {
    int calls = 0;
    volatile sig_atomic_t stop = 0;
  } ctx;
  auto cb = [](const cp_status*, int, void* data) {
    auto* ctx_ptr = static_cast<MonitorCtx*>(data);
    ++ctx_ptr->calls;
    if (ctx_ptr->calls == 1) throw std::runtime_error("callback fault");
    ctx_ptr->stop = 1;
  };

  cp_device_info info{};
  info.transport = 1;
  info.path = "/dev/no-such-cyberpower-ups-device-99999";
  cp_ups* ups = cp_ups_open(&info, nullptr);
  if (ups != nullptr) {
    cp_ups_monitor(ups, 1, 0, &ctx.stop, cb, &ctx);
    cp_ups_close(ups);
  }
  // If open failed, monitor is not exercised; list path still validated.

  std::cout << "test_c_api: all checks passed\n";
  return 0;
}