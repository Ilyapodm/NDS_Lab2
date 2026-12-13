#pragma once

#include "containers/array_sequence.hpp"
#include "idict.hpp"

#include <functional>
#include <stdexcept>
#include <type_traits>
#include <utility>

template <typename Key, typename Value>
class SortedArrayDict final : public IDict<Key, Value> {
    using base_type = IDict<Key, Value>;
    using typename base_type::value_action;
    using typename base_type::range_visitor;

    struct Entry {
        Key key;
        Value value;
    };

    // the sequence shifts and relocates complete entries during insert and erase
    static_assert(std::is_nothrow_move_constructible_v<Entry> && std::is_nothrow_move_assignable_v<Entry>,
                  "SortedArrayDict requires nonthrowing move construction and assignment of entries");

public:
    using typename base_type::comparator_type;
    using typename base_type::find_result;
    using base_type::insert;

    SortedArrayDict() requires dict_detail::default_ordered<Key>
        : SortedArrayDict(std::less<Key>{}) {}

    explicit SortedArrayDict(comparator_type compare) : compare_(std::move(compare)) {
        if (!compare_) {
            throw std::invalid_argument("empty comparator");
        }
    }

    [[nodiscard]] find_result find(const Key& key) const override {
        const auto position = lower_bound(key);
        if (!matches_at(position, key)) {
            return std::nullopt;
        }
        return std::cref(entries_[position].value);
    }

    [[nodiscard]] std::size_t size() const noexcept override {
        return entries_.size();
    }

    bool insert(const Key& key, Value&& value) override {
        const auto position = lower_bound(key);
        if (matches_at(position, key)) {
            return false;
        }
        entries_.insert_at(position, Entry{key, std::move(value)});
        return true;
    }

    bool erase(const Key& key) override {
        const auto position = lower_bound(key);
        if (!matches_at(position, key)) {
            return false;
        }
        entries_.erase_at(position);
        return true;
    }

private:
    comparator_type compare_;
    ArraySequence<Entry> entries_;

    [[nodiscard]] std::size_t lower_bound(const Key& key) const {
        // returns the first position, where the saved key is not before the searching key
        std::size_t first = 0;
        std::size_t last = size();
        while (first < last) {
            const auto middle = first + (last - first) / 2;
            if (compare_(entries_[middle].key, key)) {
                first = middle + 1;
            } else {
                last = middle;
            }
        }
        return first;
    }

    [[nodiscard]] bool matches_at(std::size_t position, const Key& key) const {
        // lower_bound has already established that the stored key does not precede key, so don't need 2 compares
        return position < size() && !compare_(key, entries_[position].key);
    }

    bool modify_value(const Key& key, const value_action& action) override {
        const auto position = lower_bound(key);
        if (!matches_at(position, key)) {
            return false;
        }
        action(entries_[position].value);
        return true;
    }

    void visit_range(const Key& lower, const Key& upper, const range_visitor& visitor) const override {
        if (compare_(upper, lower)) {
            throw std::invalid_argument("reversed key range");
        }
        for (auto position = lower_bound(lower); position < size(); ++position) {
            const auto& entry = entries_[position];
            if (compare_(upper, entry.key)) {
                break;
            }
            visitor(entry.key, entry.value);
        }
    }
};
