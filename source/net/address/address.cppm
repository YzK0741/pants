//
// Created by 23530 on 2026/12/05.
//
module;

#include <array>
#include <compare>
#include <cstddef>
#include <cstdint>
#include <expected>
#include <format>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <variant>
#include <vector>

#include <sys/socket.h>

export module net.address;

export namespace pants
{

enum class net_errc : std::uint8_t
{
    none,
    empty,
    invalid_v4,
    invalid_v6,
    invalid_scope,
    resolve_failed,
};

[[nodiscard]] constexpr std::string_view to_string(net_errc error) noexcept
{
    switch (error)
    {
        case net_errc::none:
            return "none";
        case net_errc::empty:
            return "empty";
        case net_errc::invalid_v4:
            return "invalid_v4";
        case net_errc::invalid_v6:
            return "invalid_v6";
        case net_errc::invalid_scope:
            return "invalid_scope";
        case net_errc::resolve_failed:
            return "resolve_failed";
    }
    return "unknown";
}

class address_v4 final
{
    public:

    using uint_type = std::uint32_t;
    using bytes_type = std::array<std::uint8_t, 4>;

    static constexpr std::size_t max_text_length = 15;

    constexpr address_v4() noexcept = default;

    constexpr explicit address_v4(bytes_type octets) noexcept
      : octets(octets)
    {
    }

    constexpr explicit address_v4(uint_type value) noexcept
      : octets{static_cast<std::uint8_t>(value >> 24U), static_cast<std::uint8_t>(value >> 16U),
               static_cast<std::uint8_t>(value >> 8U), static_cast<std::uint8_t>(value)}
    {
    }

    [[nodiscard]] constexpr bytes_type to_bytes() const noexcept
    {
        return octets;
    }

    [[nodiscard]] constexpr uint_type to_uint() const noexcept
    {
        return (static_cast<uint_type>(octets[0]) << 24U) | (static_cast<uint_type>(octets[1]) << 16U)
             | (static_cast<uint_type>(octets[2]) << 8U) | static_cast<uint_type>(octets[3]);
    }

    [[nodiscard]] constexpr bool is_loopback() const noexcept
    {
        return octets[0] == 127;
    }

    [[nodiscard]] constexpr bool is_unspecified() const noexcept
    {
        return octets[0] == 0 && octets[1] == 0 && octets[2] == 0 && octets[3] == 0;
    }

    [[nodiscard]] constexpr bool is_multicast() const noexcept
    {
        return (octets[0] & 0xF0U) == 0xE0U;
    }

    [[nodiscard]] static constexpr address_v4 any() noexcept
    {
        return address_v4{};
    }

    [[nodiscard]] static constexpr address_v4 loopback() noexcept
    {
        return address_v4{bytes_type{127, 0, 0, 1}};
    }

    [[nodiscard]] static constexpr address_v4 broadcast() noexcept
    {
        return address_v4{bytes_type{255, 255, 255, 255}};
    }

    [[nodiscard]] std::string to_string() const;

    [[nodiscard]] std::optional<std::size_t> to_chars(std::span<char> output) const noexcept;

    friend constexpr bool operator==(const address_v4&, const address_v4&) noexcept = default;
    friend constexpr std::strong_ordering operator<=>(const address_v4&, const address_v4&) noexcept = default;

    private:

    bytes_type octets{};
};

class address_v6 final
{
    public:

    using bytes_type = std::array<std::uint8_t, 16>;

    static constexpr std::size_t max_text_length = 56;

    constexpr address_v6() noexcept = default;

    constexpr explicit address_v6(bytes_type bytes, std::uint32_t scope = 0) noexcept
      : bytes(bytes)
      , scope(scope)
    {
    }

    [[nodiscard]] constexpr bytes_type to_bytes() const noexcept
    {
        return bytes;
    }

    [[nodiscard]] constexpr std::uint32_t scope_id() const noexcept
    {
        return scope;
    }

    [[nodiscard]] constexpr bool is_loopback() const noexcept
    {
        return *this == loopback();
    }

    [[nodiscard]] constexpr bool is_unspecified() const noexcept
    {
        return *this == any();
    }

    [[nodiscard]] constexpr bool is_multicast() const noexcept
    {
        return bytes[0] == 0xFF;
    }

    [[nodiscard]] constexpr bool is_link_local() const noexcept
    {
        return bytes[0] == 0xFE && (bytes[1] & 0xC0U) == 0x80U;
    }

    [[nodiscard]] constexpr bool is_v4_mapped() const noexcept
    {
        for (std::size_t index = 0; index < 10; ++index)
        {
            if (bytes[index] != 0)
            {
                return false;
            }
        }
        return bytes[10] == 0xFF && bytes[11] == 0xFF;
    }

    [[nodiscard]] constexpr std::optional<address_v4> v4_mapped() const noexcept
    {
        if (!is_v4_mapped())
        {
            return std::nullopt;
        }
        return address_v4{address_v4::bytes_type{bytes[12], bytes[13], bytes[14], bytes[15]}};
    }

    [[nodiscard]] static constexpr address_v6 any() noexcept
    {
        return address_v6{};
    }

    [[nodiscard]] static constexpr address_v6 loopback() noexcept
    {
        return address_v6{bytes_type{0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 1}};
    }

    [[nodiscard]] std::string to_string() const;

    [[nodiscard]] std::optional<std::size_t> to_chars(std::span<char> output) const noexcept;

    friend constexpr bool operator==(const address_v6& lhs, const address_v6& rhs) noexcept
    {
        return lhs.bytes == rhs.bytes && lhs.scope == rhs.scope;
    }

    friend constexpr std::strong_ordering operator<=>(const address_v6& lhs, const address_v6& rhs) noexcept
    {
        if (const auto order = lhs.bytes <=> rhs.bytes; order != 0)
        {
            return order;
        }
        return lhs.scope <=> rhs.scope;
    }

    private:

    bytes_type bytes{};
    std::uint32_t scope{0};
};

class address final
{
    public:

    using storage = std::variant<address_v4, address_v6>;

    constexpr address() noexcept
      : value(address_v4{})
    {
    }

    constexpr address(const address_v4& value) noexcept
      : value(value)
    {
    }

    constexpr address(const address_v6& value) noexcept
      : value(value)
    {
    }

    [[nodiscard]] constexpr bool is_v4() const noexcept
    {
        return std::holds_alternative<address_v4>(value);
    }

    [[nodiscard]] constexpr bool is_v6() const noexcept
    {
        return std::holds_alternative<address_v6>(value);
    }

    [[nodiscard]] constexpr const address_v4* as_v4() const noexcept
    {
        return std::get_if<address_v4>(&value);
    }

    [[nodiscard]] constexpr const address_v6* as_v6() const noexcept
    {
        return std::get_if<address_v6>(&value);
    }

    [[nodiscard]] constexpr std::optional<address_v4> as_v4_if_mapped() const noexcept
    {
        if (const auto* mapped = as_v4(); mapped != nullptr)
        {
            return *mapped;
        }
        if (const auto* six = as_v6(); six != nullptr)
        {
            return six->v4_mapped();
        }
        return std::nullopt;
    }

    [[nodiscard]] std::string to_string() const;

    [[nodiscard]] std::optional<std::size_t> to_chars(std::span<char> output) const noexcept;

    [[nodiscard]] static std::optional<address> from_sockaddr(const sockaddr* value, socklen_t length) noexcept;

    [[nodiscard]] bool to_sockaddr(sockaddr_storage& storage, socklen_t& length) const noexcept;

    friend constexpr bool operator==(const address& lhs, const address& rhs) noexcept
    {
        return lhs.value == rhs.value;
    }

    friend constexpr std::strong_ordering operator<=>(const address& lhs, const address& rhs) noexcept
    {
        if (lhs.value.index() != rhs.value.index())
        {
            return lhs.value.index() <=> rhs.value.index();
        }
        if (const auto* left = std::get_if<address_v4>(&lhs.value); left != nullptr)
        {
            return *left <=> *std::get_if<address_v4>(&rhs.value);
        }
        return *std::get_if<address_v6>(&lhs.value) <=> *std::get_if<address_v6>(&rhs.value);
    }

    private:

    storage value;
};

struct address_hash
{
    [[nodiscard]] std::size_t operator()(const address& value) const noexcept;
};

[[nodiscard]] std::expected<address_v4, net_errc> parse_address_v4(std::string_view text) noexcept;

[[nodiscard]] std::expected<address_v6, net_errc> parse_address_v6(std::string_view text) noexcept;

[[nodiscard]] std::expected<address, net_errc> parse_address(std::string_view text) noexcept;

[[nodiscard]] std::expected<std::vector<address>, net_errc> resolve_address(std::string_view host,
                                                                           int family = AF_UNSPEC) noexcept;

[[nodiscard]] std::expected<address, net_errc> resolve_one(std::string_view host,
                                                           int family = AF_UNSPEC) noexcept;

}

template <>
struct std::formatter<pants::address_v4> : std::formatter<std::string_view>
{
    template <typename format_context>
    typename format_context::iterator format(const pants::address_v4& value, format_context& context) const
    {
        return std::formatter<std::string_view>::format(value.to_string(), context);
    }
};

template <>
struct std::formatter<pants::address_v6> : std::formatter<std::string_view>
{
    template <typename format_context>
    typename format_context::iterator format(const pants::address_v6& value, format_context& context) const
    {
        return std::formatter<std::string_view>::format(value.to_string(), context);
    }
};

template <>
struct std::formatter<pants::address> : std::formatter<std::string_view>
{
    template <typename format_context>
    typename format_context::iterator format(const pants::address& value, format_context& context) const
    {
        return std::formatter<std::string_view>::format(value.to_string(), context);
    }
};
