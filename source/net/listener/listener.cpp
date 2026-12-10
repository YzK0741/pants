//
// Created by 23530 on 2026/12/10.
//
module;

#include <atomic>
#include <memory>
#include <optional>
#include <utility>

#include <netinet/in.h>
#include <sys/socket.h>

module net.listener;

import net.endpoint;
import net.socket;
import scheduler;
import fiber;
import iomanager;

namespace pants
{

listener::listener(socket::shared socket) noexcept
  : socket_handle(std::move(socket))
{
}

listener::~listener() noexcept
{
    (void)close();
}

bool listener::start(accept_callback callback)
{
    if (!callback)
    {
        return false;
    }
    if (active.exchange(true))
    {
        return false;
    }
    scheduler* const current = scheduler::get_current();
    if (current == nullptr || iomanager::get_current() == nullptr)
    {
        active.store(false);
        return false;
    }
    auto self = shared_from_this();
    current->add_task(std::make_shared<fiber>([self, callback = std::move(callback)]() mutable {
        while (self->active.load())
        {
            socket::shared client = self->accept();
            if (!client)
            {
                if (!self->active.load())
                {
                    break;
                }
                continue;
            }
            callback(std::move(client));
        }
    }));
    return true;
}

void listener::stop() noexcept
{
    if (!active.exchange(false))
    {
        return;
    }
    (void)close();
}

bool listener::running() const noexcept
{
    return active.load();
}

listener::shared listener::create(const endpoint& address, int backlog)
{
    const int family = address.addr().is_v4() ? AF_INET : AF_INET6;
    socket::shared bound = socket::create(family, socket::transport::stream);
    if (!bound)
    {
        return nullptr;
    }
    const int reuse = 1;
    (void)bound->set_option(SOL_SOCKET, SO_REUSEADDR, reuse);
    if (!bound->bind(address) || !bound->listen(backlog))
    {
        (void)bound->close();
        return nullptr;
    }
    return shared(new listener(std::move(bound)));
}

socket::shared listener::accept()
{
    return socket_handle->accept();
}

int listener::fd() const noexcept
{
    return socket_handle->fd();
}

bool listener::is_valid() const noexcept
{
    return socket_handle != nullptr && socket_handle->is_valid();
}

std::optional<endpoint> listener::local_endpoint() const
{
    return socket_handle->local_endpoint();
}

bool listener::close() noexcept
{
    return socket_handle->close();
}

}
