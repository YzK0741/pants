//
// Created by 23530 on 2026/12/10.
//
module;

#include <arpa/inet.h>
#include <netinet/in.h>
#include <sys/socket.h>

#include <cstddef>
#include <cstdint>
#include <cstring>
#include <optional>
#include <string>
#include <string_view>

module net.endpoint;

import net.address;

namespace pants
{

endpoint::endpoint() noexcept
{
    sockaddr_in value{};
    value.sin_family = AF_INET;
    value.sin_port = 0;
    std::memcpy(storage, &value, sizeof(value));
    length = sizeof(value);
}

endpoint::endpoint(const address& value, std::uint16_t port) noexcept
{
    if (const auto* four = value.as_v4(); four != nullptr)
    {
        sockaddr_in address_value{};
        address_value.sin_family = AF_INET;
        address_value.sin_port = ::htons(port);
        const auto octets = four->to_bytes();
        std::memcpy(&address_value.sin_addr, octets.data(), octets.size());
        std::memcpy(storage, &address_value, sizeof(address_value));
        length = sizeof(address_value);
        return;
    }
    if (const auto* six = value.as_v6(); six != nullptr)
    {
        sockaddr_in6 address_value{};
        address_value.sin6_family = AF_INET6;
        address_value.sin6_port = ::htons(port);
        address_value.sin6_scope_id = six->scope_id();
        const auto octets = six->to_bytes();
        std::memcpy(&address_value.sin6_addr, octets.data(), octets.size());
        std::memcpy(storage, &address_value, sizeof(address_value));
        length = sizeof(address_value);
        return;
    }
    length = sizeof(sockaddr_in);
}

std::optional<endpoint> endpoint::from_sockaddr(const sockaddr* value, socklen_t length) noexcept
{
    if (value == nullptr)
    {
        return std::nullopt;
    }
    const std::size_t needed = value->sa_family == AF_INET ? sizeof(sockaddr_in)
                             : value->sa_family == AF_INET6 ? sizeof(sockaddr_in6)
                                                            : 0;
    if (needed == 0 || needed > sizeof(sockaddr_storage) || static_cast<std::size_t>(length) < needed)
    {
        return std::nullopt;
    }
    endpoint result;
    std::memcpy(result.storage, value, needed);
    result.length = static_cast<socklen_t>(needed);
    return result;
}

address endpoint::addr() const noexcept
{
    if (family() == AF_INET)
    {
        sockaddr_in value{};
        std::memcpy(&value, storage, sizeof(value));
        address_v4::bytes_type octets{};
        std::memcpy(octets.data(), &value.sin_addr, octets.size());
        return address{address_v4{octets}};
    }
    if (family() == AF_INET6)
    {
        sockaddr_in6 value{};
        std::memcpy(&value, storage, sizeof(value));
        address_v6::bytes_type octets{};
        std::memcpy(octets.data(), &value.sin6_addr, octets.size());
        return address{address_v6{octets, value.sin6_scope_id}};
    }
    return address{};
}

std::uint16_t endpoint::port() const noexcept
{
    if (family() == AF_INET)
    {
        sockaddr_in value{};
        std::memcpy(&value, storage, sizeof(value));
        return ::ntohs(value.sin_port);
    }
    if (family() == AF_INET6)
    {
        sockaddr_in6 value{};
        std::memcpy(&value, storage, sizeof(value));
        return ::ntohs(value.sin6_port);
    }
    return 0;
}

void endpoint::set_port(std::uint16_t value) noexcept
{
    if (family() == AF_INET)
    {
        sockaddr_in current{};
        std::memcpy(&current, storage, sizeof(current));
        current.sin_port = ::htons(value);
        std::memcpy(storage, &current, sizeof(current));
        return;
    }
    if (family() == AF_INET6)
    {
        sockaddr_in6 current{};
        std::memcpy(&current, storage, sizeof(current));
        current.sin6_port = ::htons(value);
        std::memcpy(storage, &current, sizeof(current));
    }
}

int endpoint::family() const noexcept
{
    sockaddr value{};
    std::memcpy(&value, storage, sizeof(value));
    return value.sa_family;
}

const sockaddr* endpoint::data() const noexcept
{
    return reinterpret_cast<const sockaddr*>(storage);
}

sockaddr* endpoint::data() noexcept
{
    return reinterpret_cast<sockaddr*>(storage);
}

socklen_t endpoint::size() const noexcept
{
    return length;
}

std::string endpoint::to_string() const
{
    const std::string text = addr().to_string();
    if (family() == AF_INET6)
    {
        return '[' + text + "]:" + std::to_string(port());
    }
    return text + ':' + std::to_string(port());
}

bool operator==(const endpoint& lhs, const endpoint& rhs) noexcept
{
    return lhs.addr() == rhs.addr() && lhs.port() == rhs.port();
}

std::strong_ordering operator<=>(const endpoint& lhs, const endpoint& rhs) noexcept
{
    if (const auto order = lhs.addr() <=> rhs.addr(); order != 0)
    {
        return order;
    }
    return lhs.port() <=> rhs.port();
}

}
