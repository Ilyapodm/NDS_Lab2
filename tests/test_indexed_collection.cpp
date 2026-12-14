#include "dictionaries/avl_dict.hpp"
#include "dictionaries/sorted_array_dict.hpp"
#include "indexing/indexed_collection.hpp"

#include <gtest/gtest.h>

#include <concepts>
#include <memory>
#include <stdexcept>
#include <string>
#include <utility>

namespace {

struct Book {
    std::string author;
    int year;
};

struct ByAuthor {};
struct ByYear {};

using ids = Set<RecordId>;
using author_index = Index<Book, std::string>;
using year_index = Index<Book, int>;
using books_by_author = IndexedCollection<Book, IndexSlot<ByAuthor, author_index>>;
using books_by_author_and_year =
    IndexedCollection<Book, IndexSlot<ByAuthor, author_index>, IndexSlot<ByYear, year_index>>;

auto make_author_slot() {
    return IndexSlot(ByAuthor{}, author_index(
        &Book::author, std::make_unique<AvlDict<std::string, ids>>()));
}

TEST(IndexedCollection, AppendStoresRecordsAndUpdatesIndexes) {
    books_by_author_and_year books(IndexGroup(
        make_author_slot(), IndexSlot(ByYear{}, year_index(
            &Book::year, std::make_unique<SortedArrayDict<int, ids>>()))));

    static_assert(std::same_as<decltype(books.at(0)), const Book&>);
    static_assert(std::same_as<decltype(books.get(ByAuthor{})), const author_index&>);

    EXPECT_TRUE(books.empty());
    const Book first{"Lem", 1961};
    EXPECT_EQ(books.append(first), 0u);
    EXPECT_EQ(books.append({"Lem", 1959}), 1u);
    EXPECT_EQ(books.size(), 2u);
    EXPECT_EQ(books.at(0).year, 1961);
    EXPECT_EQ(books.at(1).year, 1959);

    const auto found = books.get(ByAuthor{}).find("Lem");
    ASSERT_TRUE(found);
    EXPECT_EQ(found->get().size(), 2u);
    EXPECT_TRUE(found->get().contains(0));
    EXPECT_TRUE(found->get().contains(1));

    const auto range = books.get(ByYear{}).find_range(1958, 1960);
    EXPECT_EQ(range.size(), 1u);
    EXPECT_TRUE(range.contains(1));
}

TEST(IndexedCollection, BuildsIndexesFromSequenceInOriginalOrder) {
    ArraySequence<Book> records;
    records.append(Book{"Lem", 1961});
    records.append(Book{"Lem", 1959});
    records.append(Book{"Clarke", 1961});

    IndexedCollection books(records, IndexGroup(
        make_author_slot(), IndexSlot(ByYear{}, year_index(
            &Book::year, std::make_unique<SortedArrayDict<int, ids>>()))));

    ASSERT_EQ(books.size(), 3u);
    EXPECT_EQ(books.at(0).year, 1961);
    EXPECT_EQ(books.at(1).year, 1959);
    EXPECT_EQ(books.at(2).author, "Clarke");

    const auto lem = books.get(ByAuthor{}).find("Lem");
    ASSERT_TRUE(lem);
    EXPECT_EQ(lem->get().size(), 2u);
    EXPECT_TRUE(lem->get().contains(0));
    EXPECT_TRUE(lem->get().contains(1));

    const auto year = books.get(ByYear{}).find(1961);
    ASSERT_TRUE(year);
    EXPECT_EQ(year->get().size(), 2u);
    EXPECT_TRUE(year->get().contains(0));
    EXPECT_TRUE(year->get().contains(2));

    EXPECT_EQ(books.append({"Clarke", 1968}), 3u);
    EXPECT_EQ(records.size(), 3u);
}

TEST(IndexedCollection, FailedBuildPreservesCopiedSource) {
    ArraySequence<Book> records;
    records.append(Book{"Lem", 1961});
    records.append(Book{"Clarke", 1968});

    auto extract_year = [](const Book& book) {
        if (book.year == 1968) {
            throw std::runtime_error("failed to extract year");
        }
        return book.year;
    };
    auto indexes = IndexGroup(make_author_slot(), IndexSlot(ByYear{}, year_index(
        extract_year, std::make_unique<SortedArrayDict<int, ids>>())));

    EXPECT_THROW((void)IndexedCollection(records, std::move(indexes)), std::runtime_error);
    ASSERT_EQ(records.size(), 2u);
    EXPECT_EQ(records[0].author, "Lem");
    EXPECT_EQ(records[1].year, 1968);

    IndexedCollection books(std::move(records), IndexGroup(make_author_slot()));
    const auto found = books.get(ByAuthor{}).find("Clarke");
    ASSERT_TRUE(found);
    EXPECT_TRUE(found->get().contains(1));
}

TEST(IndexedCollection, FailedKeyExtractionLeavesCollectionEmpty) {
    auto extract_year = [](const Book& book) {
        if (book.year == 0) {
            throw std::invalid_argument("year is missing");
        }
        return book.year;
    };
    books_by_author_and_year books(IndexGroup(
        make_author_slot(), IndexSlot(ByYear{}, year_index(
            extract_year, std::make_unique<SortedArrayDict<int, ids>>()))));

    EXPECT_THROW(books.append({"Lem", 0}), std::invalid_argument);
    EXPECT_TRUE(books.empty());
    EXPECT_FALSE(books.get(ByAuthor{}).find("Lem"));
    EXPECT_EQ(books.append({"Lem", 1961}), 0u);
}

TEST(IndexedCollection, FailedIndexUpdateRemovesAppendedRecord) {
    bool fail_comparison = false;
    auto compare_year = [&](int left, int right) {
        if (fail_comparison) {
            throw std::runtime_error("year comparison failed");
        }
        return left < right;
    };
    books_by_author_and_year books(IndexGroup(
        make_author_slot(), IndexSlot(ByYear{}, year_index(
            &Book::year, std::make_unique<SortedArrayDict<int, ids>>(compare_year)))));

    EXPECT_EQ(books.append({"Lem", 1961}), 0u);
    fail_comparison = true;
    EXPECT_THROW(books.append({"Lem", 1959}), std::runtime_error);
    fail_comparison = false;

    EXPECT_EQ(books.size(), 1u);
    EXPECT_EQ(books.at(0).year, 1961);
    EXPECT_THROW((void)books.at(1), std::out_of_range);
    EXPECT_FALSE(books.get(ByYear{}).find(1959));
    const auto found = books.get(ByAuthor{}).find("Lem");
    ASSERT_TRUE(found);
    EXPECT_EQ(found->get().size(), 1u);
    EXPECT_TRUE(found->get().contains(0));

    EXPECT_EQ(books.append({"Lem", 1959}), 1u);
    EXPECT_EQ(books.at(1).year, 1959);
}

TEST(IndexedCollection, RejectsIndexesWithExistingEntries) {
    IndexGroup indexes(make_author_slot());
    indexes.insert(Book{"Lem", 1961}, 0);

    EXPECT_THROW((void)books_by_author{std::move(indexes)}, std::invalid_argument);
}

} // namespace
