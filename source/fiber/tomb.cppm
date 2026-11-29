//
// Created by 23530 on 2026/11/30.
//

module;

#include <cstddef>
#include <memory>
#include <mutex>
#include <vector>

export module fiber.tomb;

import fiber;

export namespace pants
{
    // 已终止 fiber 的暂存池：send_to_tomb 收尸，resurrect 用新回调复活。
    // 复活只会重建 context，不会重新分配 fiber 对象；栈由 stack 资源池自己复用。
    // 线程安全，可以从任意线程 send / resurrect。
    class fiber_tomb final
    {
        public:

        static constexpr std::size_t default_capacity = 64;

        explicit fiber_tomb(std::size_t capacity = default_capacity) noexcept;

        fiber_tomb(const fiber_tomb&) = delete;
        fiber_tomb& operator=(const fiber_tomb&) = delete;
        fiber_tomb(fiber_tomb&&) = delete;
        fiber_tomb& operator=(fiber_tomb&&) = delete;

        // 接管一个已经终止的 fiber。不是 terminated、仍被外部引用、或池已满时直接销毁。
        void send_to_tomb(fiber::shared dead) noexcept;

        // 取一个死 fiber，用新回调复活；池里没有就新建一个。
        [[nodiscard]] fiber::shared resurrect(fiber::callback entry, const fiber::option& options = {});

        // 批量复活：一次加锁取出多个死 fiber，返回值顺序与 entries 一致。
        [[nodiscard]] std::vector<fiber::shared> resurrect_batch(std::vector<fiber::callback> entries,
                                                                 const fiber::option& options = {});

        [[nodiscard]] std::size_t size() const noexcept;

        void clear() noexcept;

        private:

        mutable std::mutex mutex;
        std::vector<fiber::shared> slots;
        std::size_t capacity;
    };
}
