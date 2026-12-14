#pragma once

#include "containers/array_sequence.hpp"
#include "index_group.hpp"

#include <concepts>
#include <cstddef>
#include <stdexcept>
#include <utility>

template <typename Record, typename... Slots>
class IndexedCollection { // check for all Slots
    static_assert((std::same_as<Record, typename Slots::index_type::record_type> && ...),  
                  "collection and indexes must use the same record type");

public:
    explicit IndexedCollection(IndexGroup<Slots...> indexes)
        : IndexedCollection(ArraySequence<Record>{}, std::move(indexes)) {}

    IndexedCollection(ArraySequence<Record> records, IndexGroup<Slots...> indexes)
        : records_(std::move(records)), indexes_(std::move(indexes)) {
        if (indexes_.has_entries()) {
            throw std::invalid_argument("collection construction requires empty indexes");
        }

        // each record already occupies its final position
        for (RecordId id = 0; id < records_.size(); ++id) {
            indexes_.insert(records_[id], id);
        }
    }

    [[nodiscard]] std::size_t size() const noexcept { return records_.size(); }
    [[nodiscard]] bool empty() const noexcept { return records_.empty(); }

    // second & is qualifier
    [[nodiscard]] const Record& at(RecordId id) const & { return records_.at(id); }
    const Record& at(RecordId) const && = delete;

    // returns index by tag
    template <typename Tag>
    [[nodiscard]] const auto& get(Tag tag) const & {
        return indexes_.get(tag);
    }

    template <typename Tag>
    void get(Tag) const && = delete;

    RecordId append(Record record) {
        // extract all the key from the record
        const auto keys = indexes_.prepare(record);  // if it throws, the indexes and sequnce are the same
        const RecordId id = records_.size();  // append in the end, so the index = size()
        records_.append(std::move(record));

        try {
            indexes_.insert_prepared(keys, id);  // insert to all indexes safe, rolls back itself
        } catch (...) {
            // the index group rolls back its updates before the record is removed
            records_.pop_back();
            throw;
        }

        return id;
    }

private:
    ArraySequence<Record> records_;
    IndexGroup<Slots...> indexes_;
};

template <typename FirstSlot, typename... Slots>
IndexedCollection(IndexGroup<FirstSlot, Slots...>)
    -> IndexedCollection<typename FirstSlot::index_type::record_type, FirstSlot, Slots...>;
