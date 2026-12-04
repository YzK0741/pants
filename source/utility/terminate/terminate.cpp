//
// Created by 23530 on 2026/11/29.
//
module;

#include <cstdio>
#include <cstdlib>
#include <exception>
#include <string_view>

module utility.terminate;

import base;

namespace utility
{

    void install_terminate_handler() noexcept
    {
        std::set_terminate(&terminate_handler);
    }

    [[noreturn]] void terminate_handler() noexcept
    {
        const thread_info& info = thread_info::get_local();
        const std::string_view thread_name = info.name();

        std::fputs("terminate called (std::terminate), thread=", stderr);
        std::fprintf(stderr, "%llu", static_cast<unsigned long long>(info.id()));
        std::fputs(", name=", stderr);
        if (!thread_name.empty())
        {
            std::fwrite(thread_name.data(), 1, thread_name.size(), stderr);
        }
        else
        {
            std::fputs("<unnamed>", stderr);
        }
        std::fputc('\n', stderr);
        std::fflush(stderr);
        std::abort();
    }

}
