#include "Arena.hpp"

#include <cstdlib>
#include <cstring>

Arena::Arena(size_t blockSize)
    : head_(nullptr),
      current_(nullptr),
      blockSize_(blockSize),
      bytesAllocated_(0)
{
    head_ = AllocateBlock(blockSize_);
    current_ = head_;
}

Arena::~Arena()
{
    Block *block = head_;
    while (block != nullptr)
    {
        Block *next = block->next;
        std::free(block->data);
        std::free(block);
        block = next;
    }
}

void *Arena::Allocate(size_t size, size_t alignment)
{
    size_t alignedSize = AlignUp(size, alignment);

    if (current_->used + alignedSize > current_->size)
    {
        current_ = AllocateBlock(alignedSize);
    }

    std::byte *result = current_->data + current_->used;
    current_->used += alignedSize;
    bytesAllocated_ += alignedSize;
    return result;
}

void Arena::Reset()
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

size_t Arena::bytesAllocated() const
{
    return bytesAllocated_;
}

Arena::Block *Arena::AllocateBlock(size_t minSize)
{
    size_t size = blockSize_;
    if (size < minSize)
    {
        size = minSize;
    }

    Block *block = static_cast<Block *>(std::malloc(sizeof(Block)));
    if (block == nullptr)
    {
        std::abort();
    }

    block->data = static_cast<std::byte *>(std::aligned_alloc(alignof(std::max_align_t), size));
    if (block->data == nullptr)
    {
        std::abort();
    }

    block->used = 0;
    block->size = size;
    block->next = nullptr;

    if (head_ == nullptr)
    {
        head_ = block;
    }
    else
    {
        current_->next = block;
    }

    return block;
}

size_t Arena::AlignUp(size_t value, size_t alignment)
{
    return (value + alignment - 1) & ~(alignment - 1);
}
