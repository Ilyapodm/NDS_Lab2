#pragma once

#include "dictionaries/idict.hpp"
#include "set/set.hpp"

#include <cstddef>
#include <functional>
#include <memory>
#include <stdexcept>
#include <utility>

using RecordId = std::size_t;

// for friend
template <typename... Slots>
class IndexGroup;

template <typename Record, typename Key>
class Index {
public:
    using record_type = Record;  // type of entry, the indexing value (ex: Book, Student) aka "сам индексируемый объект целиком" 
    using key_type = Key;  // the key of index
    using group_type = Set<RecordId>;  // the "value" of index
    using dictionary_type = IDict<Key, group_type>;  // key + value together as a ADT
    using extractor_type = std::function<Key(const Record&)>;  // how to get the key from the Record
    using find_result = typename dictionary_type::find_result;  // wrapper on set

    enum class Change {
        unchanged,
        record_added,
        group_created
    };

    Index(extractor_type extractor, std::unique_ptr<dictionary_type> dictionary)
        : extractor_(std::move(extractor)), dictionary_(std::move(dictionary)) {
        if (!extractor_ || !dictionary_) {
            throw std::invalid_argument("index requires an extractor and a dictionary");
        }
    }

    [[nodiscard]] bool empty() const {
        require_dictionary();
        return dictionary_->empty();
    }

    [[nodiscard]] Key extract_key(const Record& record) const {
        require_dictionary();
        return extractor_(record);
    }

    // the dictionary owns the borrowed group until the next index mutation
    [[nodiscard]] find_result find(const Key& key) const & {
        require_dictionary();
        return dictionary_->find(key);
    }

    find_result find(const Key&) const && = delete;  // to not call from temp objects (dangling reference)

    [[nodiscard]] group_type find_range(const Key& lower, const Key& upper) const {
        require_dictionary();
        group_type result;
        dictionary_->for_each_range(lower, upper, [&result](const Key&, const group_type& group) {
            group.for_each([&result](RecordId id) { result.insert(id); });
        });
        return result;
    }

    Change insert(const Key& key, RecordId id) {
        require_dictionary();
        bool inserted = false;
        
        // group already exists
        if (dictionary_->with_value(key, [&](group_type& group) { inserted = group.insert(id); })) {
            return inserted ? Change::record_added : Change::unchanged;
        }

        // publish a new group only after its first identifier has been inserted
        group_type group;
        group.insert(id);
        if (dictionary_->insert(key, std::move(group))) {
            return Change::group_created;
        }
        return Change::unchanged;
    }

private:
    template <typename... Slots>
    friend class IndexGroup;

    extractor_type extractor_;
    std::unique_ptr<dictionary_type> dictionary_;

    void require_dictionary() const {
        if (!dictionary_) {
            throw std::logic_error("index has been moved from");
        }
    }

    void undo_insert(const Key& key, RecordId id, Change change) {
        switch (change) {
            case Change::unchanged:
                break;
            case Change::record_added:
                dictionary_->with_value(key, [id](group_type& group) { group.erase(id); });
                break;
            case Change::group_created:
                dictionary_->erase(key);
                break;
        }
    }
};
