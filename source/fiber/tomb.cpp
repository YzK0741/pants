//
// Created by 23530 on 2026/11/30.
//

module;

#include <cstddef>
#include <memory>
#include <mutex>
#include <utility>
#include <vector>

module fiber.tomb;

namespace pants
{
    namespace
    {
        [[nodiscard]] bool is_reusable(const fiber::shared& dead) noexcept
        {
            return dead != nullptr &&
                   dead->get_state() == fiber::state::terminated &&
                   dead.use_count() == 1;
        }
    }

    fiber_tomb::fiber_tomb(std::size_t capacity) noexcept
      : capacity(capacity)
    {
    }

    void fiber_tomb::send_to_tomb(fiber::shared dead) noexcept
    {
        if (!is_reusable(dead))
        {
            return;
        }

        std::lock_guard lock(mutex);
        if (slots.size() >= capacity)
        {
            return;
        }
        slots.push_back(std::move(dead));
    }

    fiber::shared fiber_tomb::resurrect(fiber::callback entry, const fiber::option& options)
    {
        {
            std::lock_guard lock(mutex);
            while (!slots.empty())
            {
                fiber::shared dead = std::move(slots.back());
                slots.pop_back();
                if (dead->get_state() != fiber::state::terminated)
                {
                    continue;
                }
                dead->reset(std::move(entry), options);
                return dead;
            }
        }
        return std::make_shared<fiber>(std::move(entry), options);
    }

    std::vector<fiber::shared> fiber_tomb::resurrect_batch(std::vector<fiber::callback> entries,
                                                           const fiber::option& options)
    {
        std::vector<fiber::shared> revived;
        revived.reserve(entries.size());

        // 一次加锁把可用的死 fiber 全部取出来，避免每个回调都抢一次锁
        std::vector<fiber::shared> dead_pool;
        {
            std::lock_guard lock(mutex);
            const std::size_t wanted = entries.size() < slots.size() ? entries.size() : slots.size();
            dead_pool.reserve(wanted);
            while (dead_pool.size() < wanted && !slots.empty())
            {
                fiber::shared dead = std::move(slots.back());
                slots.pop_back();
                if (dead->get_state() == fiber::state::terminated)
                {
                    dead_pool.push_back(std::move(dead));
                }
            }
        }

        for (fiber::callback& entry : entries)
        {
            if (!dead_pool.empty())
            {
                fiber::shared dead = std::move(dead_pool.back());
                dead_pool.pop_back();
                dead->reset(std::move(entry), options);
                revived.push_back(std::move(dead));
                continue;
            }
            revived.push_back(std::make_shared<fiber>(std::move(entry), options));
        }
        return revived;
    }

    std::size_t fiber_tomb::size() const noexcept
    {
        std::lock_guard lock(mutex);
        return slots.size();
    }

    void fiber_tomb::clear() noexcept
    {
        std::lock_guard lock(mutex);
        slots.clear();
    }
}
