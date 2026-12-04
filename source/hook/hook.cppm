//
// Created by 23530 on 2026/11/28.
//
module;

#include <cstdint>
#include <sys/socket.h>

export module hook;

export import hook.control;

export namespace pants
{
    extern "C" int connect_with_timeout(int fd, const struct sockaddr* address, socklen_t address_length,
                                        std::uint64_t timeout_ms);
}
