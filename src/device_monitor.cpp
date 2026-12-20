#include "cyberpower/ups.hpp"

#include "internal/transport.hpp"

#include <chrono>
#include <optional>
#include <thread>

namespace cyberpower {
namespace {

void interruptible_sleep(std::chrono::milliseconds duration, std::atomic<bool>& stop_flag) {
  auto remaining = duration;
  constexpr auto kSlice = std::chrono::milliseconds(50);
  while (remaining.count() > 0 && !stop_flag.load(std::memory_order_relaxed)) {
    const auto step = remaining < kSlice ? remaining : kSlice;
    std::this_thread::sleep_for(step);
    remaining -= step;
  }
}

}  // namespace

void Ups::monitor(MonitorOptions options,
                  const std::function<void(const Status&)>& callback,
                  std::atomic<bool>& stop_flag) {
  if (!callback) return;
  if (options.interval < std::chrono::milliseconds(0)) {
    options.interval = std::chrono::milliseconds(0);
  }

  std::optional<Status> previous;
  while (!stop_flag.load(std::memory_order_relaxed)) {
    Status current = read_status();
    const bool first = !previous.has_value();
    const bool changed = first || status_changed(*previous, current);
    if (!options.only_on_change || changed) {
      callback(current);
    }
    previous = std::move(current);
    interruptible_sleep(options.interval, stop_flag);
  }
}

}  // namespace cyberpower