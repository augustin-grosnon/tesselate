#ifndef COMPILER_UTILS_CONTAINERS_HASHTABLE_HPP_
#define COMPILER_UTILS_CONTAINERS_HASHTABLE_HPP_

#ifdef HASHTABLE_USE_STD

#include <functional>
#include <unordered_map>

template<typename Key, typename Value, typename Hash = std::hash<Key>, typename KeyEqual = std::equal_to<Key>>
using HashTable = std::unordered_map<Key, Value, Hash, KeyEqual>;

#else

#include <algorithm>
#include <bit>
#include <cassert>
#include <cstddef>
#include <functional>
#include <iterator>
#include <memory>
#include <optional>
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

    struct Entry
    {
        Key   key;
        Value value;
    };

    struct Slot
    {
        size_t               hash  = 0;
        std::optional<Entry> entry = std::nullopt;

        [[nodiscard]] auto occupied() const noexcept -> bool { return entry.has_value(); }
    };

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
                    return {slot_->entry->key, slot_->entry->value};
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
                    while (slot_ != end_ && !slot_->occupied()) { ++slot_; }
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
                    return {slot_->entry->key, slot_->entry->value};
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
                    while (slot_ != end_ && !slot_->occupied()) { ++slot_; }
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
            , hash_(other.hash_)
            , keyEqual_(other.keyEqual_)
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
                hash_     = other.hash_;
                keyEqual_ = other.keyEqual_;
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
            for (size_type i = 0; i < capacity_; ++i)
            {
                slots_[i].entry.reset();
                slots_[i].hash = 0;
            }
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
            const size_type hashValue = hash_(key);
            const size_type idx = probe(key, hashValue);
            if (idx != capacity_)
            {
                return Iterator(slots_.get() + idx, slots_.get() + capacity_);
            }
            return end();
        }

        [[nodiscard]] auto find(const Key &key) const -> ConstIterator
        {
            const size_type hashValue = hash_(key);
            const size_type idx = probe(key, hashValue);
            if (idx != capacity_)
            {
                return ConstIterator(slots_.get() + idx, slots_.get() + capacity_);
            }
            return cend();
        }

        [[nodiscard]] auto contains(const Key &key) const -> bool
        {
            const size_type hashValue = hash_(key);
            return probe(key, hashValue) != capacity_;
        }

        auto operator[](const Key &key) -> Value &
        {
            const auto [idx, _] = emplaceImpl(key, Value{});
            return slots_[idx].entry->value;
        }

        auto operator[](Key &&key) -> Value &
        {
            const auto [idx, _] = emplaceImpl(std::move(key), Value{});
            return slots_[idx].entry->value;
        }

        template<typename K, typename V>
        auto insertOrAssign(K &&key, V &&val) -> std::pair<Iterator, bool>
        {
            auto [idx, inserted] = insertOrAssignImpl(std::forward<K>(key), std::forward<V>(val));
            return {Iterator(slots_.get() + idx, slots_.get() + capacity_), inserted};
        }

        template<typename K, typename... Args>
        auto emplace(K &&key, Args&&... args) -> std::pair<Iterator, bool>
        {
            auto [idx, inserted] = emplaceImpl(std::forward<K>(key), Value(std::forward<Args>(args)...));
            return {Iterator(slots_.get() + idx, slots_.get() + capacity_), inserted};
        }

        auto erase(const Key &key) -> size_type
        {
            const size_type hashValue = hash_(key);
            size_type idx = probe(key, hashValue);
            if (idx == capacity_) { return 0; }

            eraseAt(idx);
            return 1;
        }

        void reserve(size_type desiredSize)
        {
            size_type newCapacity = capacity_;
            while (static_cast<float>(desiredSize) > static_cast<float>(newCapacity) * kMaxLoadFactor)
            {
                newCapacity *= 2;
            }
            if (newCapacity != capacity_)
            {
                rehash(newCapacity);
            }
        }

        [[nodiscard]] auto maxLoadFactor() const noexcept -> float { return kMaxLoadFactor; }

    private:
        size_type               capacity_ = kMinCapacity;
        size_type               size_     = 0;
        std::unique_ptr<Slot[]> slots_    {};
        hasher                  hash_     {};
        key_equal               keyEqual_ {};

        [[nodiscard]] auto mask() const noexcept -> size_type
        {
            assert(capacity_ >= kMinCapacity && "HashTable capacity must not drop below kMinCapacity");
            assert(std::has_single_bit(capacity_) && "HashTable capacity must remain a power of two");
            return capacity_ - 1;
        }

        [[nodiscard]] auto home(size_type hashValue) const noexcept -> size_type
        {
            return hashValue & mask();
        }

        [[nodiscard]] auto probeDistance(size_type hashValue, size_type index) const noexcept -> size_type
        {
            return (index + capacity_ - home(hashValue)) & mask();
        }

        [[nodiscard]] auto probe(const Key &key, size_type hashValue) const -> size_type
        {
            size_type idx      = home(hashValue);
            size_type distance = 0;

            for (size_type i = 0; i < capacity_; ++i)
            {
                const Slot &slot = slots_[idx];
                if (!slot.occupied()) { return capacity_; }

                const size_type residentDistance = probeDistance(slot.hash, idx);
                if (distance > residentDistance) { return capacity_; }

                if (slot.hash == hashValue && keyEqual_(slot.entry->key, key))
                {
                    return idx;
                }

                idx = (idx + 1) & mask();
                ++distance;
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
                if (oldSlots[i].occupied())
                {
                    reinsert(std::move(oldSlots[i].entry->key), std::move(oldSlots[i].entry->value), oldSlots[i].hash);
                }
            }
        }

        auto eraseAt(size_type eraseIdx) -> void
        {
            slots_[eraseIdx].entry.reset();
            slots_[eraseIdx].hash = 0;
            --size_;

            size_type current = (eraseIdx + 1) & mask();
            while (slots_[current].occupied())
            {
                const size_type currentDistance = probeDistance(slots_[current].hash, current);
                if (currentDistance == 0) { break; }

                slots_[eraseIdx].hash  = slots_[current].hash;
                slots_[eraseIdx].entry = std::move(slots_[current].entry);
                slots_[current].entry.reset();
                slots_[current].hash = 0;

                eraseIdx = current;
                current = (current + 1) & mask();
            }
        }

        template<typename K, typename V>
        auto insertOrAssignImpl(K &&key, V &&value) -> std::pair<size_type, bool>
        {
            growIfNeeded();

            Key      currentKey   = std::forward<K>(key);
            Value    currentValue = std::forward<V>(value);
            size_type currentHash = hash_(currentKey);
            size_type idx         = home(currentHash);
            size_type distance    = 0;

            for (size_type i = 0; i < capacity_; ++i)
            {
                Slot &slot = slots_[idx];
                if (!slot.occupied())
                {
                    slot.hash = currentHash;
                    slot.entry.emplace(Entry{std::move(currentKey), std::move(currentValue)});
                    ++size_;
                    return {idx, true};
                }

                if (slot.hash == currentHash && keyEqual_(slot.entry->key, currentKey))
                {
                    slot.entry->value = std::move(currentValue);
                    return {idx, false};
                }

                const size_type residentDistance = probeDistance(slot.hash, idx);
                if (residentDistance < distance)
                {
                    std::swap(currentHash, slot.hash);
                    std::swap(currentKey, slot.entry->key);
                    std::swap(currentValue, slot.entry->value);
                    distance = residentDistance;
                }

                idx = (idx + 1) & mask();
                ++distance;
            }

            assert(false && "HashTable: insertOrAssignImpl failed");
            return {capacity_, false};
        }

        template<typename K, typename V>
        auto emplaceImpl(K &&key, V &&value) -> std::pair<size_type, bool>
        {
            growIfNeeded();

            Key      currentKey   = std::forward<K>(key);
            Value    currentValue = std::forward<V>(value);
            size_type currentHash = hash_(currentKey);
            size_type idx         = home(currentHash);
            size_type distance    = 0;

            for (size_type i = 0; i < capacity_; ++i)
            {
                Slot &slot = slots_[idx];
                if (!slot.occupied())
                {
                    slot.hash = currentHash;
                    slot.entry.emplace(Entry{std::move(currentKey), std::move(currentValue)});
                    ++size_;
                    return {idx, true};
                }

                if (slot.hash == currentHash && keyEqual_(slot.entry->key, currentKey))
                {
                    return {idx, false};
                }

                const size_type residentDistance = probeDistance(slot.hash, idx);
                if (residentDistance < distance)
                {
                    std::swap(currentHash, slot.hash);
                    std::swap(currentKey, slot.entry->key);
                    std::swap(currentValue, slot.entry->value);
                    distance = residentDistance;
                }

                idx = (idx + 1) & mask();
                ++distance;
            }

            assert(false && "HashTable: emplaceImpl failed");
            return {capacity_, false};
        }

        void reinsert(Key &&key, Value &&value, size_type hashValue)
        {
            size_type idx      = home(hashValue);
            size_type distance = 0;
            Key currentKey = std::move(key);
            Value currentValue = std::move(value);
            size_type currentHash = hashValue;

            for (size_type i = 0; i < capacity_; ++i)
            {
                Slot &slot = slots_[idx];
                if (!slot.occupied())
                {
                    slot.hash = currentHash;
                    slot.entry.emplace(Entry{std::move(currentKey), std::move(currentValue)});
                    ++size_;
                    return;
                }

                const size_type residentDistance = probeDistance(slot.hash, idx);
                if (residentDistance < distance)
                {
                    std::swap(currentHash, slot.hash);
                    std::swap(currentKey, slot.entry->key);
                    std::swap(currentValue, slot.entry->value);
                    distance = residentDistance;
                }

                idx = (idx + 1) & mask();
                ++distance;
            }

            assert(false && "HashTable: reinsert failed");
        }
};

static_assert(std::is_default_constructible_v<HashTable<int, int>>, "HashTable must be default-constructible");
static_assert(std::is_move_constructible_v<HashTable<int, int>>,     "HashTable must be move-constructible");
static_assert(std::is_copy_constructible_v<HashTable<int, int>>,       "HashTable must be copy-constructible");

#endif /* HASHTABLE_USE_STD */

#endif /* COMPILER_UTILS_CONTAINERS_HASHTABLE_HPP_ */
