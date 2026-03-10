#ifndef COMPILER_MEMORY_ARENA_HPP_
#define COMPILER_MEMORY_ARENA_HPP_

#include <algorithm>
#include <cstddef>
#include <memory_resource>
#include <span>
#include <string_view>
#include <type_traits>
#include <vector>

#ifdef ARENA_STATS
#include <iosfwd>
#endif

class Arena final
{
    struct alignas(32) Dtor
    {
        void (*call)(void *);
        void *object;
        Dtor *next;
    };
    static_assert(sizeof(Dtor) % alignof(Dtor) == 0, "Dtor size must be a multiple of its alignment");

    struct alignas(32) Block
    {
        std::byte *data;
        size_t used;
        size_t size;
        Block *next;
    };
    static_assert(sizeof(Block) % alignof(Block) == 0, "Block size must be a multiple of its alignment");

    public:
        struct alignas(32) Mark
        {
            Block *block;
            size_t used;
            size_t bytesAllocated;
            Dtor *dtors;
        };
        static_assert(sizeof(Mark) % alignof(Mark) == 0, "Mark size must be a multiple of its alignment");

        explicit Arena(size_t blockSize = defaultBlockSize_);
        ~Arena();
        Arena(const Arena &) = delete;
        auto operator=(const Arena &) -> Arena & = delete;
        Arena(Arena &&) = delete;
        auto operator=(Arena &&) -> Arena & = delete;

        [[nodiscard]] auto allocate(size_t size, size_t alignment = alignof(std::max_align_t)) -> void *;

        template <typename T, typename... Args>
        [[nodiscard]] auto create(Args &&... args) -> T *
        {
            static_assert(!std::is_abstract_v<T>, "Arena::create cannot construct abstract types");
            static_assert(std::is_nothrow_destructible_v<T>, "Arena-managed types must have noexcept destructors");
            void *memory = allocate(sizeof(T), alignof(T));
            T *result = new (memory) T(std::forward<Args>(args)...);
            if constexpr (!std::is_trivially_destructible_v<T>)
            {
                registerDestructor(result, [](void *p) noexcept -> auto { static_cast<T *>(p)->~T(); });
            }
            return result;
        }

        void reset();

        [[nodiscard]] auto bytesAllocated() const noexcept -> size_t;
        [[nodiscard]] auto mark() const noexcept -> Mark;
        void rollback(const Mark &m);
        [[nodiscard]] auto resource() noexcept -> std::pmr::memory_resource *;
        [[nodiscard]] auto copyStr(std::string_view sv) -> std::string_view;

        template<typename T>
            requires std::is_trivially_copyable_v<T>
        [[nodiscard]] auto copySpan(std::span<const T> src) -> std::span<const T>
        {
            if (src.empty()) { return {}; }
            T *buf = static_cast<T *>(allocate(sizeof(T) * src.size(), alignof(T)));
            std::copy(src.begin(), src.end(), buf);
            return {buf, src.size()};
        }

        template<typename T>
            requires std::is_trivially_copyable_v<T>
        [[nodiscard]] auto copyVec(const std::vector<T> &vec) -> std::span<const T>
        {
            return copySpan<T>(std::span<const T>{vec});
        }

#ifdef ARENA_STATS
        struct Stats
        {
            size_t totalBytesRequested = 0;
            size_t totalBytesConsumed  = 0;
            size_t allocationCount     = 0;
            size_t blockCount          = 0;
            size_t blockAllocCount     = 0;
            size_t peakBytesAllocated  = 0;
            size_t dtorCount           = 0;
            size_t liveBytes           = 0;
            size_t blockSize           = 0;
        };

        [[nodiscard]] auto getStats() const -> Stats;
        void printStats(std::ostream &out) const;
#endif

    private:
        struct PmrAdapter final : std::pmr::memory_resource
        {
            Arena *owner_;

            explicit PmrAdapter(Arena *owner) noexcept : owner_(owner) {}

            auto do_allocate(size_t bytes, size_t align) -> void * override // TODO: move to .cpp
            {
                return owner_->allocate(bytes, align);
            }

            void do_deallocate(void * /*ptr*/, size_t /*bytes*/, size_t /*align*/) noexcept override {} // TODO: move to .cpp

            [[nodiscard]] auto do_is_equal(const std::pmr::memory_resource &other) const noexcept -> bool override // TODO: move to .cpp
            {
                return this == &other;
            }
        };

        Block      *head_;
        Block      *tail_;
        Block      *current_;
        size_t      blockSize_;
        size_t      bytesAllocated_;
        Dtor       *dtors_;
        PmrAdapter  pmrAdapter_;

        void registerDestructor(void *obj, void (*call)(void *));
        void callDtorsUntil(const Dtor *sentinel);
        void callAndClearDtors();

        auto allocateBlock(size_t minSize) -> Block *;
        auto allocateRaw(size_t size, size_t alignment) -> void *;

        static constexpr auto alignUp(size_t value, size_t alignment) noexcept -> size_t // TODO: move to .cpp
        {
            return (value + alignment - 1) & ~(alignment - 1);
        }

        // static constexpr size_t defaultBlockSize_ = static_cast<size_t>(64 * 1024);
        static constexpr size_t defaultBlockSize_ = static_cast<size_t>(256 * 1024);

#ifdef ARENA_STATS
        Stats stats_;
#endif

#ifdef ARENA_USE_SYSTEM_ALLOC
        struct SysAlloc
        {
            void     *ptr;
            size_t    alignment;
            SysAlloc *next;
        };
        SysAlloc *sysAllocs_;
        void freeSysAllocs();
#endif
};

#endif  /* COMPILER_MEMORY_ARENA_HPP_ */
