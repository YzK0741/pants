//
// Created by 23530 on 2026/12/10.
//
module;

#include <functional>
#include <memory>
#include <optional>

#include <sys/socket.h>

export module net.tcp_server;

import net.connection;
import net.endpoint;
import net.listener;
import net.socket;

export namespace pants
{

class tcp_server final : public std::enable_shared_from_this<tcp_server>
{
    public:

    using shared = std::shared_ptr<tcp_server>;
    using connection_callback = std::move_only_function<void(connection::shared)>;

    tcp_server(const tcp_server&) = delete;
    tcp_server& operator=(const tcp_server&) = delete;

    ~tcp_server() noexcept;

    [[nodiscard]] static shared create(const endpoint& address, connection_callback callback,
                                       int backlog = SOMAXCONN);

    [[nodiscard]] bool start();

    void stop() noexcept;

    [[nodiscard]] bool running() const noexcept;

    [[nodiscard]] std::optional<endpoint> local_endpoint() const;

    private:

    tcp_server(listener::shared acceptor, connection_callback callback) noexcept;

    listener::shared acceptor;
    connection_callback on_connection;
};

}
