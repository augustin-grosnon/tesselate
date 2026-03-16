#include "Memory/Arena.hpp"
#include <algorithm>
#include <cstddef>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <memory>
#include <memory_resource>
#include <new>
#include <string_view>
#include <utility>

#ifdef ARENA_STATS
#include <iomanip>
#include <ostream>
#include <format>
#include <iostream>
#endif

auto Arena::PmrAdapter::do_allocate(size_t bytes, size_t align) -> void *
{
    return owner_->allocate(bytes, align);
}

void Arena::PmrAdapter::do_deallocate(void * /*ptr*/, size_t /*bytes*/, size_t /*align*/) noexcept
{
}

auto Arena::PmrAdapter::do_is_equal(const std::pmr::memory_resource &other) const noexcept -> bool
{
    return this == &other;
}

Arena::Arena(size_t blockSize)
    : head_(nullptr)
    , tail_(nullptr)
    , current_(nullptr)
    , blockSize_(blockSize)
    , bytesAllocated_(0)
    , dtors_(nullptr)
    , pmrAdapter_(this)
#ifdef ARENA_USE_SYSTEM_ALLOC
    , sysAllocs_(nullptr)
#endif
{
#ifndef ARENA_USE_SYSTEM_ALLOC
    head_ = allocateBlock(blockSize_); // ! allocating without all fields initialized -> should be safe in this context
    tail_ = head_;
    current_ = head_;
#endif

#ifdef ARENA_LOG
    std::cerr << std::format("[ARENA INIT] blockSize={}  sysAlloc={}  stats={}\n",
                             blockSize_,
#ifdef ARENA_USE_SYSTEM_ALLOC
                             "yes",
#else
                             "no",
#endif
#ifdef ARENA_STATS
                             "yes"
#else
                             "no"
#endif
    );
#endif
}

Arena::~Arena()
{
#ifdef ARENA_LOG
    std::cerr << std::format("[ARENA DTOR] bytesAllocated={}\n", bytesAllocated_);
#endif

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
    current_ = nullptr;
#endif
}

auto Arena::allocateRaw(size_t size, size_t alignment) -> void *
{
#ifdef ARENA_USE_SYSTEM_ALLOC
    void *p = ::operator new(size, std::align_val_t(alignment));

    auto *sa = static_cast<SysAlloc *>(std::malloc(sizeof(SysAlloc)));
    if (sa == nullptr) { std::abort(); }
    sa->ptr = p;
    sa->alignment = alignment;
    sa->next = std::exchange(sysAllocs_, sa);

    bytesAllocated_ += size;

#ifdef ARENA_STATS
    stats_.totalBytesConsumed += size;
    stats_.peakBytesAllocated = std::max(bytesAllocated_, stats_.peakBytesAllocated);
#endif

#ifdef ARENA_LOG
        std::cerr << std::format("[ARENA ALLOC] size={:<6} align={:<4} ptr={}  (sys)\n", size, alignment, p);
#endif

    return p;

#else

    std::byte *ptr = current_->data + current_->used;
    size_t space = current_->size - current_->used;

    void *alignedPtr = static_cast<void *>(ptr);
    void *aligned = std::align(alignment, size, alignedPtr, space);

    if (aligned == nullptr) [[unlikely]]
    {
        if (current_->next != nullptr)
        {
            current_ = current_->next;
        }
        else
        {
            current_ = allocateBlock(std::max(blockSize_, size + alignment));
        }

        ptr = current_->data;
        space = current_->size;
        alignedPtr = static_cast<void *>(ptr);
        aligned = std::align(alignment, size, alignedPtr, space);

        if (aligned == nullptr) [[unlikely]]
        {
            std::abort();
        }
    }

    const size_t newUsed = current_->size - space + size;
#ifdef ARENA_STATS
    const size_t consumed = newUsed - current_->used;
    stats_.totalBytesConsumed += consumed;
#endif
    current_->used   = newUsed;
    bytesAllocated_ += size;

#ifdef ARENA_STATS
    stats_.peakBytesAllocated = std::max(bytesAllocated_, stats_.peakBytesAllocated);
#endif

#ifdef ARENA_LOG
    std::cerr << std::format("[ARENA ALLOC] size={:<6} align={:<4} ptr={}  block_used={}/{}\n",
                             size, alignment, aligned, current_->used, current_->size);
#endif

    return aligned;
#endif
}

auto Arena::allocate(size_t size, size_t alignment) -> void *
{
    if (alignment == 0) [[unlikely]]
    {
        alignment = alignof(std::max_align_t);
    }

#ifdef ARENA_STATS
    stats_.totalBytesRequested += size;
    ++stats_.allocationCount;
#endif

    return allocateRaw(size, alignment);
}

void Arena::reset()
{
#ifdef ARENA_LOG
    std::cerr << std::format("[ARENA RESET] bytesAllocated={}\n", bytesAllocated_);
#endif

    callAndClearDtors();

#ifdef ARENA_USE_SYSTEM_ALLOC
    freeSysAllocs();
#else
    for (Block *block = head_; block != nullptr; block = block->next)
    {
        block->used = 0;
    }
    current_ = head_;
#endif

    bytesAllocated_ = 0;

#ifdef ARENA_STATS
    stats_.blockCount = 0;
    for (Block *b = head_; b != nullptr; b = b->next)
    {
        ++stats_.blockCount;
    }
    stats_.dtorCount = 0;
#endif
}

auto Arena::bytesAllocated() const noexcept -> size_t
{
    return bytesAllocated_;
}

void Arena::registerDestructor(void *obj, void (*call)(void *))
{
#ifdef ARENA_USE_SYSTEM_ALLOC
    auto *d = static_cast<Dtor *>(std::malloc(sizeof(Dtor)));
    if (d == nullptr) { std::abort(); }
#else
    auto *d = static_cast<Dtor *>(allocateRaw(sizeof(Dtor), alignof(Dtor)));
#endif

    d->call = call;
    d->object = obj;
    d->next = std::exchange(dtors_, d);

#ifdef ARENA_STATS
    ++stats_.dtorCount;
#endif
#ifdef ARENA_LOG
    std::cerr << std::format("[ARENA DTOR+] registered dtor for {}\n", obj);
#endif
}

void Arena::callDtorsUntil(const Dtor *sentinel)
{
    while (dtors_ != sentinel)
    {
        Dtor *d = std::exchange(dtors_, dtors_->next);
        d->call(d->object);
#ifdef ARENA_USE_SYSTEM_ALLOC
        std::free(d);
#endif
    }
}

void Arena::callAndClearDtors()
{
    callDtorsUntil(nullptr);
}

auto Arena::mark() const noexcept -> Arena::Mark
{
    return {
        .block = current_,
        .used = (current_ != nullptr ? current_->used : 0),
        .bytesAllocated = bytesAllocated_,
        .dtors = dtors_,
    };
}

void Arena::rollback([[maybe_unused]] const Arena::Mark &m)
{
#ifndef ARENA_USE_SYSTEM_ALLOC
    callDtorsUntil(m.dtors);

    if (m.block != nullptr)
    {
        m.block->used = m.used;
        for (Block *b = m.block->next; b != nullptr; b = b->next)
        {
            b->used = 0;
        }
        current_ = m.block;
    }

    bytesAllocated_ = m.bytesAllocated;
#endif
}

auto Arena::resource() noexcept -> std::pmr::memory_resource *
{
    return &pmrAdapter_;
}

auto Arena::copyStr(std::string_view sv) -> std::string_view
{
    if (sv.empty())
    {
        return {};
    }
    auto *buf = static_cast<char *>(allocate(sv.size() + 1, alignof(char)));
    std::memcpy(buf, sv.data(), sv.size());
    buf[sv.size()] = '\0';
    return {buf, sv.size()};
}

auto Arena::allocateBlock(size_t minSize) -> Arena::Block *
{
    const size_t size = std::max(blockSize_, minSize);

    auto *block = static_cast<Block *>(
        ::operator new(sizeof(Block), std::align_val_t(alignof(Block)))
    );
    if (block == nullptr) { std::abort(); }

    constexpr size_t MaxArenaAlignment = 64;
    const size_t dataSize = (size + MaxArenaAlignment - 1) & ~(MaxArenaAlignment - 1);

    auto *data = static_cast<std::byte *>(
        std::aligned_alloc(MaxArenaAlignment, dataSize)
    );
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

#ifdef ARENA_STATS
    ++stats_.blockCount;
    ++stats_.blockAllocCount;
#endif
#ifdef ARENA_LOG
    std::cerr << std::format("[ARENA BLOCK] allocated block #%zu  size=%zu\n",
#ifdef ARENA_STATS
                             stats_.blockAllocCount,
#else
                             static_cast<size_t>(0),
#endif
                             dataSize
    );
#endif

    return block;
}

#ifdef ARENA_STATS

auto Arena::getStats() const -> Arena::Stats
{
    Stats s = stats_;
    s.liveBytes = bytesAllocated_;
    s.blockSize = blockSize_;
    return s;
}

void Arena::printStats(std::ostream &out) const // TODO: check if we should remove it as we have other tools to do the exact same supposedly
{
    const auto  &s = stats_;
    const size_t padding = (s.totalBytesConsumed >= bytesAllocated_)
                            ? s.totalBytesConsumed - bytesAllocated_
                            : 0;
    const double padPct = (s.totalBytesConsumed > 0)
                           ? 100.0 * static_cast<double>(padding)
                           / static_cast<double>(s.totalBytesConsumed)
                           : 0.0;
    const size_t capacity = s.blockCount * blockSize_;
    const double utilPct = (capacity > 0)
                            ? 100.0 * static_cast<double>(s.totalBytesConsumed)
                            / static_cast<double>(capacity)
                            : 0.0;
    const double avgAlloc = (s.allocationCount > 0)
                             ? static_cast<double>(s.totalBytesRequested)
                             / static_cast<double>(s.allocationCount)
                             : 0.0;

    out << "┌─────────────────────────────────────────────────┐\n"
#ifdef ARENA_USE_SYSTEM_ALLOC
        << "│     System Allocator Statistics (via Arena)     │\n"
#else
        << "│             Arena Memory Statistics             │\n"
#endif
        << "├─────────────────────────────────────┬───────────┤\n";

    auto row = [&](const char *label, size_t value)
    {
        out << "│  " << std::left << std::setw(35) << label
            << "│ " << std::right << std::setw(9) << value << " │\n";
    };
    auto rowf = [&](const char *label, double value, int prec = 2)
    {
        out << "│  " << std::left << std::setw(35) << label
            << "│ " << std::right << std::setw(8) << std::fixed
            << std::setprecision(prec) << value << "% │\n";
    };
    auto rowdbl = [&](const char *label, double value, int prec = 1)
    {
        out << "│  " << std::left << std::setw(35) << label
            << "│ " << std::right << std::setw(8) << std::fixed
            << std::setprecision(prec) << value << "  │\n";
    };

    row("Allocations", s.allocationCount);
    row("Bytes requested", s.totalBytesRequested);
    row("Bytes consumed (w/ padding)", s.totalBytesConsumed);
    row("Padding overhead (B)", padding);
    rowf("Padding overhead", padPct);
    row("Peak bytes allocated", s.peakBytesAllocated);
    row("Live bytes allocated", bytesAllocated_);
    row("Blocks (current)", s.blockCount);
    row("Total block allocs", s.blockAllocCount);
    row("Block size (B)", blockSize_);
    rowf("Block utilization", utilPct);
    rowdbl("Avg allocation size (B)", avgAlloc);
    row("Dtors registered (live)", s.dtorCount);

    out << "└─────────────────────────────────────┴───────────┘\n";
}

#endif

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
    bytesAllocated_ = 0;
}

#endif
