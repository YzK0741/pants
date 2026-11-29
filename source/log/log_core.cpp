//
// Created by 23530 on 2026/11/26.
//

module;

#include <algorithm>
#include <atomic>
#include <charconv>
#include <chrono>
#include <condition_variable>
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <expected>
#include <memory>
#include <mutex>
#include <queue>
#include <source_location>
#include <string>
#include <string_view>
#include <thread>
#include <utility>
#include <vector>

#include <unistd.h>

module log;

import base;
import utility.clock;

namespace utility {
namespace detail {

[[nodiscard]] constexpr std::string_view file_basename(std::string_view path) noexcept {
  const auto separator = path.find_last_of("/\\");
  return separator == std::string_view::npos ? path : path.substr(separator + 1);
}

[[nodiscard]] constexpr std::string_view to_string_view(log_level level) noexcept {
  switch (level) {
    case log_level::debug:
      return "DEBUG";
    case log_level::info:
      return "INFO";
    case log_level::warning:
      return "WARNING";
    case log_level::error:
      return "ERROR";
    case log_level::fatal:
      return "FATAL";
    case log_level::off:
      return "OFF";
  }
  return "UNKNOWN";
}

struct log_record {
  std::string message;
  std::shared_ptr<const std::string> name;
  log_level level{log_level::info};
  std::source_location location{};
  std::chrono::system_clock::time_point timestamp{};
  std::uint64_t thread_id{0};
  std::uint64_t fiber_id{0};
};

// 把 pattern 解析成字段序列；解析只发生在 set_pattern 时。
class formatter final {
public:
  enum class field : std::uint8_t {
    literal,
    datetime,
    milliseconds,
    level,
    thread,
    fiber,
    name,
    file,
    line,
    function,
    message,
    tab,
    newline,
  };

  struct token {
    field kind;
    std::string text;
  };

  [[nodiscard]] bool parse(std::string_view pattern) {
    tokens.clear();
    std::string literal;

    for (std::size_t index = 0; index < pattern.size(); ++index) {
      const char current = pattern[index];
      if (current != '%' || index + 1 >= pattern.size()) {
        literal.push_back(current);
        continue;
      }

      const char spec = pattern[++index];
      if (spec == '%') {
        literal.push_back('%');
        continue;
      }

      const field kind = field_of(spec);
      if (kind == field::literal) {
        literal.push_back('%');
        literal.push_back(spec);
        continue;
      }

      if (!literal.empty()) {
        tokens.push_back(token{field::literal, std::move(literal)});
        literal.clear();
      }
      tokens.push_back(token{kind, std::string{}});
    }

    if (!literal.empty()) {
      tokens.push_back(token{field::literal, std::move(literal)});
    }
    return true;
  }

  void format(const log_record& record, std::string& output) const {
    for (const token& item : tokens) {
      switch (item.kind) {
        case field::literal:
          output.append(item.text);
          break;
        case field::datetime:
          output.append(utility::seconds_text(record.timestamp));
          break;
        case field::milliseconds:
          append_milliseconds(record.timestamp, output);
          break;
        case field::level:
          output.append(to_string_view(record.level));
          break;
        case field::thread:
          append_uint(record.thread_id, output);
          break;
        case field::fiber:
          append_uint(record.fiber_id, output);
          break;
        case field::name:
          if (record.name != nullptr) {
            output.append(*record.name);
          }
          break;
        case field::file:
          output.append(file_basename(record.location.file_name()));
          break;
        case field::line:
          append_uint(record.location.line(), output);
          break;
        case field::function:
          output.append(record.location.function_name());
          break;
        case field::message:
          output.append(record.message);
          break;
        case field::tab:
          output.push_back('\t');
          break;
        case field::newline:
          output.push_back('\n');
          break;
      }
    }
  }

private:
  [[nodiscard]] static field field_of(char spec) noexcept {
    switch (spec) {
      case 'd':
        return field::datetime;
      case 'u':
        return field::milliseconds;
      case 'p':
        return field::level;
      case 't':
        return field::thread;
      case 'F':
        return field::fiber;
      case 'n':
        return field::name;
      case 'f':
        return field::file;
      case 'l':
        return field::line;
      case 'c':
        return field::function;
      case 'm':
        return field::message;
      case 'T':
        return field::tab;
      case 'N':
        return field::newline;
      default:
        return field::literal;
    }
  }

  static void append_uint(std::uint64_t value, std::string& output) {
    char buffer[24];
    const auto result = std::to_chars(buffer, buffer + sizeof(buffer), value);
    output.append(buffer, result.ptr);
  }

  static void append_milliseconds(std::chrono::system_clock::time_point timestamp, std::string& output) {
    const auto whole = std::chrono::time_point_cast<std::chrono::seconds>(timestamp);
    const auto milliseconds = static_cast<int>(
      std::chrono::duration_cast<std::chrono::milliseconds>(timestamp - whole).count());
    char digits[3] = {
      static_cast<char>('0' + (milliseconds / 100) % 10),
      static_cast<char>('0' + (milliseconds / 10) % 10),
      static_cast<char>('0' + milliseconds % 10),
    };
    output.append(digits, 3);
  }

  std::vector<token> tokens;
};

} // namespace detail

struct log_appender::impl {
  impl(std::FILE* file, bool owned) noexcept
    : file(file)
    , owned(owned)
  {
  }

  ~impl() {
    if (file != nullptr && owned) {
      std::fflush(file);
      std::fclose(file);
    }
  }

  std::mutex mutex;
  std::FILE* file{nullptr};
  bool owned{false};
  std::atomic<log_level> level{log_level::debug};
};

namespace detail {

class log_writer final {
public:
  static log_writer& instance() {
    static auto* writer = new log_writer;
    return *writer;
  }

  [[nodiscard]] bool should_log(log_level level) const noexcept {
    if (level == log_level::fatal) {
      return true;
    }
    const log_level minimum = min_level.load(std::memory_order_relaxed);
    if (minimum == log_level::off) {
      return false;
    }
    return static_cast<std::uint8_t>(level) >= static_cast<std::uint8_t>(minimum);
  }

  void set_level(log_level level) noexcept {
    min_level.store(level, std::memory_order_relaxed);
  }

  [[nodiscard]] log_level get_level() const noexcept {
    return min_level.load(std::memory_order_relaxed);
  }

  [[nodiscard]] std::size_t dropped_count() const noexcept {
    return dropped.load(std::memory_order_relaxed);
  }

  [[nodiscard]] std::size_t write_errors() const noexcept {
    return write_error_total.load(std::memory_order_relaxed);
  }

  [[nodiscard]] bool has_room() const noexcept {
    return queued.load(std::memory_order_relaxed) < log_queue_capacity;
  }

  void note_dropped() noexcept {
    dropped.fetch_add(1, std::memory_order_relaxed);
  }

  std::expected<void, log_errc> submit(std::FILE* target, log_record record) {
    {
      const std::lock_guard guard(queue_mutex);
      if (fatal_pending) {
        return std::unexpected(log_errc::fatal_in_progress);
      }

      if (!should_log(record.level)) {
        return {};
      }

      const bool fatal = record.level == log_level::fatal;
      if (!fatal && log_queue.size() >= log_queue_capacity) {
        dropped.fetch_add(1, std::memory_order_relaxed);
        return std::unexpected(log_errc::queue_full);
      }

      log_queue.emplace(target, std::move(record));
      queued.fetch_add(1, std::memory_order_relaxed);
      if (fatal) {
        fatal_pending = true;
      }
    }
    cv.notify_one();
    return {};
  }

  void drain() {
    std::unique_lock lock(queue_mutex);
    idle_cv.wait(lock, [this] { return log_queue.empty() && !writing; });
  }

  void set_pattern(std::string_view pattern) {
    const std::lock_guard guard(pattern_mutex);
    pattern_text.assign(pattern);
    (void)current.parse(pattern);
  }

  [[nodiscard]] std::string get_pattern() const {
    const std::lock_guard guard(pattern_mutex);
    return pattern_text;
  }

  [[nodiscard]] formatter snapshot_formatter() const {
    const std::lock_guard guard(pattern_mutex);
    return current;
  }

  void add_appender(log_appender_ptr appender) {
    if (appender == nullptr) {
      return;
    }
    const std::lock_guard guard(appender_mutex);
    if (std::find(appenders.begin(), appenders.end(), appender) == appenders.end()) {
      appenders.push_back(std::move(appender));
    }
  }

  void remove_appender(const log_appender_ptr& appender) {
    const std::lock_guard guard(appender_mutex);
    std::erase(appenders, appender);
  }

  void clear_appenders() {
    const std::lock_guard guard(appender_mutex);
    appenders.clear();
  }

  [[nodiscard]] std::size_t appender_count() const {
    const std::lock_guard guard(appender_mutex);
    return appenders.size();
  }

  [[nodiscard]] std::vector<log_appender_ptr> snapshot_appenders() const {
    const std::lock_guard guard(appender_mutex);
    return appenders;
  }

private:
  log_writer() {
    (void)current.parse(default_pattern);
    log_thread = std::thread([this] { work(); });
    log_thread.detach();
  }

  static constexpr std::string_view default_pattern = "[%d.%u][%p][%t:%F][%f:%l %c] %m%N";

  void work() {
    std::vector<log_appender_ptr> active_appenders;
    formatter active_formatter;
    std::string line;

    for (;;) {
      {
        std::unique_lock lock(queue_mutex);
        cv.wait(lock, [this] { return !log_queue.empty(); });
        batch.swap(log_queue);
        queued.store(0, std::memory_order_relaxed);
        writing = true;
      }

      active_formatter = snapshot_formatter();
      active_appenders = snapshot_appenders();

      while (!batch.empty()) {
        const auto& item = batch.front();
        line.clear();
        active_formatter.format(item.second, line);

        write_target(item.first, line);
        for (const log_appender_ptr& appender : active_appenders) {
          if (appender == nullptr) {
            continue;
          }
          if (static_cast<std::uint8_t>(item.second.level) < static_cast<std::uint8_t>(appender->get_level())) {
            continue;
          }
          if (!appender->write(line)) {
            write_error_total.fetch_add(1, std::memory_order_relaxed);
          }
        }
        batch.pop();
      }

      const bool abort_now = [this] {
        const std::lock_guard guard(queue_mutex);
        writing = false;
        return fatal_pending && log_queue.empty();
      }();
      idle_cv.notify_all();

      if (abort_now) {
        std::fflush(nullptr);
        std::abort();
      }
    }
  }

  void write_target(std::FILE* target, std::string_view line) {
    if (target == nullptr) {
      return;
    }
    std::fwrite(line.data(), 1, line.size(), target);
    if (std::ferror(target) != 0) {
      write_error_total.fetch_add(1, std::memory_order_relaxed);
    }
  }

  mutable std::mutex queue_mutex;
  std::condition_variable cv;
  std::condition_variable idle_cv;
  std::queue<std::pair<std::FILE*, log_record>> log_queue;
  std::queue<std::pair<std::FILE*, log_record>> batch;
  std::atomic<log_level> min_level{log_level::debug};
  std::atomic<std::size_t> dropped{0};
  std::atomic<std::size_t> write_error_total{0};
  std::atomic<std::size_t> queued{0};
  bool writing{false};
  bool fatal_pending{false};
  std::thread log_thread;

  mutable std::mutex pattern_mutex;
  formatter current;
  std::string pattern_text{default_pattern};

  mutable std::mutex appender_mutex;
  std::vector<log_appender_ptr> appenders;
};

class local_log_info final {
public:
  static local_log_info& get_local() {
    thread_local local_log_info local;
    return local;
  }

  std::expected<void, log_errc> change_target(std::string_view new_target) {
    const std::string path(new_target);
    std::FILE* const opened = std::fopen(path.c_str(), "ab");

    if (opened == nullptr) {
      return std::unexpected(log_errc::target_open_failed);
    }

    std::FILE* const previous = m_target;
    m_target = opened;
    // 同步给 thread_info，panic() 才能写到本线程当前的日志文件
    thread_info::get_local().set_target(opened);

    if (previous != stdout) {
      log_writer::instance().drain();
      const bool write_error = std::ferror(previous) != 0;
      const int close_result = std::fclose(previous);
      if (write_error) {
        return std::unexpected(log_errc::write_failed);
      }
      if (close_result != 0) {
        return std::unexpected(log_errc::flush_failed);
      }
    }
    return {};
  }

  explicit local_log_info(std::string_view target_file = "") {
    if (!target_file.empty()) {
      (void)change_target(target_file);  // NOLINT
    }
  }

  ~local_log_info() {
    // 只读自己的成员：thread_info 的 TLS 可能已经析构
    if (m_target != stdout) {
      (void)log_writer::instance().drain();
      std::fclose(m_target);
    } else {
      std::fflush(stdout);
    }
  }

  local_log_info(const local_log_info&) = delete;
  local_log_info& operator=(const local_log_info&) = delete;

  [[nodiscard]] std::expected<void, log_errc> add_message(log_level level, std::string&& message, std::source_location location) {
    const thread_info& info = thread_info::get_local();
    return log_writer::instance().submit(
      m_target,
      log_record{.message = std::move(message),
        .name = info.name_holder(),
        .level = level,
        .location = location,
        .timestamp = std::chrono::system_clock::now(),
        .thread_id = info.id(),
        .fiber_id = info.fiber_id()});
  }

  [[nodiscard]] std::expected<void, log_errc> flush() const {
    const int flush_result = std::fflush(m_target);
    if (m_target != nullptr && std::ferror(m_target) != 0) {
      return std::unexpected(log_errc::write_failed);
    }
    if (flush_result != 0) {
      return std::unexpected(log_errc::flush_failed);
    }
    return {};
  }

  [[nodiscard]] std::expected<void, log_errc> sync() const {
    if (auto result = flush(); !result) {
      return result;
    }
    if (m_target == stdout || m_target == nullptr) {
      return {};
    }
    if (::fdatasync(::fileno(m_target)) != 0) {
      return std::unexpected(log_errc::flush_failed);
    }
    return {};
  }

private:
  std::FILE* m_target = stdout;
};

} // namespace detail

// ---------- log_appender ----------

log_appender::log_appender(std::unique_ptr<impl> state) noexcept
  : m_impl(std::move(state))
{
}

log_appender::~log_appender() = default;

void log_appender::set_level(log_level level) noexcept {
  m_impl->level.store(level, std::memory_order_relaxed);
}

log_level log_appender::get_level() const noexcept {
  return m_impl->level.load(std::memory_order_relaxed);
}

bool log_appender::write(std::string_view record) {
  const std::lock_guard guard(m_impl->mutex);
  if (m_impl->file == nullptr) {
    return false;
  }
  std::fwrite(record.data(), 1, record.size(), m_impl->file);
  return std::ferror(m_impl->file) == 0;
}

std::expected<void, log_errc> log_appender::flush() {
  const std::lock_guard guard(m_impl->mutex);
  if (m_impl->file == nullptr) {
    return std::unexpected(log_errc::write_failed);
  }
  const int result = std::fflush(m_impl->file);
  if (std::ferror(m_impl->file) != 0) {
    return std::unexpected(log_errc::write_failed);
  }
  if (result != 0) {
    return std::unexpected(log_errc::flush_failed);
  }
  return {};
}

std::expected<void, log_errc> log_appender::sync() {
  if (auto result = flush(); !result) {
    return result;
  }
  const std::lock_guard guard(m_impl->mutex);
  if (m_impl->file == nullptr || m_impl->file == stdout) {
    return {};
  }
  if (::fdatasync(::fileno(m_impl->file)) != 0) {
    return std::unexpected(log_errc::flush_failed);
  }
  return {};
}

std::shared_ptr<log_appender> log_appender::make_stdout() {
  return std::shared_ptr<log_appender>(new log_appender(std::make_unique<impl>(stdout, false)));
}

std::shared_ptr<log_appender> log_appender::make_file(std::string file_name) {
  if (file_name.empty()) {
    return nullptr;
  }
  std::FILE* const file = std::fopen(file_name.c_str(), "ab");
  if (file == nullptr) {
    return nullptr;
  }
  return std::shared_ptr<log_appender>(new log_appender(std::make_unique<impl>(file, true)));
}

// ---------- 公开接口 ----------

std::string_view to_string(log_level level) {
  return detail::to_string_view(level);
}

std::string_view to_string(log_errc error) {
  switch (error) {
    case log_errc::queue_full:
      return "queue_full";
    case log_errc::fatal_in_progress:
      return "fatal_in_progress";
    case log_errc::target_open_failed:
      return "target_open_failed";
    case log_errc::write_failed:
      return "write_failed";
    case log_errc::flush_failed:
      return "flush_failed";
  }
  return "unknown";
}

void add_appender(log_appender_ptr appender) {
  detail::log_writer::instance().add_appender(std::move(appender));
}

void remove_appender(const log_appender_ptr& appender) {
  detail::log_writer::instance().remove_appender(appender);
}

void clear_appenders() {
  detail::log_writer::instance().clear_appenders();
}

std::size_t appender_count() {
  return detail::log_writer::instance().appender_count();
}

void set_pattern(std::string_view pattern) {
  detail::log_writer::instance().set_pattern(pattern);
}

std::string get_pattern() {
  return detail::log_writer::instance().get_pattern();
}

std::expected<void, log_errc> set_local_target(std::string_view new_target) {
  return detail::local_log_info::get_local().change_target(new_target);
}

std::expected<void, log_errc> flush() {
  detail::log_writer::instance().drain();

  bool ok = true;
  if (!detail::local_log_info::get_local().flush()) {
    ok = false;
  }
  for (const log_appender_ptr& appender : detail::log_writer::instance().snapshot_appenders()) {
    if (appender != nullptr && !appender->flush()) {
      ok = false;
    }
  }
  return ok ? std::expected<void, log_errc>{} : std::unexpected(log_errc::write_failed);
}

std::expected<void, log_errc> sync() {
  detail::log_writer::instance().drain();

  bool ok = true;
  if (!detail::local_log_info::get_local().sync()) {
    ok = false;
  }
  for (const log_appender_ptr& appender : detail::log_writer::instance().snapshot_appenders()) {
    if (appender != nullptr && !appender->sync()) {
      ok = false;
    }
  }
  return ok ? std::expected<void, log_errc>{} : std::unexpected(log_errc::flush_failed);
}

void set_global_level(log_level level) {
  detail::log_writer::instance().set_level(level);
}

[[nodiscard]] log_level get_global_level() {
  return detail::log_writer::instance().get_level();
}

[[nodiscard]] bool is_enabled(log_level level) {
  return detail::log_writer::instance().should_log(level);
}

[[nodiscard]] std::size_t dropped_count() {
  return detail::log_writer::instance().dropped_count();
}

std::size_t write_error_count() {
  return detail::log_writer::instance().write_errors();
}

namespace detail {

bool should_log(log_level level) noexcept {
  return log_writer::instance().should_log(level);
}

bool has_queue_room() noexcept {
  return log_writer::instance().has_room();
}

std::expected<void, log_errc> queue_full_error() noexcept {
  log_writer::instance().note_dropped();
  return std::unexpected(log_errc::queue_full);
}

std::expected<void, log_errc> submit_message(
  log_level level,
  std::string&& message,
  std::source_location location) {
  return local_log_info::get_local().add_message(level, std::move(message), location);
}

[[noreturn]] void abort_after_drain() noexcept {
  (void)log_writer::instance().drain();
  std::fflush(nullptr);
  std::abort();
}

} // namespace detail

} // namespace utility
