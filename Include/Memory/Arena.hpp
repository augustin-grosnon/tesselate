#ifndef COMPILER_MEMORY_ARENA_HPP_
#define COMPILER_MEMORY_ARENA_HPP_

#include <cstddef>
#include <cstdint>
#include <new>

class Arena final
{
    public:
        explicit Arena(size_t blockSize = 64 * 1024);

        Arena(const Arena &) = delete;
        Arena &operator=(const Arena &) = delete;

        ~Arena();

        void *allocate(size_t size, size_t alignment = alignof(std::max_align_t));

        template <typename T, typename... Args>
        T *create(Args &&... args)
        {
            void *memory = allocate(sizeof(T), alignof(T));
            return new (memory) T(static_cast<Args &&>(args)...);
        }

        void reset();

        size_t bytesAllocated() const;

    private:
        struct Block
        {
            std::byte *data;
            size_t used;
            size_t size;
            Block *next;
        };

        Block *head_;
        Block *current_;
        size_t blockSize_;
        size_t bytesAllocated_;

        Block *allocateBlock(size_t minSize);

        static constexpr size_t alignUp(size_t value, size_t alignment) noexcept
        {
            return (value + alignment - 1) & ~(alignment - 1);
        }
};

#endif  /* COMPILER_MEMORY_ARENA_HPP_ */
