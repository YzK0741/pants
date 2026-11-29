//
// Created by 23530 on 2026/11/29.
//
module;

#include <exception>

export module utility.terminate;

export namespace utility
{
    [[noreturn]] void terminate_handler() noexcept;

    void install_terminate_handler() noexcept;
}

namespace utility::detail
{
    struct terminate_guard
    {
        terminate_guard() noexcept
        {
            install_terminate_handler();
        }
    };

    inline const terminate_guard terminate_guard_instance{};
}
