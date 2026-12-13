//
// Created by 23530 on 2026/12/10.
//
module;

#include <compare>
#include <cstddef>
#include <cstdint>
#include <format>
#include <optional>
#include <string>

#include <netinet/in.h>
#include <sys/socket.h>

export module net.endpoint;

import net.address;

export namespace pants
{

class endpoint final
{
    public:

    static constexpr std::uint16_t any_port = 0;

    endpoint() noexcept;

    endpoint(const address& value, std::uint16_t port) noexcept;

    [[nodiscard]] static std::optional<endpoint> from_sockaddr(const sockaddr* value, socklen_t length) noexcept;

    [[nodiscard]] address addr() const noexcept;

    [[nodiscard]] std::uint16_t port() const noexcept;

    void set_port(std::uint16_t value) noexcept;

    [[nodiscard]] int family() const noexcept;

    [[nodiscard]] const sockaddr* data() const noexcept;

    [[nodiscard]] sockaddr* data() noexcept;

    [[nodiscard]] socklen_t size() const noexcept;

    [[nodiscard]] std::string to_string() const;

    friend bool operator==(const endpoint& lhs, const endpoint& rhs) noexcept;

    friend std::strong_ordering operator<=>(const endpoint& lhs, const endpoint& rhs) noexcept;

    private:

    alignas(sockaddr_storage) std::byte storage[sizeof(sockaddr_storage)]{};
    socklen_t length{sizeof(sockaddr_in)};
};

}

template <>
struct std::formatter<pants::endpoint> : std::formatter<std::string_view>
{
    template <typename format_context>
    typename format_context::iterator format(const pants::endpoint& value, format_context& context) const
    {
        return std::formatter<std::string_view>::format(value.to_string(), context);
    }
};
