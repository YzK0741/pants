//
// Created by 23530 on 2026/12/04.
//
module;

#include <atomic>

module hook.control;

namespace pants
{
    namespace
    {
        std::atomic<bool> hook_enabled{false};
        std::atomic<detail::hook_resolver> hook_resolver_fn{nullptr};
    }

    void set_hook_enable(bool enabled) noexcept
    {
        if (enabled)
        {
            const detail::hook_resolver resolver = hook_resolver_fn.load(std::memory_order_acquire);
            if (resolver != nullptr)
            {
                resolver();
            }
        }
        hook_enabled.store(enabled, std::memory_order_release);
    }

    bool is_hook_enable() noexcept
    {
        return hook_enabled.load(std::memory_order_acquire);
    }

    namespace detail
    {
        void register_hook_resolver(hook_resolver resolver) noexcept
        {
            hook_resolver_fn.store(resolver, std::memory_order_release);
        }
    }
}
