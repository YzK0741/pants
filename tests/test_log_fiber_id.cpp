#include <cstdio>
#include <memory>
#include <source_location>
#include <string>

import fiber;
import utility;

namespace {

int failures = 0;

void check(bool condition, const char* message) {
  if (!condition) {
    std::printf("FAIL: %s\n", message);
    ++failures;
  }
}

[[nodiscard]] std::string read_file(const char* path) {
  std::FILE* file = std::fopen(path, "rb");
  if (file == nullptr) {
    return {};
  }
  std::fseek(file, 0, SEEK_END);
  const long size = std::ftell(file);
  std::fseek(file, 0, SEEK_SET);
  std::string content(static_cast<std::size_t>(size), '\0');
  const std::size_t read = std::fread(content.data(), 1, content.size(), file);
  std::fclose(file);
  return read == content.size() ? content : std::string{};
}

} // namespace

int main() {
  constexpr const char* path = "log_fiber_id.log";
  std::remove(path);

  check(utility::set_local_target(path).has_value(), "set_local_target failed");
  utility::set_pattern("[%p][%t:%F] %m%N");

  auto task = std::make_shared<pants::fiber>([] {
    (void)utility::log_info(std::source_location::current(), "inside fiber");
  });
  const auto fiber_id = task->id();
  while (task->get_state() != pants::fiber::state::terminated) {
    (void)task->resume();
  }
  check(utility::flush().has_value(), "flush failed");

  const std::string content = read_file(path);
  check(content.find("inside fiber") != std::string::npos, "fiber log should be written");
  check(content.find(":" + std::to_string(fiber_id) + "]") != std::string::npos,
        "log line should carry the current fiber id");
  check(content.find(":0]") == std::string::npos, "fiber id should not be 0 inside a fiber");

  if (failures != 0) {
    std::printf("%d check(s) failed\n", failures);
    return 1;
  }
  std::puts("log_fiber_id ok");
  return 0;
}
