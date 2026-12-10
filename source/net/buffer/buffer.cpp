//
// Created by 23530 on 2026/12/10.
//
module;

#include <cstddef>
#include <cstdint>
#include <cstring>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <vector>

module net.buffer;

namespace pants
{

buffer::buffer(std::size_t capacity)
{
    storage.reserve(capacity);
}

void buffer::append(const void* data, std::size_t length)
{
    if (data == nullptr || length == 0)
    {
        return;
    }
    const auto* bytes = static_cast<const char*>(data);
    storage.insert(storage.end(), bytes, bytes + length);
}

void buffer::append(std::span<const char> data)
{
    append(data.data(), data.size());
}

void buffer::prepend(const void* data, std::size_t length)
{
    if (data == nullptr || length == 0)
    {
        return;
    }
    compact();
    const auto* bytes = static_cast<const char*>(data);
    storage.insert(storage.begin(), bytes, bytes + length);
}

void buffer::prepend(std::span<const char> data)
{
    prepend(data.data(), data.size());
}

std::size_t buffer::read(void* data, std::size_t length)
{
    const std::size_t available = size();
    const std::size_t count = length < available ? length : available;
    if (count == 0)
    {
        return 0;
    }
    std::memcpy(data, storage.data() + offset, count);
    offset += count;
    if (offset == storage.size())
    {
        storage.clear();
        offset = 0;
    }
    return count;
}

std::size_t buffer::read(std::span<char> data)
{
    return read(data.data(), data.size());
}

std::span<const char> buffer::view() const noexcept
{
    return {storage.data() + offset, size()};
}

const char* buffer::data() const noexcept
{
    return storage.data() + offset;
}

std::size_t buffer::size() const noexcept
{
    return storage.size() - offset;
}

std::size_t buffer::capacity() const noexcept
{
    return storage.capacity();
}

bool buffer::empty() const noexcept
{
    return size() == 0;
}

void buffer::clear() noexcept
{
    storage.clear();
    offset = 0;
}

void buffer::reserve(std::size_t capacity)
{
    storage.reserve(capacity);
}

void buffer::write_string(std::string_view text)
{
    write_le<std::uint32_t>(static_cast<std::uint32_t>(text.size()));
    append(text.data(), text.size());
}

std::optional<std::string> buffer::read_string()
{
    if (size() < sizeof(std::uint32_t))
    {
        return std::nullopt;
    }
    std::uint32_t length = 0;
    for (std::size_t index = 0; index < sizeof(std::uint32_t); ++index)
    {
        length |= static_cast<std::uint32_t>(static_cast<unsigned char>(storage[offset + index])) << (8U * index);
    }
    if (size() - sizeof(std::uint32_t) < length)
    {
        return std::nullopt;
    }
    offset += sizeof(std::uint32_t);
    std::string result(storage.data() + offset, length);
    offset += length;
    if (offset == storage.size())
    {
        storage.clear();
        offset = 0;
    }
    return result;
}

void buffer::append_byte(char value)
{
    storage.push_back(value);
}

void buffer::compact()
{
    if (offset == 0)
    {
        return;
    }
    storage.erase(storage.begin(), storage.begin() + static_cast<std::ptrdiff_t>(offset));
    offset = 0;
}

}
