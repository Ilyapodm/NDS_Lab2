#pragma once

#include "containers/array_sequence.hpp"
#include "index_group.hpp"

#include <concepts>
#include <cstddef>
#include <stdexcept>
#include <utility>

template <typename Record, typename... Slots>
class IndexedCollection {
    static_assert((std::same_as<Record, typename Slots::index_type::record_type> && ...),
                  "collection and indexes must use the same record type");

public:
    explicit IndexedCollection(IndexGroup<Slots...> indexes) : indexes_(std::move(indexes)) {
        if (indexes_.has_entries()) {
            throw std::invalid_argument("an empty collection requires empty indexes");
        }
    }

    [[nodiscard]] std::size_t size() const noexcept { return records_.size(); }
    [[nodiscard]] bool empty() const noexcept { return records_.empty(); }

    [[nodiscard]] const Record& at(RecordId id) const & { return records_.at(id); }
    const Record& at(RecordId) const && = delete;

    template <typename Tag>
    [[nodiscard]] const auto& get(Tag tag) const & {
        return indexes_.get(tag);
    }

    template <typename Tag>
    void get(Tag) const && = delete;

    RecordId append(Record record) {
        const auto keys = indexes_.prepare(record);
        const RecordId id = records_.size();
        records_.append(std::move(record));

        try {
            indexes_.insert_prepared(keys, id);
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
