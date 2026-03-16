#ifndef COMPILER_UTILS_CONTAINERS_HASHTABLE_HPP_
#define COMPILER_UTILS_CONTAINERS_HASHTABLE_HPP_

#ifdef HASHTABLE_USE_STD

#include <unordered_map>
#include <string_view>
#include <functional>

template<typename Key, typename Value, typename Hash = std::hash<Key>, typename KeyEqual = std::equal_to<Key>>
using HashTable = std::unordered_map<Key, Value, Hash, KeyEqual>;

// ! will not work because we use insertOrAssign in other places, supposedly

#else

#include <algorithm>
#include <bit>
#include <cassert>
#include <cstddef>
#include <functional>
#include <iterator>
#include <memory>
#include <type_traits>
#include <utility>

template<typename Key, typename Value, typename Hash = std::hash<Key>, typename KeyEqual = std::equal_to<Key>>
class HashTable
{
    static_assert(std::is_default_constructible_v<Hash>,    "Hash must be default-constructible");
    static_assert(std::is_default_constructible_v<KeyEqual>,"KeyEqual must be default-constructible");
    static_assert(std::is_nothrow_move_constructible_v<Key>   || std::is_copy_constructible_v<Key>,   "Key must be movable or copyable");
    static_assert(std::is_nothrow_move_constructible_v<Value> || std::is_copy_constructible_v<Value>, "Value must be movable or copyable");

    static constexpr float  kMaxLoadFactor = 0.7F;
    static constexpr size_t kMinCapacity   = 8;

    static_assert(kMaxLoadFactor > 0.0F && kMaxLoadFactor < 1.0F, "HashTable load factor must stay within (0, 1)");
    static_assert(std::has_single_bit(kMinCapacity), "HashTable minimum capacity must be a power of two");

    struct Slot
    {
        Key   key   {};
        Value value {};
        bool  occupied = false;
    };

    static_assert(std::is_trivially_destructible_v<Slot>, "Slot must be trivially destructible");

    public:
        using key_type        = Key;
        using mapped_type     = Value;
        using value_type      = std::pair<const Key, Value>;
        using size_type       = size_t;
        using difference_type = ptrdiff_t;
        using hasher          = Hash;
        using key_equal       = KeyEqual;

        class Iterator
        {
            friend class HashTable;
            public:
                using iterator_category = std::forward_iterator_tag;
                using value_type        = std::pair<const Key&, Value&>;
                using difference_type   = ptrdiff_t;

                Iterator() = default;

                auto operator*() const -> value_type
                {
                    return {slot_->key, slot_->value};
                }

                auto operator->() const -> value_type * = delete;

                auto operator++() -> Iterator &
                {
                    ++slot_;
                    advance();
                    return *this;
                }

                auto operator++(int) -> Iterator
                {
                    Iterator tmp = *this;
                    ++(*this);
                    return tmp;
                }

                auto operator==(const Iterator &rhs) const noexcept -> bool { return slot_ == rhs.slot_; }
                auto operator!=(const Iterator &rhs) const noexcept -> bool { return slot_ != rhs.slot_; }

            private:
                explicit Iterator(Slot *slot, Slot *end) : slot_(slot), end_(end) { advance(); }

                void advance() noexcept
                {
                    while (slot_ != end_ && !slot_->occupied) { ++slot_; }
                }

                Slot *slot_ = nullptr;
                Slot *end_  = nullptr;
        };

        class ConstIterator
        {
            friend class HashTable;
            public:
                using iterator_category = std::forward_iterator_tag;
                using value_type        = std::pair<const Key&, const Value&>;
                using difference_type   = ptrdiff_t;

                ConstIterator() = default;
                explicit ConstIterator(Iterator it) : slot_(it.slot_), end_(it.end_) {}

                auto operator*() const -> value_type
                {
                    return {slot_->key, slot_->value};
                }

                auto operator++() -> ConstIterator &
                {
                    ++slot_;
                    advance();
                    return *this;
                }

                auto operator++(int) -> ConstIterator
                {
                    ConstIterator tmp = *this;
                    ++(*this);
                    return tmp;
                }

                auto operator==(const ConstIterator &rhs) const noexcept -> bool { return slot_ == rhs.slot_; }
                auto operator!=(const ConstIterator &rhs) const noexcept -> bool { return slot_ != rhs.slot_; }

            private:
                explicit ConstIterator(const Slot *slot, const Slot *end) : slot_(slot), end_(end) { advance(); }

                void advance() noexcept
                {
                    while (slot_ != end_ && !slot_->occupied) { ++slot_; }
                }

                const Slot *slot_ = nullptr;
                const Slot *end_  = nullptr;
        };

        HashTable() : HashTable(kMinCapacity) {}

        explicit HashTable(size_type initialCapacity)
            : capacity_(std::bit_ceil(std::max(initialCapacity, kMinCapacity)))
            , slots_(std::make_unique<Slot[]>(capacity_))
        {
            assert(capacity_ >= kMinCapacity && "HashTable capacity must not drop below kMinCapacity");
            assert(std::has_single_bit(capacity_) && "HashTable capacity must remain a power of two");
        }

        HashTable(const HashTable &other)
            : capacity_(other.capacity_)
            , size_(other.size_)
            , slots_(std::make_unique<Slot[]>(other.capacity_))
        {
            std::copy_n(other.slots_.get(), capacity_, slots_.get());
        }

        auto operator=(const HashTable &other) -> HashTable &
        {
            if (this != &other)
            {
                capacity_ = other.capacity_;
                size_     = other.size_;
                slots_    = std::make_unique<Slot[]>(capacity_);
                std::copy_n(other.slots_.get(), capacity_, slots_.get());
            }
            return *this;
        }

        HashTable(HashTable &&) noexcept            = default;
        auto operator=(HashTable &&) noexcept -> HashTable & = default;

        ~HashTable() = default;

        [[nodiscard]] auto size()  const noexcept -> size_type { return size_; }
        [[nodiscard]] auto empty() const noexcept -> bool      { return size_ == 0; }

        void clear() noexcept
        {
            assert(slots_ != nullptr && "HashTable storage must be allocated before clear");
            for (size_type i = 0; i < capacity_; ++i) { slots_[i].occupied = false; }
            size_ = 0;
        }

        [[nodiscard]] auto begin() noexcept -> Iterator
        {
            return Iterator(slots_.get(), slots_.get() + capacity_);
        }

        [[nodiscard]] auto end() noexcept -> Iterator
        {
            return Iterator(slots_.get() + capacity_, slots_.get() + capacity_);
        }

        [[nodiscard]] auto begin() const noexcept -> ConstIterator
        {
            return ConstIterator(slots_.get(), slots_.get() + capacity_);
        }

        [[nodiscard]] auto end() const noexcept -> ConstIterator
        {
            return ConstIterator(slots_.get() + capacity_, slots_.get() + capacity_);
        }

        [[nodiscard]] auto cbegin() const noexcept -> ConstIterator { return begin(); }
        [[nodiscard]] auto cend()   const noexcept -> ConstIterator { return end();   }

        [[nodiscard]] auto find(const Key &key) -> Iterator
        {
            const size_type idx = probe(key);
            if (idx < capacity_ && slots_[idx].occupied)
            {
                return Iterator(slots_.get() + idx, slots_.get() + capacity_);
            }
            return end();
        }

        [[nodiscard]] auto find(const Key &key) const -> ConstIterator
        {
            const size_type idx = probe(key);
            if (idx < capacity_ && slots_[idx].occupied)
            {
                return ConstIterator(slots_.get() + idx, slots_.get() + capacity_);
            }
            return cend();
        }

        [[nodiscard]] auto contains(const Key &key) const -> bool
        {
            const size_type idx = probe(key);
            return idx < capacity_ && slots_[idx].occupied;
        }

        auto operator[](const Key &key) -> Value &
        {
            const size_type idx = insertSlot(key);
            return slots_[idx].value;
        }

        auto operator[](Key &&key) -> Value &
        {
            const size_type idx = insertSlot(std::move(key));
            return slots_[idx].value;
        }

        template<typename K, typename V>
        auto insertOrAssign(K &&key, V &&val) -> std::pair<Iterator, bool>
        {
            growIfNeeded();
            const size_type hash_val = Hash{}(key);
            size_type idx = hash_val & mask();

            for (size_type i = 0; i < capacity_; ++i, idx = (idx + 1) & mask())
            {
                if (!slots_[idx].occupied)
                {
                    slots_[idx].key      = std::forward<K>(key);
                    slots_[idx].value    = std::forward<V>(val);
                    slots_[idx].occupied = true;
                    ++size_;
                    return {Iterator(slots_.get() + idx, slots_.get() + capacity_), true};
                }
                if (KeyEqual{}(slots_[idx].key, key))
                {
                    slots_[idx].value = std::forward<V>(val);
                    return {Iterator(slots_.get() + idx, slots_.get() + capacity_), false};
                }
            }

            assert(false && "HashTable: insert_or_assign failed (table full after grow?)");
            return {end(), false};
        }

        template<typename K, typename... Args>
        auto emplace(K &&key, Args&&... args) -> std::pair<Iterator, bool>
        {
            growIfNeeded();
            const size_type hash_val = Hash{}(key);
            size_type idx = hash_val & mask();

            for (size_type i = 0; i < capacity_; ++i, idx = (idx + 1) & mask())
            {
                if (!slots_[idx].occupied)
                {
                    slots_[idx].key      = std::forward<K>(key);
                    slots_[idx].value    = Value(std::forward<Args>(args)...);
                    slots_[idx].occupied = true;
                    ++size_;
                    return {Iterator(slots_.get() + idx, slots_.get() + capacity_), true};
                }
                if (KeyEqual{}(slots_[idx].key, key))
                {
                    return {Iterator(slots_.get() + idx, slots_.get() + capacity_), false};
                }
            }

            assert(false && "HashTable: emplace failed");
            return {end(), false};
        }

        auto erase(const Key &key) -> size_type
        {
            size_type idx = probe(key);
            if (idx >= capacity_ || !slots_[idx].occupied) { return 0; }

            slots_[idx].occupied = false;
            --size_;

            size_type current = (idx + 1) & mask();
            while (slots_[current].occupied)
            {
                const size_type home = Hash{}(slots_[current].key) & mask();
                const bool displaced = ((current - home) & mask()) > ((current - idx) & mask());
                if (displaced)
                {
                    slots_[idx]           = std::move(slots_[current]);
                    slots_[current].occupied = false;
                    idx = current;
                }
                current = (current + 1) & mask();
            }

            return 1;
        }

        [[nodiscard]] auto maxLoadFactor() const noexcept -> float { return kMaxLoadFactor; }

    private:
        size_type               capacity_ = kMinCapacity;
        size_type               size_     = 0;
        std::unique_ptr<Slot[]> slots_    {};

        [[nodiscard]] auto mask() const noexcept -> size_type
        {
            assert(capacity_ >= kMinCapacity && "HashTable capacity must not drop below kMinCapacity");
            assert(std::has_single_bit(capacity_) && "HashTable capacity must remain a power of two");
            return capacity_ - 1;
        }

        [[nodiscard]] auto probe(const Key &key) const -> size_type
        {
            const size_type hash_val = Hash{}(key);
            size_type idx = hash_val & mask();

            for (size_type i = 0; i < capacity_; ++i, idx = (idx + 1) & mask())
            {
                if (!slots_[idx].occupied)            { return capacity_; }
                if (KeyEqual{}(slots_[idx].key, key)) { return idx;       }
            }

            return capacity_;
        }

        void growIfNeeded()
        {
            assert(size_ <= capacity_ && "HashTable size must never exceed capacity");
            if (static_cast<float>(size_ + 1) > static_cast<float>(capacity_) * kMaxLoadFactor)
            {
                rehash(capacity_ * 2);
            }
        }

        void rehash(size_type newCapacity)
        {
            assert(newCapacity >= kMinCapacity && "HashTable rehash target must not drop below kMinCapacity");
            assert(std::has_single_bit(newCapacity) && "HashTable capacity must be a power of two");

            auto oldSlots    = std::move(slots_);
            const size_type oldCapacity = capacity_;

            capacity_ = newCapacity;
            size_     = 0;
            slots_    = std::make_unique<Slot[]>(capacity_);

            for (size_type i = 0; i < oldCapacity; ++i)
            {
                if (oldSlots[i].occupied)
                {
                    insertOrAssign(std::move(oldSlots[i].key), std::move(oldSlots[i].value));
                }
            }
        }

        auto insertSlot(const Key &key) -> size_type
        {
            growIfNeeded();

            const size_type hash_val = Hash{}(key);
            size_type idx = hash_val & mask();

            for (size_type i = 0; i < capacity_; ++i, idx = (idx + 1) & mask())
            {
                if (!slots_[idx].occupied)
                {
                    slots_[idx].key      = key;
                    slots_[idx].occupied = true;
                    ++size_;
                    return idx;
                }
                if (KeyEqual{}(slots_[idx].key, key)) { return idx; }
            }

            assert(false && "HashTable: insert_slot failed");
            return capacity_;
        }

        auto insertSlot(Key &&key) -> size_type
        {
            growIfNeeded();

            const size_type hash_val = Hash{}(key);
            size_type idx = hash_val & mask();

            for (size_type i = 0; i < capacity_; ++i, idx = (idx + 1) & mask())
            {
                if (!slots_[idx].occupied)
                {
                    slots_[idx].key      = std::move(key);
                    slots_[idx].occupied = true;
                    ++size_;
                    return idx;
                }
                if (KeyEqual{}(slots_[idx].key, key)) { return idx; }
            }

            assert(false && "HashTable: insert_slot failed");
            return capacity_;
        }
};

static_assert(std::is_default_constructible_v<HashTable<int, int>>, "HashTable must be default-constructible");
static_assert(std::is_move_constructible_v<HashTable<int, int>>,     "HashTable must be move-constructible");
static_assert(std::is_copy_constructible_v<HashTable<int, int>>,       "HashTable must be copy-constructible");

#endif /* HASHTABLE_USE_STD */

// TODO: improve hashtable performance with smarter technique

#endif /* COMPILER_UTILS_CONTAINERS_HASHTABLE_HPP_ */
