#include <cstdint>
#include <cstdio>
#include <memory>
#include <vector>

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
  // 批量复活：池里的先用完，不够的补新建
  pants::fiber_tomb batch_tomb{8};
  std::vector<std::uint64_t> dead_ids;
  for (int index = 0; index < 4; ++index) {
    auto dead = make();
    run_to_end(dead);
    dead_ids.push_back(dead->id());
    batch_tomb.send_to_tomb(std::move(dead));
  }
  check(batch_tomb.size() == 4, "batch tomb should collect 4 fibers");

  int batch_runs = 0;
  std::vector<pants::fiber::callback> entries;
  for (int index = 0; index < 6; ++index) {
    entries.push_back(pants::fiber::callback([&batch_runs] { ++batch_runs; }));
  }
  std::vector<pants::fiber::shared> revived = batch_tomb.resurrect_batch(std::move(entries));
  check(revived.size() == 6, "resurrect_batch should return one fiber per entry");
  check(batch_tomb.size() == 0, "batch tomb should be drained");

  int reused_count = 0;
  for (const auto& candidate : revived) {
    for (const auto id : dead_ids) {
      if (candidate->id() == id) {
        ++reused_count;
        break;
      }
    }
  }
  check(reused_count == 4, "resurrect_batch should reuse every collected fiber");
  for (const auto& candidate : revived) {
    run_to_end(candidate);
  }
  check(batch_runs == 6, "every batched callback should run");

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
