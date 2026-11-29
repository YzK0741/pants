#include <cstdio>
#include <memory>

import fiber;
import fiber.tomb;

namespace {

int failures = 0;

void check(bool condition, const char* message) {
  if (!condition) {
    std::printf("FAIL: %s\n", message);
    ++failures;
  }
}

} // namespace

int main() {
  pants::fiber_tomb tomb{2};
  int runs = 0;

  auto make = [&runs] {
    return std::make_shared<pants::fiber>(pants::fiber::callback([&runs] { ++runs; }));
  };

  auto run_to_end = [](const pants::fiber::shared& target) {
    while (target->get_state() != pants::fiber::state::terminated) {
      (void)target->resume();
    }
  };

  auto first = make();
  run_to_end(first);
  check(runs == 1, "first fiber should run");
  const auto first_id = first->id();

  tomb.send_to_tomb(std::move(first));
  check(tomb.size() == 1, "terminated fiber should be collected");

  int second_runs = 0;
  auto reused = tomb.resurrect(pants::fiber::callback([&second_runs] { ++second_runs; }));
  check(tomb.size() == 0, "tomb should be empty after resurrect");
  check(reused->id() == first_id, "fiber object should be reused");
  run_to_end(reused);
  check(second_runs == 1, "new callback should run on the reused fiber");

  // 被别人持有的 fiber 不能收，否则会把别人的句柄复活成另一个任务
  auto kept = make();
  run_to_end(kept);
  auto observer = kept;
  tomb.send_to_tomb(kept);
  check(tomb.size() == 0, "fiber with external owners must not be collected");
  check(observer->get_state() == pants::fiber::state::terminated, "fiber should be untouched");

  // 容量上限
  pants::fiber_tomb small{1};
  auto a = make();
  run_to_end(a);
  small.send_to_tomb(std::move(a));
  auto b = make();
  run_to_end(b);
  small.send_to_tomb(std::move(b));
  check(small.size() == 1, "capacity should be respected");
  small.clear();
  check(small.size() == 0, "clear should empty the tomb");

  if (failures != 0) {
    std::printf("%d check(s) failed\n", failures);
    return 1;
  }
  std::puts("fiber_tomb ok");
  return 0;
}
