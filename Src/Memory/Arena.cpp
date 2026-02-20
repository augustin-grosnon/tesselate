#include "Arena.hpp"

#include <cstddef>
#include <cstdlib>
#include <algorithm>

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
        std::free(block);
    }
}

auto Arena::allocate(size_t size, size_t alignment) -> void *
{
    const size_t alignedSize = alignUp(size, alignment);

    if (current_->used + alignedSize > current_->size)
    {
        current_ = allocateBlock(alignedSize);
    }

    std::byte *result = current_->data + current_->used;
    current_->used += alignedSize;
    bytesAllocated_ += alignedSize;
    return result;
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

    auto *block = static_cast<Block *>(std::malloc(sizeof(Block)));
    if (block == nullptr)
    {
        std::abort();
    }

    block->data = static_cast<std::byte *>(std::aligned_alloc(alignof(std::max_align_t), size));
    if (block->data == nullptr)
    {
        std::free(block);
        std::abort();
    }

    *block = {block->data, 0, size, nullptr};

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
