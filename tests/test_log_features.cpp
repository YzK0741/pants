#include <cstdio>
#include <source_location>
#include <string>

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
  constexpr const char* path = "log_features.log";
  constexpr const char* extra = "log_features_extra.log";
  constexpr const char* quiet = "log_features_quiet.log";
  std::remove(path);
  std::remove(extra);
  std::remove(quiet);

  check(utility::set_local_target(path).has_value(), "set_local_target failed");

  // ---- pattern ----
  utility::set_pattern("%p|%t|%m%N");
  check(utility::get_pattern() == "%p|%t|%m%N", "pattern should round-trip");
  (void)utility::log_warning(std::source_location::current(), "pattern test");
  check(utility::flush().has_value(), "flush failed");

  const std::string patterned = read_file(path);
  check(!patterned.empty(), "pattern log is empty");
  check(patterned.rfind("WARNING|", 0) == 0, "pattern should start with the level");
  check(patterned.find("pattern test") != std::string::npos, "pattern should contain the message");

  // ---- appender ----
  auto file_appender = utility::log_appender::make_file(extra);
  check(file_appender.get() != nullptr, "make_file_appender should succeed");
  check(utility::appender_count() == 0, "no appender before add");

  utility::add_appender(file_appender);
  check(utility::appender_count() == 1, "appender should be registered");

  (void)utility::log_error(std::source_location::current(), "appender test");
  check(utility::flush().has_value(), "flush with appender failed");
  check(read_file(extra).find("appender test") != std::string::npos,
        "appender should receive the record");

  // appender 级过滤：低于 appender 级别的记录不写
  file_appender->set_level(utility::log_level::error);
  (void)utility::log_info(std::source_location::current(), "below appender level");
  (void)utility::flush();
  check(read_file(extra).find("below appender level") == std::string::npos,
        "appender level should filter lower records");
  check(file_appender->get_level() == utility::log_level::error, "appender level round-trip");

  utility::remove_appender(file_appender);
  check(utility::appender_count() == 0, "appender should be removable");

  // ---- OFF ----
  utility::set_global_level(utility::log_level::off);
  check(!utility::is_enabled(utility::log_level::error), "off should disable error");
  check(utility::is_enabled(utility::log_level::fatal), "fatal should stay enabled");

  check(utility::set_local_target(quiet).has_value(), "set_local_target quiet failed");
  (void)utility::log_error(std::source_location::current(), "should be filtered");
  (void)utility::flush();
  check(read_file(quiet).empty(), "off should filter every level");

  utility::set_global_level(utility::log_level::debug);
  utility::set_pattern("[%d.%u][%p][%t:%F][%f:%l %c] %m%N");

  // ---- sync ----
  (void)utility::log_info(std::source_location::current(), "sync test");
  check(utility::sync().has_value(), "sync failed");

  if (failures != 0) {
    std::printf("%d check(s) failed\n", failures);
    return 1;
  }
  std::puts("log_features ok");
  return 0;
}
