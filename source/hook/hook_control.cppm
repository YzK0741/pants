//
// Created by 23530 on 2026/12/04.
//
module;

#include <cstddef>

export module hook.control;

export namespace pants
{
    void set_hook_enable(bool enabled) noexcept;
    [[nodiscard]] bool is_hook_enable() noexcept;
}

export namespace pants::detail
{
    using hook_resolver = void (*)() noexcept;

    void register_hook_resolver(hook_resolver resolver) noexcept;
}
