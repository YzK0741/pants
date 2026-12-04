#include <csignal>
#include <cstdio>
#include <source_location>
#include <string>
#include <string_view>

#include <sys/wait.h>
#include <unistd.h>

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

int main(int argc, char** argv) {
  // 子进程：打一条 fatal，正常情况下不会返回
  if (argc > 1 && std::string_view(argv[1]) == "--child") {
    (void)utility::set_local_target("log_fatal.log");
    utility::log_fatal(std::source_location::current(), "fatal payload {}", 42);
  }

  std::remove("log_fatal.log");

  // fork 前不要打日志，避免子进程里只有一个线程却继承了日志队列
  const pid_t pid = fork();
  if (pid == 0) {
    execl("/proc/self/exe", "test_log_fatal", "--child", nullptr);
    _exit(127);
  }

  int status = 0;
  (void)waitpid(pid, &status, 0);

  check(WIFSIGNALED(status), "log_fatal should terminate the process");
  check(WIFSIGNALED(status) && WTERMSIG(status) == SIGABRT, "log_fatal should abort via SIGABRT");

  const std::string content = read_file("log_fatal.log");
  check(content.find("fatal payload 42") != std::string::npos,
        "fatal message should be flushed before abort");

  if (failures != 0) {
    std::printf("%d check(s) failed\n", failures);
    return 1;
  }
  std::puts("log_fatal ok");
  return 0;
}
