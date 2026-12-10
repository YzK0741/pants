//
// Created by 23530 on 2026/12/10.
//
module;

#include <cstdint>
#include <memory>
#include <optional>
#include <span>
#include <type_traits>

#include <netinet/in.h>
#include <openssl/ssl.h>
#include <sys/socket.h>
#include <sys/uio.h>

export module net.socket;

import net.endpoint;

export namespace pants
{

class socket final : public std::enable_shared_from_this<socket>
{
    public:

    using shared = std::shared_ptr<socket>;

    enum class transport : int
    {
        stream = SOCK_STREAM,
        datagram = SOCK_DGRAM,
    };

    socket(const socket&) = delete;
    socket& operator=(const socket&) = delete;
    socket(socket&&) = delete;
    socket& operator=(socket&&) = delete;

    ~socket() noexcept;

    [[nodiscard]] static shared create(int family, transport kind, int protocol = 0);
    [[nodiscard]] static shared create_tcp();
    [[nodiscard]] static shared create_tcp6();
    [[nodiscard]] static shared create_udp();
    [[nodiscard]] static shared create_udp6();

    [[nodiscard]] int fd() const noexcept;
    [[nodiscard]] bool is_valid() const noexcept;

    [[nodiscard]] bool bind(const endpoint& address);
    [[nodiscard]] bool listen(int backlog = SOMAXCONN);
    [[nodiscard]] shared accept();
    [[nodiscard]] bool connect(const endpoint& address, std::uint64_t timeout_ms = 0);
    [[nodiscard]] bool reconnect(std::uint64_t timeout_ms = 0);
    [[nodiscard]] bool close() noexcept;
    [[nodiscard]] bool shutdown(int direction = SHUT_RDWR);

    [[nodiscard]] bool set_send_timeout(std::uint64_t milliseconds);
    [[nodiscard]] bool set_recv_timeout(std::uint64_t milliseconds);
    [[nodiscard]] std::uint64_t send_timeout() const noexcept;
    [[nodiscard]] std::uint64_t recv_timeout() const noexcept;

    [[nodiscard]] bool get_option(int level, int option, void* value, socklen_t* length) const;
    [[nodiscard]] bool set_option(int level, int option, const void* value, socklen_t length);

    template <typename value_type>
    requires std::is_trivially_copyable_v<value_type>
    [[nodiscard]] bool get_option(int level, int option, value_type& value) const
    {
        socklen_t length = sizeof(value_type);
        return get_option(level, option, &value, &length);
    }

    template <typename value_type>
    requires std::is_trivially_copyable_v<value_type>
    [[nodiscard]] bool set_option(int level, int option, const value_type& value)
    {
        return set_option(level, option, &value, sizeof(value_type));
    }

    [[nodiscard]] ssize_t send(const void* data, std::size_t length, int flags = 0);
    [[nodiscard]] ssize_t send(std::span<const char> data, int flags = 0);
    [[nodiscard]] ssize_t send(const iovec* buffers, std::size_t count, int flags = 0);

    [[nodiscard]] ssize_t recv(void* data, std::size_t length, int flags = 0);
    [[nodiscard]] ssize_t recv(std::span<char> data, int flags = 0);
    [[nodiscard]] ssize_t recv(iovec* buffers, std::size_t count, int flags = 0);

    [[nodiscard]] std::optional<endpoint> local_endpoint() const;
    [[nodiscard]] std::optional<endpoint> remote_endpoint() const;

    [[nodiscard]] SSL* tls_handle() const noexcept;
    void set_tls_handle(SSL* handle) noexcept;
    [[nodiscard]] bool tls_enabled() const noexcept;

    private:

    socket(int descriptor, int family, transport kind) noexcept;

    int descriptor{-1};
    int address_family{0};
    transport socket_kind{transport::stream};
    SSL* ssl{nullptr};
    std::uint64_t send_timeout_ms{0};
    std::uint64_t recv_timeout_ms{0};
    std::optional<endpoint> remote{};
};

}
