//
// Created by 23530 on 2026/11/26.
//

module;

#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <expected>
#include <format>
#include <memory>
#include <source_location>
#include <string>
#include <string_view>
#include <utility>

export module log;

import base;

export namespace utility {

enum class log_level : std::uint8_t {
  debug,
  info,
  warning,
  error,
  fatal,
  off,
};

enum class log_errc : std::uint8_t {
  queue_full,
  fatal_in_progress,  // 已有 fatal 在收尾，这条记录被拒绝
  target_open_failed,
  write_failed,
  flush_failed,
};

[[nodiscard]] std::string_view to_string(log_level level);
[[nodiscard]] std::string_view to_string(log_errc error);

// 一个输出目标。写入由日志线程驱动，本身是线程安全的。
class log_appender final {
public:
  ~log_appender();

  log_appender(const log_appender&) = delete;
  log_appender& operator=(const log_appender&) = delete;
  log_appender(log_appender&&) = delete;
  log_appender& operator=(log_appender&&) = delete;

  void set_level(log_level level) noexcept;
  [[nodiscard]] log_level get_level() const noexcept;

  // 低层接口：写一条已经格式化好的记录，返回是否成功
  [[nodiscard]] bool write(std::string_view record);
  [[nodiscard]] std::expected<void, log_errc> flush();
  [[nodiscard]] std::expected<void, log_errc> sync();

  [[nodiscard]] static std::shared_ptr<log_appender> make_stdout();
  [[nodiscard]] static std::shared_ptr<log_appender> make_file(std::string file_name);

private:
  struct impl;
  explicit log_appender(std::unique_ptr<impl> state) noexcept;
  std::unique_ptr<impl> m_impl;
};

using log_appender_ptr = std::shared_ptr<log_appender>;

// 全局输出目标：记录会同时写进本线程的 target 和这里注册的每个 appender
void add_appender(log_appender_ptr appender);
void remove_appender(const log_appender_ptr& appender);
void clear_appenders();
[[nodiscard]] std::size_t appender_count();

// 格式串：%d 日期时间、%u 毫秒、%p 级别、%t 线程 id、%F fiber id、
// %n 线程名、%f 文件名、%l 行号、%c 函数名、%m 消息、%T 制表符、%N 换行、%% 百分号
void set_pattern(std::string_view pattern);
[[nodiscard]] std::string get_pattern();

std::expected<void, log_errc> set_local_target(std::string_view new_target);
std::expected<void, log_errc> flush();
std::expected<void, log_errc> sync();
void set_global_level(log_level level);
[[nodiscard]] log_level get_global_level();
[[nodiscard]] bool is_enabled(log_level level);
[[nodiscard]] std::size_t dropped_count();
[[nodiscard]] std::size_t write_error_count();

}

namespace utility::detail {

[[nodiscard]] bool should_log(log_level level) noexcept;

// 入队前的容量预检，避免为了一条注定被丢掉的日志白做一次格式化
[[nodiscard]] bool has_queue_room() noexcept;

[[nodiscard]] std::expected<void, log_errc> queue_full_error() noexcept;

std::expected<void, log_errc> submit_message(
  log_level level,
  std::string&& message,
  std::source_location location);

// 等队列里所有记录落盘后 abort，供 log_fatal 使用
[[noreturn]] void abort_after_drain() noexcept;

template <typename... arg_types>
std::expected<void, log_errc> submit_log(
  log_level level,
  std::source_location location,
  std::format_string<arg_types...> message,
  arg_types&&... args) {
  if (!should_log(level)) {
    return {};
  }
  if (!has_queue_room()) {
    return queue_full_error();
  }

  return submit_message(
      level, std::format(message, std::forward<arg_types>(args)...), location);
}

} // namespace utility::detail

export namespace utility {

template <typename... arg_types>
std::expected<void, log_errc> log_debug(
  [[maybe_unused]] std::source_location location,
  [[maybe_unused]] std::format_string<arg_types...> message,
  [[maybe_unused]] arg_types&&... args) {
  if constexpr (debug_enabled) {
    return detail::submit_log(log_level::debug, location, message, std::forward<arg_types>(args)...);
  }
  return {}; // NOLINT
}

template <typename... arg_types>
std::expected<void, log_errc> log_info(
  std::source_location location,
  std::format_string<arg_types...> message,
  arg_types&&... args) {
  return detail::submit_log(log_level::info, location, message, std::forward<arg_types>(args)...);
}

template <typename... arg_types>
std::expected<void, log_errc> log_warning(
  std::source_location location,
  std::format_string<arg_types...> message,
  arg_types&&... args) {
  return detail::submit_log(log_level::warning, location, message, std::forward<arg_types>(args)...);
}

template <typename... arg_types>
std::expected<void, log_errc> log_error(
  std::source_location location,
  std::format_string<arg_types...> message,
  arg_types&&... args) {
  return detail::submit_log(log_level::error, location, message, std::forward<arg_types>(args)...);
}

// fatal 不再返回：记录入队后阻塞到队列排空，然后 abort。
// 调用方不需要、也不应该再继续执行。
template <typename... arg_types>
[[noreturn]] void log_fatal(
  std::source_location location,
  std::format_string<arg_types...> message,
  arg_types&&... args) {
  std::string text = std::format(message, std::forward<arg_types>(args)...);
  const auto result = detail::submit_message(log_level::fatal, std::string(text), location);
  if (!result) {
    // 队列里已经有另一条 fatal 在收尾，这条直接落 stderr，别静默丢掉
    std::fwrite(text.data(), 1, text.size(), stderr);
    std::fputc('\n', stderr);
    std::fflush(stderr);
  }
  detail::abort_after_drain();
}

} // namespace utility
