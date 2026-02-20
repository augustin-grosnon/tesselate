#include "Arena.hpp"

#include <algorithm>
#include <cstddef>
#include <cstdlib>
#include <memory>
#include <new>

Arena::Arena(size_t blockSize)
    : head_(nullptr),
      current_(nullptr),
      blockSize_(blockSize),
      bytesAllocated_(0)
{
    head_ = allocateBlock(blockSize_); // ! allocating without all fields initialized
    current_ = head_;
}

Arena::~Arena()
{
    for (Block *block = head_, *next{}; block != nullptr; block = next)
    {
        next = block->next;
        std::free(block->data);
        ::operator delete(block, std::align_val_t(alignof(Block)));
    }
}

auto Arena::allocate(size_t size, size_t alignment) -> void *
{
    if (alignment == 0)
    {
        alignment = alignof(std::max_align_t);
    }

    std::byte *ptr = current_->data + current_->used;
    size_t space = current_->size - current_->used;

    void *alignedPtr = ptr;
    void *aligned = std::align(alignment, size, alignedPtr, space);

    if (aligned == nullptr)
    {
        current_ = allocateBlock(std::max(blockSize_, size + alignment));

        ptr = current_->data;
        space = current_->size;

        alignedPtr = ptr;
        aligned = std::align(alignment, size, alignedPtr, space);

        if (aligned == nullptr)
        {
            std::abort();
        }
    }

    const size_t newUsed =
        current_->size - space + size;

    current_->used = newUsed;
    bytesAllocated_ += size;

    return aligned;
}

void Arena::reset()
{
    Block *block = head_;
    while (block != nullptr)
    {
        block->used = 0;
        block = block->next;
    }

    current_ = head_;
    bytesAllocated_ = 0;
}

auto Arena::bytesAllocated() const -> size_t
{
    return bytesAllocated_;
}

auto Arena::allocateBlock(size_t minSize) -> Arena::Block *
{
    const size_t size = std::max(blockSize_, minSize);

    auto* block = static_cast<Block*>(
        ::operator new(sizeof(Block), std::align_val_t(alignof(Block)))
    );
    if (block == nullptr)
    {
        std::abort();
    }

    constexpr size_t MaxArenaAlignment = 64;
    size_t dataSize = (size + MaxArenaAlignment - 1) & ~(MaxArenaAlignment - 1);

    block->data = static_cast<std::byte*>(
        std::aligned_alloc(MaxArenaAlignment, dataSize)
    );
    if (block->data == nullptr)
    {
        ::operator delete(block, std::align_val_t(alignof(Block)));
        std::abort();
    }

    *block = {.data = block->data, .used = 0, .size = dataSize, .next = nullptr};

    if (head_ == nullptr)
    {
        head_ = block;
    }
    else if (current_ != nullptr)
    {
        current_->next = block;
    }

    return block;
}
