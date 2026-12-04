#include <cstdint>
#include <cstdio>
#include <source_location>
#include <string>
#include <thread>
#include <vector>

import utility;

namespace {

constexpr int worker_count = 4;
constexpr int messages_per_worker = 100;

int failures = 0;

void check(bool condition, const char* message) {
  if (!condition) {
    std::printf("FAIL: %s\n", message);
    ++failures;
  }
}

[[nodiscard]] std::string read_file(const std::string& path) {
  std::FILE* file = std::fopen(path.c_str(), "rb");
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

[[nodiscard]] std::string path_of(int index) {
  return "log_thread_exit_" + std::to_string(index) + ".log";
}

} // namespace

int main() {
  for (int index = 0; index < worker_count; ++index) {
    std::remove(path_of(index).c_str());
  }

  // 线程打完日志就退出，不手动 flush，验证析构路径不会在
  // thread_info 已析构之后再去访问它，并且排队的记录能落盘。
  std::vector<std::thread> workers;
  std::vector<std::uint64_t> worker_ids(worker_count, 0);
  workers.reserve(worker_count);
  for (int index = 0; index < worker_count; ++index) {
    workers.emplace_back([index, &worker_ids] {
      worker_ids[static_cast<std::size_t>(index)] = pants::thread_id();
      const std::string path = path_of(index);
      if (!utility::set_local_target(path).has_value()) {
        std::printf("FAIL: worker %d set_local_target\n", index);
        return;
      }
      for (int message = 0; message < messages_per_worker; ++message) {
        (void)utility::log_info(std::source_location::current(), "worker {} message {}", index, message);
      }
    });
  }
  for (std::thread& worker : workers) {
    worker.join();
  }

  check(utility::flush().has_value(), "flush after thread exit failed");

  for (int index = 0; index < worker_count; ++index) {
    const std::string content = read_file(path_of(index));
    if (content.empty()) {
      std::printf("FAIL: worker %d file is empty\n", index);
      ++failures;
      continue;
    }
    const std::string id_tag = "[" + std::to_string(worker_ids[static_cast<std::size_t>(index)]) + ":";
    if (content.find(id_tag) == std::string::npos) {
      std::printf("FAIL: worker %d log id is not its tid (%s)\n", index, id_tag.c_str());
      ++failures;
    }
    for (int message = 0; message < messages_per_worker; ++message) {
      const std::string needle = "worker " + std::to_string(index) +
                                 " message " + std::to_string(message);
      if (content.find(needle) == std::string::npos) {
        std::printf("FAIL: missing \"%s\"\n", needle.c_str());
        ++failures;
        break;
      }
    }
  }

  // 线程退出后主线程仍然可以正常写日志
  check(utility::log_info(std::source_location::current(), "main still works").has_value(),
        "main thread logging failed");

  if (failures != 0) {
    std::printf("%d check(s) failed\n", failures);
    return 1;
  }
  std::puts("log_thread_exit ok");
  return 0;
}
