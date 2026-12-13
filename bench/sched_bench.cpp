#include <atomic>
#include <chrono>
#include <cstdio>
#include <thread>

import scheduler;

int main(int argc, char** argv) {
  const int tasks = argc > 1 ? std::atoi(argv[1]) : 200000;
  pants::scheduler sched(1, false, "sched-bench");
  sched.start();

  std::atomic<int> done{0};
  const auto start = std::chrono::steady_clock::now();
  for (int index = 0; index < tasks; ++index) {
    sched.add_task([&done] { done.fetch_add(1, std::memory_order_relaxed); });
  }
  while (done.load(std::memory_order_acquire) < tasks) {
    std::this_thread::yield();
  }
  const auto end = std::chrono::steady_clock::now();
  sched.stop();

  const double total_ns = std::chrono::duration<double, std::nano>(end - start).count();
  std::printf("scheduler-empty: tasks=%d total=%.2fms ns_per_task=%.1f\n",
              tasks, total_ns / 1e6, total_ns / tasks);
  return 0;
}
