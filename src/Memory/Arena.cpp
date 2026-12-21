#include "tesselate/Memory/Arena.hpp"

#include <algorithm>
#include <bit>
#include <cassert>
#include <cstddef>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <memory>
#include <memory_resource>
#include <new>
#include <string_view>
#include <utility>

auto Arena::PmrAdapter::do_allocate(
    size_t bytes, size_t align
) -> void*
{
    return owner_->allocate(bytes, align);
}

void Arena::PmrAdapter::do_deallocate(
    void* /*ptr*/, size_t /*bytes*/, size_t /*align*/
) noexcept
{
}

auto Arena::PmrAdapter::do_is_equal(
    const std::pmr::memory_resource& other
) const noexcept -> bool
{
    return this == &other;
}

Arena::Arena(
    size_t blockSize
)
    : blockSize_(blockSize)
    , pmrAdapter_(this)
#ifdef ARENA_USE_SYSTEM_ALLOC
    , sysAllocs_(nullptr)
#endif
{
    assert(blockSize_ > 0 && "Arena block size must be greater than zero");
#ifndef ARENA_USE_SYSTEM_ALLOC
    head_ = allocateBlock(blockSize_);
    tail_ = head_;
    assert(head_ != nullptr && "Arena must allocate an initial block");
    assert(tail_ == head_ && "Arena tail must initially match the head block");
#endif
}

Arena::~Arena()
{

    callAndClearDtors();

#ifdef ARENA_USE_SYSTEM_ALLOC
    freeSysAllocs();
#else
    for (Block *block = head_, *next{}; block != nullptr; block = next)
    {
        next = block->next;
        std::free(block->data);
        ::operator delete(block, std::align_val_t(alignof(Block)));
    }
    head_ = nullptr;
    tail_ = nullptr;
#endif
}

auto Arena::allocateRaw(
    size_t size, size_t alignment
) -> void*
{
#ifdef ARENA_USE_SYSTEM_ALLOC
    void* p = ::operator new(size, std::align_val_t(alignment));

    auto* sa = static_cast<SysAlloc*>(std::malloc(sizeof(SysAlloc)));
    if (sa == nullptr)
    {
        std::abort();
    }
    sa->ptr = p;
    sa->alignment = alignment;
    sa->next = std::exchange(sysAllocs_, sa);

    return p;

#else

    assert(tail_ != nullptr && "Arena must have a block before allocating");
    assert(tail_->data != nullptr && "Arena block data must be allocated");

    size_t space = tail_->size - tail_->used;
    void* alignedPtr = tail_->data + tail_->used;
    void* aligned = std::align(alignment, size, alignedPtr, space);

    if (aligned == nullptr) [[unlikely]]
    {
        allocateBlock(std::max(blockSize_, size + alignment));

        space = tail_->size;
        alignedPtr = tail_->data;
        aligned = std::align(alignment, size, alignedPtr, space);

        if (aligned == nullptr) [[unlikely]]
        {
            std::abort();
        }
    }

    const size_t newUsed = tail_->size - space + size;
    tail_->used = newUsed;

    return aligned;
#endif
}

auto Arena::allocate(
    size_t size, size_t alignment
) -> void*
{
    if (alignment == 0) [[unlikely]]
    {
        alignment = alignof(std::max_align_t);
    }

    assert(std::has_single_bit(alignment) && "Arena allocation alignment must be a power of two");

    return allocateRaw(size, alignment);
}

void Arena::registerDestructor(
    void* obj, void (*call)(void*)
)
{
    assert(obj != nullptr && "Arena destructor registration requires a valid object pointer");
    assert(call != nullptr && "Arena destructor registration requires a valid destructor callback");
#ifdef ARENA_USE_SYSTEM_ALLOC
    auto* d = static_cast<Dtor*>(std::malloc(sizeof(Dtor)));
    if (d == nullptr)
    {
        std::abort();
    }
#else
    auto* d = static_cast<Dtor*>(allocateRaw(sizeof(Dtor), alignof(Dtor)));
#endif

    d->call = call;
    d->object = obj;
    d->next = std::exchange(dtors_, d);
}

void Arena::callDtorsUntil(
    const Dtor* sentinel
)
{
    while (dtors_ != sentinel)
    {
        assert(
            dtors_ != nullptr && "Arena destructor list must be valid while unwinding destructors"
        );
        const Dtor* d = std::exchange(dtors_, dtors_->next);
        d->call(d->object);
#ifdef ARENA_USE_SYSTEM_ALLOC
        std::free(const_cast<Dtor*>(d));
#endif
    }
}

void Arena::callAndClearDtors()
{
    callDtorsUntil(nullptr);
}

auto Arena::resource() noexcept -> std::pmr::memory_resource*
{
    return &pmrAdapter_;
}

auto Arena::copyStr(
    std::string_view sv
) -> std::string_view
{
    if (sv.empty())
    {
        return {};
    }
    auto* buf = static_cast<char*>(allocate(sv.size() + 1, alignof(char)));
    std::memcpy(buf, sv.data(), sv.size());
    buf[sv.size()] = '\0';
    return {buf, sv.size()};
}

auto Arena::allocateBlock(
    size_t minSize
) -> Arena::Block*
{
    assert(minSize > 0 && "Arena block allocation requires a positive minimum size");
    const size_t size = std::max(blockSize_, minSize);

    auto* block =
        static_cast<Block*>(::operator new(sizeof(Block), std::align_val_t(alignof(Block))));
    if (block == nullptr)
    {
        std::abort();
    }

    constexpr size_t maxArenaAlignment = 64;
    const size_t dataSize = (size + maxArenaAlignment - 1) & ~(maxArenaAlignment - 1);
    assert(dataSize >= size && "Arena block storage size must cover the requested block size");
    assert(
        dataSize % maxArenaAlignment == 0 &&
        "Arena block storage size must preserve aligned_alloc alignment"
    );

    auto* data = static_cast<std::byte*>(std::aligned_alloc(maxArenaAlignment, dataSize));
    if (data == nullptr)
    {
        ::operator delete(block, std::align_val_t(alignof(Block)));
        std::abort();
    }

    *block = {.data = data, .used = 0, .size = dataSize, .next = nullptr};

    if (tail_ != nullptr)
    {
        tail_->next = block;
    }
    else
    {
        head_ = block;
    }
    tail_ = block;

    return block;
}

#ifdef ARENA_USE_SYSTEM_ALLOC

void Arena::freeSysAllocs()
{
    for (SysAlloc *a = sysAllocs_, *next = nullptr; a != nullptr; a = next)
    {
        next = a->next;
        ::operator delete(a->ptr, std::align_val_t(a->alignment));
        std::free(a);
    }
    sysAllocs_ = nullptr;
}

#endif
