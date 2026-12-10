//
// Created by 23530 on 2026/12/10.
//
module;

#include <cstddef>
#include <cstdint>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <type_traits>
#include <vector>

export module net.buffer;

export namespace pants
{

class buffer final
{
    public:

    buffer() = default;

    explicit buffer(std::size_t capacity);

    void append(const void* data, std::size_t length);

    void append(std::span<const char> data);

    void prepend(const void* data, std::size_t length);

    void prepend(std::span<const char> data);

    [[nodiscard]] std::size_t read(void* data, std::size_t length);

    [[nodiscard]] std::size_t read(std::span<char> data);

    [[nodiscard]] std::span<const char> view() const noexcept;

    [[nodiscard]] const char* data() const noexcept;

    [[nodiscard]] std::size_t size() const noexcept;

    [[nodiscard]] std::size_t capacity() const noexcept;

    [[nodiscard]] bool empty() const noexcept;

    void clear() noexcept;

    void reserve(std::size_t capacity);

    template <typename value_type>
    requires std::is_integral_v<value_type> && (!std::is_same_v<std::remove_cv_t<value_type>, bool>)
    void write_le(value_type value)
    {
        using unsigned_type = std::make_unsigned_t<value_type>;
        const unsigned_type bits = static_cast<unsigned_type>(value);
        for (std::size_t index = 0; index < sizeof(value_type); ++index)
        {
            append_byte(static_cast<char>((bits >> (8U * index)) & 0xFFU));
        }
    }

    template <typename value_type>
    requires std::is_integral_v<value_type> && (!std::is_same_v<std::remove_cv_t<value_type>, bool>)
    void write_be(value_type value)
    {
        using unsigned_type = std::make_unsigned_t<value_type>;
        const unsigned_type bits = static_cast<unsigned_type>(value);
        for (std::size_t index = 0; index < sizeof(value_type); ++index)
        {
            const std::size_t shift = 8U * (sizeof(value_type) - 1 - index);
            append_byte(static_cast<char>((bits >> shift) & 0xFFU));
        }
    }

    template <typename value_type>
    requires std::is_integral_v<value_type> && (!std::is_same_v<std::remove_cv_t<value_type>, bool>)
    [[nodiscard]] std::optional<value_type> read_le()
    {
        if (size() < sizeof(value_type))
        {
            return std::nullopt;
        }
        using unsigned_type = std::make_unsigned_t<value_type>;
        unsigned_type bits = 0;
        for (std::size_t index = 0; index < sizeof(value_type); ++index)
        {
            bits |= static_cast<unsigned_type>(static_cast<unsigned char>(storage[offset + index])) << (8U * index);
        }
        offset += sizeof(value_type);
        return static_cast<value_type>(bits);
    }

    template <typename value_type>
    requires std::is_integral_v<value_type> && (!std::is_same_v<std::remove_cv_t<value_type>, bool>)
    [[nodiscard]] std::optional<value_type> read_be()
    {
        if (size() < sizeof(value_type))
        {
            return std::nullopt;
        }
        using unsigned_type = std::make_unsigned_t<value_type>;
        unsigned_type bits = 0;
        for (std::size_t index = 0; index < sizeof(value_type); ++index)
        {
            const std::size_t shift = 8U * (sizeof(value_type) - 1 - index);
            bits |= static_cast<unsigned_type>(static_cast<unsigned char>(storage[offset + index])) << shift;
        }
        offset += sizeof(value_type);
        return static_cast<value_type>(bits);
    }

    void write_string(std::string_view text);

    [[nodiscard]] std::optional<std::string> read_string();

    private:

    void append_byte(char value);

    void compact();

    std::vector<char> storage;
    std::size_t offset{0};
};

}
