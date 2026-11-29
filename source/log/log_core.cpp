//
// Created by 23530 on 2026/11/26.
//
module;

#include <array>
#include <atomic>
#include <chrono>
#include <condition_variable>
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <expected>
#include <format>
#include <memory>
#include <mutex>
#include <queue>
#include <source_location>
#include <string>
#include <string_view>
#include <thread>
#include <utility>

module log;

import base;
import utility.clock;

namespace utility {
  namespace detail
  {

  [[nodiscard]] constexpr std::string_view file_basename(std::string_view path) noexcept {  // NOLINT(misc-use-internal-linkage)
    const auto separator = path.find_last_of("/\\");
    return separator == std::string_view::npos ? path : path.substr(separator + 1);
  }

  [[nodiscard]] constexpr std::string_view to_string_view(log_level level) noexcept {  // NOLINT(misc-use-internal-linkage)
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
    }
    return "UNKNOWN";
  }


  struct log_record {  // NOLINT(misc-use-internal-linkage)
    std::string message;
    std::shared_ptr<const std::string> name;
    log_level level{log_level::info};
    std::source_location location{};
    std::chrono::system_clock::time_point timestamp{};
    std::uint64_t thread_id{0};

    [[nodiscard]] bool write_to(std::FILE* target, std::array<char, 2048>& buffer) const {
      const auto whole = std::chrono::time_point_cast<std::chrono::seconds>(timestamp);
      const auto milliseconds_part = static_cast<int>(
        std::chrono::duration_cast<std::chrono::milliseconds>(timestamp - whole).count());
      const std::string_view seconds = utility::seconds_text(timestamp);
      const auto level_name = to_string_view(level);
      const auto file_name = file_basename(location.file_name());
      const auto line_number = location.line();
      const auto function_name = location.function_name();
      const std::string_view name_view = name != nullptr ? std::string_view(*name) : std::string_view{};

      if (name_view.empty()) {
        const auto result = std::format_to_n(
          buffer.data(), buffer.size(),
          "[{}.{:03d}][{}][{}][{}:{} {}] {}\n",
          seconds, milliseconds_part, level_name, thread_id, file_name, line_number, function_name, message);
        const auto needed = static_cast<std::size_t>(result.size);
        if (needed <= buffer.size()) {
          std::fwrite(buffer.data(), 1, needed, target);
          return std::ferror(target) == 0;
        }

        const auto line = std::format(
          "[{}.{:03d}][{}][{}][{}:{} {}] {}\n",
          seconds, milliseconds_part, level_name, thread_id, file_name, line_number, function_name, message);
        std::fwrite(line.data(), 1, line.size(), target);
        return std::ferror(target) == 0;
      }

      const auto result = std::format_to_n(
        buffer.data(), buffer.size(),
        "[{}.{:03d}][{}][{}][{}][{}:{} {}] {}\n",
        seconds, milliseconds_part, level_name, name_view, thread_id, file_name, line_number, function_name, message);
      const auto needed = static_cast<std::size_t>(result.size);
      if (needed <= buffer.size()) {
        std::fwrite(buffer.data(), 1, needed, target);
        return std::ferror(target) == 0;
      }

      const auto line = std::format(
        "[{}.{:03d}][{}][{}][{}][{}:{} {}] {}\n",
        seconds, milliseconds_part, level_name, name_view, thread_id, file_name, line_number, function_name, message);
      std::fwrite(line.data(), 1, line.size(), target);
      return std::ferror(target) == 0;
    }
  };

  class log_writer {  // NOLINT(misc-use-internal-linkage)
  public:
    static log_writer& instance() {
      static auto* writer = new log_writer;
      return *writer;
    }

    [[nodiscard]] bool should_log(log_level level) const noexcept { // NOLINT
      if (level == log_level::fatal) {
        return true;
      }
      const auto level_value = static_cast<std::uint8_t>(level);
      return level_value >=
        static_cast<std::uint8_t>(min_level.load(std::memory_order_relaxed));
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
        const std::lock_guard guard(log_mutex);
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

    void flush() {
      std::unique_lock lock(log_mutex);
      idle_cv.wait(lock, [this] { return log_queue.empty() && !writing; });
    }

  private:
    log_writer() {
      log_thread = std::thread([this] { work(); });
      log_thread.detach();
    }

    void work() {
      std::array<char, 2048> buffer{};
      for (;;) {
        {
          std::unique_lock lock(log_mutex);
          cv.wait(lock, [this] { return !log_queue.empty(); });
          batch.swap(log_queue);
          queued.store(0, std::memory_order_relaxed);
          writing = true;
        }

        while (!batch.empty()) {
          const auto& item = batch.front();
          if (!item.second.write_to(item.first, buffer)) {
            write_error_total.fetch_add(1, std::memory_order_relaxed);
          }
          batch.pop();
        }

        const bool abort_now = [this] {
          const std::lock_guard guard(log_mutex);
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

    std::mutex log_mutex;
    std::condition_variable cv;
    std::condition_variable idle_cv;
    std::queue<std::pair<std::FILE*, log_record>> log_queue;
    std::queue<std::pair<std::FILE*, log_record>> batch;
    std::atomic<log_level> min_level{log_level::debug};
    std::atomic<std::size_t> dropped{0};
    std::atomic<std::size_t> write_error_total{0};
    std::atomic<std::size_t> queued{0};
    bool writing = false;
    bool fatal_pending = false;
    std::thread log_thread;
  };


  class local_log_info {  // NOLINT(misc-use-internal-linkage)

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
        log_writer::instance().flush();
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
        (void)log_writer::instance().flush();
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
          .thread_id = info.id()});
    }

    [[nodiscard]] std::expected<void, log_errc> flush() const {
      const int flush_result = std::fflush(m_target);
      if (std::ferror(m_target) != 0) {
        return std::unexpected(log_errc::write_failed);
      }
      if (flush_result != 0) {
        return std::unexpected(log_errc::flush_failed);
      }
      return {};
    }

  private:
    std::FILE* m_target = stdout;
  };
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
  (void)log_writer::instance().flush();
  std::fflush(nullptr);
  std::abort();
}

} // namespace detail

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

std::expected<void, log_errc> set_local_target(std::string_view new_target) {
  return detail::local_log_info::get_local().change_target(new_target);
}

std::expected<void, log_errc> flush() {
  detail::log_writer::instance().flush();
  // 队列已排空；这里再把本线程的 stdio 缓冲刷出去，错误如实返回。
  // 其他线程各自持有 FILE*，不在本次调用的范围内。
  return detail::local_log_info::get_local().flush();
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

} // namespace utility