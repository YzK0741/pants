//
// Created by 23530 on 2026/12/10.
//
module;

#include <arpa/inet.h>
#include <netinet/in.h>
#include <sys/socket.h>
#include <sys/time.h>
#include <sys/uio.h>
#include <unistd.h>

#include <cerrno>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <memory>
#include <optional>
#include <span>

#include <openssl/ssl.h>

module net.socket;

import net.endpoint;
import hook;

namespace pants
{

namespace
{

[[nodiscard]] timeval to_timeval(std::uint64_t milliseconds) noexcept
{
    timeval value{};
    value.tv_sec = static_cast<time_t>(milliseconds / 1000);
    value.tv_usec = static_cast<suseconds_t>((milliseconds % 1000) * 1000);
    return value;
}

[[nodiscard]] std::uint64_t to_milliseconds(const timeval& value) noexcept
{
    return static_cast<std::uint64_t>(value.tv_sec) * 1000 + static_cast<std::uint64_t>(value.tv_usec) / 1000;
}

} // namespace

socket::~socket() noexcept
{
    (void)close();
}

socket::socket(int descriptor, int family, transport kind) noexcept
  : descriptor(descriptor)
  , address_family(family)
  , socket_kind(kind)
{
}

socket::shared socket::create(int family, transport kind, int protocol)
{
    const int descriptor = ::socket(family, static_cast<int>(kind), protocol);
    if (descriptor < 0)
    {
        return nullptr;
    }
    return shared(new socket(descriptor, family, kind));
}

socket::shared socket::create_tcp()
{
    return create(AF_INET, transport::stream, 0);
}

socket::shared socket::create_tcp6()
{
    return create(AF_INET6, transport::stream, 0);
}

socket::shared socket::create_udp()
{
    return create(AF_INET, transport::datagram, 0);
}

socket::shared socket::create_udp6()
{
    return create(AF_INET6, transport::datagram, 0);
}

int socket::fd() const noexcept
{
    return descriptor;
}

bool socket::is_valid() const noexcept
{
    return descriptor >= 0;
}

bool socket::bind(const endpoint& address)
{
    return ::bind(descriptor, address.data(), address.size()) == 0;
}

bool socket::listen(int backlog)
{
    return ::listen(descriptor, backlog) == 0;
}

socket::shared socket::accept()
{
    sockaddr_storage storage{};
    socklen_t length = sizeof(storage);
    const int client = ::accept(descriptor, reinterpret_cast<sockaddr*>(&storage), &length);
    if (client < 0)
    {
        return nullptr;
    }
    return shared(new socket(client, storage.ss_family, socket_kind));
}

bool socket::connect(const endpoint& address, std::uint64_t timeout_ms)
{
    remote = address;
    if (timeout_ms != 0)
    {
        const int result = connect_with_timeout(descriptor, address.data(), address.size(), timeout_ms);
        return result == 0;
    }
    const int result = ::connect(descriptor, address.data(), address.size());
    return result == 0;
}

bool socket::reconnect(std::uint64_t timeout_ms)
{
    if (!remote)
    {
        return false;
    }
    return connect(*remote, timeout_ms);
}

bool socket::close() noexcept
{
    if (descriptor < 0)
    {
        return true;
    }
    if (ssl != nullptr)
    {
        ::SSL_shutdown(ssl);
        ssl = nullptr;
    }
    const bool closed = ::close(descriptor) == 0;
    descriptor = -1;
    return closed;
}

bool socket::shutdown(int direction)
{
    return ::shutdown(descriptor, direction) == 0;
}

bool socket::set_send_timeout(std::uint64_t milliseconds)
{
    const timeval value = to_timeval(milliseconds);
    if (!set_option(SOL_SOCKET, SO_SNDTIMEO, value))
    {
        return false;
    }
    send_timeout_ms = milliseconds;
    return true;
}

bool socket::set_recv_timeout(std::uint64_t milliseconds)
{
    const timeval value = to_timeval(milliseconds);
    if (!set_option(SOL_SOCKET, SO_RCVTIMEO, value))
    {
        return false;
    }
    recv_timeout_ms = milliseconds;
    return true;
}

std::uint64_t socket::send_timeout() const noexcept
{
    return send_timeout_ms;
}

std::uint64_t socket::recv_timeout() const noexcept
{
    return recv_timeout_ms;
}

bool socket::get_option(int level, int option, void* value, socklen_t* length) const
{
    return ::getsockopt(descriptor, level, option, value, length) == 0;
}

bool socket::set_option(int level, int option, const void* value, socklen_t length)
{
    return ::setsockopt(descriptor, level, option, value, length) == 0;
}

ssize_t socket::send(const void* data, std::size_t length, int flags)
{
    if (ssl != nullptr)
    {
        const int written = ::SSL_write(ssl, data, static_cast<int>(length));
        return written <= 0 ? -1 : static_cast<ssize_t>(written);
    }
    return ::send(descriptor, data, length, flags);
}

ssize_t socket::send(std::span<const char> data, int flags)
{
    return send(data.data(), data.size(), flags);
}

ssize_t socket::send(const iovec* buffers, std::size_t count, int flags)
{
    if (ssl == nullptr)
    {
        msghdr message{};
        message.msg_iov = const_cast<iovec*>(buffers);
        message.msg_iovlen = count;
        return ::sendmsg(descriptor, &message, flags);
    }
    ssize_t total = 0;
    for (std::size_t index = 0; index < count; ++index)
    {
        const ssize_t written = send(buffers[index].iov_base, buffers[index].iov_len, flags);
        if (written < 0)
        {
            return -1;
        }
        total += written;
    }
    return total;
}

ssize_t socket::recv(void* data, std::size_t length, int flags)
{
    if (ssl != nullptr)
    {
        const int read = ::SSL_read(ssl, data, static_cast<int>(length));
        return read <= 0 ? -1 : static_cast<ssize_t>(read);
    }
    return ::recv(descriptor, data, length, flags);
}

ssize_t socket::recv(std::span<char> data, int flags)
{
    return recv(data.data(), data.size(), flags);
}

ssize_t socket::recv(iovec* buffers, std::size_t count, int flags)
{
    if (ssl == nullptr)
    {
        msghdr message{};
        message.msg_iov = buffers;
        message.msg_iovlen = count;
        return ::recvmsg(descriptor, &message, flags);
    }
    ssize_t total = 0;
    for (std::size_t index = 0; index < count; ++index)
    {
        const ssize_t read = recv(buffers[index].iov_base, buffers[index].iov_len, flags);
        if (read < 0)
        {
            return -1;
        }
        total += read;
    }
    return total;
}

std::optional<endpoint> socket::local_endpoint() const
{
    sockaddr_storage storage{};
    socklen_t length = sizeof(storage);
    if (::getsockname(descriptor, reinterpret_cast<sockaddr*>(&storage), &length) != 0)
    {
        return std::nullopt;
    }
    return endpoint::from_sockaddr(reinterpret_cast<const sockaddr*>(&storage), length);
}

std::optional<endpoint> socket::remote_endpoint() const
{
    sockaddr_storage storage{};
    socklen_t length = sizeof(storage);
    if (::getpeername(descriptor, reinterpret_cast<sockaddr*>(&storage), &length) != 0)
    {
        return std::nullopt;
    }
    return endpoint::from_sockaddr(reinterpret_cast<const sockaddr*>(&storage), length);
}

SSL* socket::tls_handle() const noexcept
{
    return ssl;
}

void socket::set_tls_handle(SSL* handle) noexcept
{
    ssl = handle;
}

bool socket::tls_enabled() const noexcept
{
    return ssl != nullptr;
}

}
