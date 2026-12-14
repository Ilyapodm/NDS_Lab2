#pragma once

#include "index.hpp"

#include <concepts>
#include <cstddef>
#include <utility>

template <typename Tag, typename IndexType>
class IndexSlot {
public:
    using tag_type = Tag;
    using index_type = IndexType;

    IndexSlot(Tag, IndexType index) : index_(std::move(index)) {}

    [[nodiscard]] IndexType& get(Tag) & noexcept { return index_; }
    [[nodiscard]] const IndexType& get(Tag) const & noexcept { return index_; }
    const IndexType& get(Tag) const && = delete;

private:
    template <typename... Slots>
    friend class IndexGroup;

    IndexType index_;
};

template <typename... Slots>  // "Пакет шаблонных параметров"
class IndexGroup : private Slots... {

    // template var, sum bools if Tag and Slots::tag_type are the same
    template <typename Tag>
    static constexpr std::size_t tag_count =
        (std::size_t{0} + ... + std::size_t{std::same_as<Tag, typename Slots::tag_type>});  // "бинарная левая свертка"
    // first zero is for when 'Slots' is empty, converts bool to size_t, then sum. 

    // check wether all tags are unique or not
    static_assert(((tag_count<typename Slots::tag_type> == 1) && ...),
                  "each index tag must be unique within its group");

    // template var again, shows wether all slots (-> all indexes) works with one Record
    template <typename Record>
    static constexpr bool indexes_record =
        (std::same_as<Record, typename Slots::index_type::record_type> && ...);

    static_assert((indexes_record<typename Slots::index_type::record_type> && ...),
                  "all indexes in a group must use the same record type");

    // stores THE Slot's key 
    template <typename Slot>  // Slot as template instead of key, because different slots may have the same keys' types
    struct PreparedKey {
        typename Slot::index_type::key_type key;
    };

    struct PreparedKeys : PreparedKey<Slots>... {};  // unfold the whole pattern PreparedKey
    // so get PreparedKey<Slot1>, PreparedKey<Slot2> etc. and that's public inheritance

public:
    // first ... - we know the "Пакет типов" - Slots, so fold it as constructor params
    // second ... - just folds the 'Slots', initialized with its 'slots'
    explicit IndexGroup(Slots... slots) : Slots(std::move(slots))... {} 

    // overload resolution selects the slot from the tag type
    using Slots::get...;  // allow overloads appear in public 

    [[nodiscard]] bool has_entries() const {
        return ((!static_cast<const Slots&>(*this).index_.empty()) || ...);
    }

    // get the reference to base Slot object, exctact key from the slot's index, put it in PreparedKey
    // then fold this for all Slots to get PreparedKeys. 
    template <typename Record>
        requires indexes_record<Record>
    [[nodiscard]] auto prepare(const Record& record) const {
        return PreparedKeys{
                    PreparedKey<Slots>{
                        static_cast<const Slots&>(*this).index_.extract_key(record) 
                    }...};
    }

    template <typename Record>
        requires indexes_record<Record>
    void insert(const Record& record, RecordId id) {
        insert_prepared(prepare(record), id);
    }

    // pass keys prepared by this group and use nonthrowing comparisons for rollback
    void insert_prepared(const PreparedKeys& prepared, RecordId id) {
        if constexpr (sizeof...(Slots) > 0) {  // sizeof... - the number of elements in package
            insert_next<Slots...>(prepared, id);
        }
    }

private:
    template <typename Slot, typename... Remaining>  // devide the first and the other element of package
    void insert_next(const PreparedKeys& prepared, RecordId id) {
        auto& index = static_cast<Slot&>(*this).index_;  // get the index
        const auto& key = static_cast<const PreparedKey<Slot>&>(prepared).key;  // get the key of one object
        const auto change = index.insert(key, id);  // insert in index

        // when Remaining is 0 temp, sizeof = 0, stop the reccursion
        if constexpr (sizeof...(Remaining) > 0) {
            // each recursive call keeps its completed change for reverse-order rollback
            try {
                insert_next<Remaining...>(prepared, id);  // recursion
            } catch (...) {
                index.undo_insert(key, id, change);
                throw;
            }
        }
    }
};
