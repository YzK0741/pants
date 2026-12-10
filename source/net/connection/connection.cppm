//
// Created by 23530 on 2026/12/10.
//
module;

#include <atomic>
#include <functional>
#include <memory>
#include <optional>
#include <span>
#include <string_view>

export module net.connection;

import net.endpoint;
import net.socket;

export namespace pants
{

class connection final : public std::enable_shared_from_this<connection>
{
    public:

    using shared = std::shared_ptr<connection>;
    using message_callback = std::move_only_function<void(const shared&, std::span<const char>)>;

    connection(const connection&) = delete;
    connection& operator=(const connection&) = delete;

    ~connection() noexcept;

    [[nodiscard]] static shared create(socket::shared socket);

    void set_message_handler(message_callback handler);

    [[nodiscard]] bool start();

    [[nodiscard]] bool send(std::span<const char> data);

    [[nodiscard]] bool send(std::string_view text);

    void close() noexcept;

    [[nodiscard]] bool is_open() const noexcept;

    [[nodiscard]] int fd() const noexcept;

    [[nodiscard]] std::optional<endpoint> remote_endpoint() const;

    private:

    explicit connection(socket::shared socket) noexcept;

    socket::shared socket_handle;
    message_callback on_message;
    std::atomic<bool> open{true};
};

}
