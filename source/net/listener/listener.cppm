//
// Created by 23530 on 2026/12/10.
//
module;

#include <atomic>
#include <functional>
#include <memory>
#include <optional>

#include <netinet/in.h>
#include <sys/socket.h>

export module net.listener;

import net.endpoint;
import net.socket;

export namespace pants
{

class listener final : public std::enable_shared_from_this<listener>
{
    public:

    using shared = std::shared_ptr<listener>;
    using accept_callback = std::move_only_function<void(socket::shared)>;

    listener(const listener&) = delete;
    listener& operator=(const listener&) = delete;

    ~listener() noexcept;

    [[nodiscard]] static shared create(const endpoint& address, int backlog = SOMAXCONN);

    [[nodiscard]] bool start(accept_callback callback);

    void stop() noexcept;

    [[nodiscard]] bool running() const noexcept;

    [[nodiscard]] socket::shared accept();

    [[nodiscard]] int fd() const noexcept;

    [[nodiscard]] bool is_valid() const noexcept;

    [[nodiscard]] std::optional<endpoint> local_endpoint() const;

    [[nodiscard]] bool close() noexcept;

    private:

    listener(socket::shared socket) noexcept;

    socket::shared socket_handle;
    std::atomic<bool> active{false};
};

}
