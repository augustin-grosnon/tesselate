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

        void *Allocate(size_t size, size_t alignment = alignof(std::max_align_t));

        template <typename T, typename... Args>
        T *Create(Args &&... args)
        {
            void *memory = Allocate(sizeof(T), alignof(T));
            return new (memory) T(static_cast<Args &&>(args)...);
        }

        void Reset();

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

        Block *AllocateBlock(size_t minSize);

        static size_t AlignUp(size_t value, size_t alignment);
};

#endif  /* COMPILER_MEMORY_ARENA_HPP_ */
