//
// Created by 23530 on 2026/11/27.
//
module;

#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <functional>
#include <memory>
#include <new>
#include <string>
#include <string_view>
#include <thread>
#include <utility>

#if defined(__linux__)
#include <sys/syscall.h>
#include <unistd.h>
#endif

export module base;

namespace utility::detail {

[[nodiscard]] inline std::uint64_t current_thread_id() noexcept {
#if defined(__linux__)
  return static_cast<std::uint64_t>(::syscall(SYS_gettid));
#elif defined(_WIN32)
  return static_cast<std::uint64_t>(::GetCurrentThreadId());
#else
  return static_cast<std::uint64_t>(std::hash<std::thread::id>{}(std::this_thread::get_id()));
#endif
}

} // namespace utility::detail

export namespace utility {

class thread_info {
public:
  static thread_info& get_local() noexcept {
    thread_local thread_info local;
    return local;
  }

  [[nodiscard]] std::uint64_t id() const noexcept {
    return thread_id;
  }

  void set_name(std::string_view value) {
    thread_name = std::make_shared<const std::string>(value);
  }

  [[nodiscard]] std::string_view name() const noexcept {
    return thread_name != nullptr ? std::string_view(*thread_name) : std::string_view{};
  }

  [[nodiscard]] std::shared_ptr<const std::string> name_holder() const noexcept {
    return thread_name;
  }

  [[nodiscard]] std::uint64_t fiber_id() const noexcept {
    return current_fiber_id;
  }

  void set_fiber_id(std::uint64_t value) noexcept {
    current_fiber_id = value;
  }

  [[nodiscard]] std::FILE* target() const noexcept {
    return log_target;
  }

  void set_target(std::FILE* file) noexcept {
    log_target = file;
  }

private:
  thread_info()
    : thread_id(detail::current_thread_id()) {
  }

  std::shared_ptr<const std::string> thread_name;
  std::uint64_t thread_id;
  std::uint64_t current_fiber_id{0};
  std::FILE* log_target = stdout;
};

inline constexpr std::size_t log_queue_capacity = 8192;

#ifdef NDEBUG
inline constexpr bool debug_enabled = false;
#else
inline constexpr bool debug_enabled = true;
#endif

[[noreturn]] inline void panic(std::string_view message) noexcept {
  std::FILE* target = thread_info::get_local().target();
  if (target == nullptr) {
    target = stderr;
  }
  std::fwrite(message.data(), 1, message.size(), target);
  std::fputc('\n', target);
  std::fflush(target);
  std::abort();
}

}

export namespace pants {

template <typename type, typename... arg_types>
[[nodiscard]] std::shared_ptr<type> make_shared(arg_types&&... args) noexcept {
  type* const object = new (std::nothrow) type(std::forward<arg_types>(args)...);
  if (object == nullptr) {
    return std::shared_ptr<type>{nullptr};
  }
  return std::shared_ptr<type>(object);
}

}
