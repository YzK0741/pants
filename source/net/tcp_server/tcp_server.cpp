//
// Created by 23530 on 2026/12/10.
//
module;

#include <memory>
#include <optional>
#include <utility>

#include <sys/socket.h>

module net.tcp_server;

import net.connection;
import net.endpoint;
import net.listener;
import net.socket;

namespace pants
{

tcp_server::tcp_server(listener::shared acceptor, connection_callback callback) noexcept
  : acceptor(std::move(acceptor))
  , on_connection(std::move(callback))
{
}

tcp_server::~tcp_server() noexcept
{
    stop();
}

tcp_server::shared tcp_server::create(const endpoint& address, connection_callback callback, int backlog)
{
    listener::shared acceptor_handle = listener::create(address, backlog);
    if (!acceptor_handle)
    {
        return nullptr;
    }
    return shared(new tcp_server(std::move(acceptor_handle), std::move(callback)));
}

bool tcp_server::start()
{
    auto self = shared_from_this();
    return acceptor->start([self](socket::shared client) {
        connection::shared peer = connection::create(std::move(client));
        if (!peer)
        {
            return;
        }
        if (self->on_connection)
        {
            self->on_connection(peer);
        }
        (void)peer->start();
    });
}

void tcp_server::stop() noexcept
{
    acceptor->stop();
}

bool tcp_server::running() const noexcept
{
    return acceptor->running();
}

std::optional<endpoint> tcp_server::local_endpoint() const
{
    return acceptor->local_endpoint();
}

}
