#ifndef COMPILER_MEMORY_ARENA_HPP_
#define COMPILER_MEMORY_ARENA_HPP_

#include <cstddef>

class Arena final
{
    public:
        explicit Arena(size_t blockSize = defaultBlockSize_);
        ~Arena();
        Arena(const Arena &) = delete;
        auto operator=(const Arena &) -> Arena & = delete;
        Arena(Arena&&) = delete;
        auto operator=(Arena&&) -> Arena & = delete;

        auto allocate(size_t size, size_t alignment = alignof(std::max_align_t)) -> void *;

        template <typename T, typename... Args>
        auto create(Args &&... args) -> T *
        {
            void *memory = allocate(sizeof(T), alignof(T));
            return new (memory) T(static_cast<Args &&>(args)...);
        }

        void reset();

        [[nodiscard]] auto bytesAllocated() const -> size_t;

    private:
        struct Block
        {
            std::byte *data;
            size_t used;
            size_t size;
            Block *next;
        } __attribute__((aligned(32)));

        Block *head_;
        Block *current_;
        size_t blockSize_;
        size_t bytesAllocated_;

        auto allocateBlock(size_t minSize) -> Block *;

        static constexpr auto alignUp(size_t value, size_t alignment) noexcept -> size_t
        {
            return (value + alignment - 1) & ~(alignment - 1);
        }

        static constexpr size_t defaultBlockSize_ = static_cast<size_t>(64 * 1024);
};

#endif  /* COMPILER_MEMORY_ARENA_HPP_ */
