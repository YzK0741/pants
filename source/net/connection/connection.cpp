//
// Created by 23530 on 2026/12/10.
//
module;

#include <atomic>
#include <cstddef>
#include <memory>
#include <optional>
#include <span>
#include <string_view>

#include <sys/socket.h>

module net.connection;

import net.endpoint;
import net.socket;
import scheduler;
import fiber;

namespace pants
{

connection::connection(socket::shared socket) noexcept
  : socket_handle(std::move(socket))
{
}

connection::~connection() noexcept
{
    close();
}

connection::shared connection::create(socket::shared socket)
{
    if (!socket)
    {
        return nullptr;
    }
    return shared(new connection(std::move(socket)));
}

void connection::set_message_handler(message_callback handler)
{
    on_message = std::move(handler);
}

bool connection::start()
{
    scheduler* const current = scheduler::get_current();
    if (current == nullptr || !open.load())
    {
        return false;
    }
    auto self = shared_from_this();
    current->add_task(std::make_shared<fiber>([self] {
        char temporary[4096];
        while (self->open.load())
        {
            const ssize_t received = self->socket_handle->recv(temporary, sizeof(temporary));
            if (received <= 0)
            {
                break;
            }
            if (self->on_message)
            {
                self->on_message(self, std::span<const char>(temporary, static_cast<std::size_t>(received)));
            }
        }
        self->close();
    }));
    return true;
}

bool connection::send(std::span<const char> data)
{
    if (!open.load())
    {
        return false;
    }
    return socket_handle->send(data) == static_cast<ssize_t>(data.size());
}

bool connection::send(std::string_view text)
{
    return send(std::span<const char>(text.data(), text.size()));
}

void connection::close() noexcept
{
    if (open.exchange(false))
    {
        (void)socket_handle->close();
    }
}

bool connection::is_open() const noexcept
{
    return open.load();
}

int connection::fd() const noexcept
{
    return socket_handle->fd();
}

std::optional<endpoint> connection::remote_endpoint() const
{
    return socket_handle->remote_endpoint();
}

}
