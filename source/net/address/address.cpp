//
// Created by 23530 on 2026/12/05.
//
module;

#include <arpa/inet.h>
#include <netinet/in.h>
#include <sys/socket.h>

#include <array>
#include <charconv>
#include <cstddef>
#include <cstdint>
#include <expected>
#include <ostream>
#include <span>
#include <string>
#include <string_view>

module net.address;

namespace pants
{

namespace
{

[[nodiscard]] std::optional<std::size_t> copy_text(std::span<char> output, std::string_view text) noexcept
{
    if (text.size() > output.size())
    {
        return std::nullopt;
    }
    for (std::size_t index = 0; index < text.size(); ++index)
    {
        output[index] = text[index];
    }
    return text.size();
}

} // namespace

std::string address_v4::to_string() const
{
    std::array<char, max_text_length> buffer{};
    const std::optional<std::size_t> length = to_chars(buffer);
    if (!length)
    {
        return {};
    }
    return {buffer.data(), *length};
}

std::optional<std::size_t> address_v4::to_chars(std::span<char> output) const noexcept
{
    std::size_t offset = 0;
    for (std::size_t index = 0; index < octets.size(); ++index)
    {
        if (index != 0)
        {
            if (offset >= output.size())
            {
                return std::nullopt;
            }
            output[offset++] = '.';
        }
        const auto [pointer, error] = std::to_chars(output.data() + offset, output.data() + output.size(),
                                                    octets[index]);
        if (error != std::errc{})
        {
            return std::nullopt;
        }
        offset = static_cast<std::size_t>(pointer - output.data());
    }
    return offset;
}

std::string address_v6::to_string() const
{
    std::array<char, max_text_length> buffer{};
    const std::optional<std::size_t> length = to_chars(buffer);
    if (!length)
    {
        return {};
    }
    return {buffer.data(), *length};
}

std::optional<std::size_t> address_v6::to_chars(std::span<char> output) const noexcept
{
    std::array<char, INET6_ADDRSTRLEN> text{};
    if (::inet_ntop(AF_INET6, bytes.data(), text.data(), text.size()) == nullptr)
    {
        return std::nullopt;
    }
    const std::string_view address_text{text.data()};
    if (scope == 0)
    {
        return copy_text(output, address_text);
    }
    std::array<char, 16> scope_text{};
    const auto [pointer, error] = std::to_chars(scope_text.data(), scope_text.data() + scope_text.size(), scope);
    if (error != std::errc{})
    {
        return std::nullopt;
    }
    const std::string_view scope_view{scope_text.data(), static_cast<std::size_t>(pointer - scope_text.data())};
    if (address_text.size() + 1 + scope_view.size() > output.size())
    {
        return std::nullopt;
    }
    std::size_t offset = 0;
    for (const char character : address_text)
    {
        output[offset++] = character;
    }
    output[offset++] = '%';
    for (const char character : scope_view)
    {
        output[offset++] = character;
    }
    return offset;
}

std::string address::to_string() const
{
    if (const auto* four = as_v4(); four != nullptr)
    {
        return four->to_string();
    }
    if (const auto* six = as_v6(); six != nullptr)
    {
        return six->to_string();
    }
    return {};
}

std::optional<std::size_t> address::to_chars(std::span<char> output) const noexcept
{
    if (const auto* four = as_v4(); four != nullptr)
    {
        return four->to_chars(output);
    }
    if (const auto* six = as_v6(); six != nullptr)
    {
        return six->to_chars(output);
    }
    return std::nullopt;
}

std::size_t address_hash::operator()(const address& value) const noexcept
{
    std::size_t hash = 1469598103934665603ULL;
    const auto mix = [&hash](std::uint8_t byte) noexcept {
        hash ^= byte;
        hash *= 1099511628211ULL;
    };
    if (const auto* four = value.as_v4(); four != nullptr)
    {
        mix(4);
        for (const std::uint8_t byte : four->to_bytes())
        {
            mix(byte);
        }
    }
    else
    {
        mix(6);
        for (const std::uint8_t byte : value.as_v6()->to_bytes())
        {
            mix(byte);
        }
        const std::uint32_t scope = value.as_v6()->scope_id();
        for (std::size_t shift = 0; shift < 32; shift += 8)
        {
            mix(static_cast<std::uint8_t>(scope >> shift));
        }
    }
    return hash;
}

std::expected<address_v4, net_errc> parse_address_v4(std::string_view text) noexcept
{
    if (text.empty())
    {
        return std::unexpected(net_errc::empty);
    }
    const std::string address_text{text};
    std::array<std::uint8_t, 4> bytes{};
    if (::inet_pton(AF_INET, address_text.c_str(), bytes.data()) != 1)
    {
        return std::unexpected(net_errc::invalid_v4);
    }
    return address_v4{address_v4::bytes_type{bytes[0], bytes[1], bytes[2], bytes[3]}};
}

std::expected<address_v6, net_errc> parse_address_v6(std::string_view text) noexcept
{
    if (text.empty())
    {
        return std::unexpected(net_errc::empty);
    }
    std::string_view address_text = text;
    std::uint32_t scope = 0;
    if (const auto separator = text.find_last_of('%'); separator != std::string_view::npos)
    {
        address_text = text.substr(0, separator);
        const std::string_view scope_text = text.substr(separator + 1);
        if (scope_text.empty())
        {
            return std::unexpected(net_errc::invalid_scope);
        }
        const auto [pointer, error] = std::from_chars(scope_text.data(), scope_text.data() + scope_text.size(), scope);
        if (error != std::errc{} || pointer != scope_text.data() + scope_text.size())
        {
            return std::unexpected(net_errc::invalid_scope);
        }
    }
    const std::string address_copy{address_text};
    std::array<std::uint8_t, 16> bytes{};
    if (::inet_pton(AF_INET6, address_copy.c_str(), bytes.data()) != 1)
    {
        return std::unexpected(net_errc::invalid_v6);
    }
    address_v6::bytes_type octets{};
    for (std::size_t index = 0; index < octets.size(); ++index)
    {
        octets[index] = bytes[index];
    }
    return address_v6{octets, scope};
}

std::expected<address, net_errc> parse_address(std::string_view text) noexcept
{
    if (text.empty())
    {
        return std::unexpected(net_errc::empty);
    }
    if (text.find(':') != std::string_view::npos)
    {
        const std::expected<address_v6, net_errc> six = parse_address_v6(text);
        if (!six)
        {
            return std::unexpected(six.error());
        }
        return address{*six};
    }
    const std::expected<address_v4, net_errc> four = parse_address_v4(text);
    if (!four)
    {
        return std::unexpected(four.error());
    }
    return address{*four};
}

std::ostream& operator<<(std::ostream& output, const address& value)
{
    output << value.to_string();
    return output;
}

}
