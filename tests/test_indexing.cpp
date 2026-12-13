#include "containers/pair.hpp"
#include "dictionaries/avl_dict.hpp"
#include "dictionaries/sorted_array_dict.hpp"
#include "indexing/index_group.hpp"

#include <gtest/gtest.h>

#include <concepts>
#include <memory>
#include <stdexcept>
#include <string>
#include <utility>

namespace {

struct Book {
    std::string author;
    std::string title;
    int year;
};

struct ByAuthor {};
struct ByTitle {};
struct ByYear {};
struct UnknownTag {};

using ids = Set<RecordId>;

template <typename Group, typename Tag>
concept has_index = requires(Group& group, Tag tag) { group.get(tag); };

TEST(Index, RangeReturnsOwnedSetWithUniqueIds) {
    using key_type = Pair<std::string, int>;
    using index_type = Index<Book, key_type>;
    index_type index(
        [](const Book& book) { return key_type{book.author, book.year}; },
        std::make_unique<SortedArrayDict<key_type, index_type::group_type>>());

    const auto first = index.extract_key(Book{"Lem", "Solaris", 1961});
    const key_type second{"Lem", 1964};
    EXPECT_EQ(index.insert(first, 5), index_type::Change::group_created);
    EXPECT_EQ(index.insert(first, 7), index_type::Change::record_added);
    EXPECT_EQ(index.insert(first, 7), index_type::Change::unchanged);
    EXPECT_EQ(index.insert(second, 7), index_type::Change::group_created);
    EXPECT_EQ(index.insert({"Lem", 1965}, 9), index_type::Change::group_created);

    const auto result = index.find_range(first, second);
    EXPECT_EQ(result.size(), 2u);
    EXPECT_TRUE(result.contains(5));
    EXPECT_TRUE(result.contains(7));
    EXPECT_FALSE(result.contains(9));
    EXPECT_TRUE(index.find_range({"Adams", 0}, {"Adams", 9999}).empty());
    EXPECT_THROW((void)index.find_range(second, first), std::invalid_argument);

    index.insert(second, 12);
    EXPECT_FALSE(result.contains(12));
    ASSERT_TRUE(index.find(second));
    EXPECT_TRUE(index.find(second)->get().contains(12));
}

TEST(IndexGroup, TagSelectsIndexEvenWithSameKeyType) {
    using string_index = Index<Book, std::string>;
    using year_index = Index<Book, int>;
    IndexGroup group(
        IndexSlot(ByAuthor{}, string_index(&Book::author, std::make_unique<AvlDict<std::string, ids>>())),
        IndexSlot(ByTitle{}, string_index(&Book::title, std::make_unique<SortedArrayDict<std::string, ids>>())),
        IndexSlot(ByYear{}, year_index(&Book::year, std::make_unique<AvlDict<int, ids>>())));

    static_assert(std::same_as<decltype(group.get(ByAuthor{})), string_index&>);
    static_assert(std::same_as<decltype(group.get(ByTitle{})), string_index&>);
    static_assert(std::same_as<decltype(std::as_const(group).get(ByYear{})), const year_index&>);
    static_assert(!has_index<decltype(group), UnknownTag>);

    Book book{"Lem", "Solaris", 1961};
    const auto prepared = group.prepare(book);
    book.title = "The Invincible";
    group.insert_prepared(prepared, 7);
    group.insert(Book{"Lem", "Eden", 1959}, 8);

    const auto& by_author = std::as_const(group).get(ByAuthor{});
    const auto& by_title = std::as_const(group).get(ByTitle{});
    const auto& by_year = std::as_const(group).get(ByYear{});
    ASSERT_TRUE(by_author.find("Lem"));
    ASSERT_TRUE(by_title.find("Solaris"));
    EXPECT_EQ(by_author.find("Lem")->get().size(), 2u);
    EXPECT_TRUE(by_title.find("Solaris")->get().contains(7));
    EXPECT_FALSE(by_title.find("Lem"));
    EXPECT_FALSE(by_title.find("The Invincible"));
    EXPECT_TRUE(by_year.find_range(1959, 1961).contains(7));
    EXPECT_TRUE(by_year.find_range(1959, 1961).contains(8));
}

TEST(IndexGroup, FailedUpdateRollsBackOldAndNewGroups) {
    using string_index = Index<Book, std::string>;
    using year_index = Index<Book, int>;
    bool fail_year_compare = false;
    auto compare_year = [&](int left, int right) {
        if (fail_year_compare) {
            throw std::runtime_error("year comparison failed");
        }
        return left < right;
    };
    IndexGroup group(
        IndexSlot(ByAuthor{}, string_index(&Book::author, std::make_unique<SortedArrayDict<std::string, ids>>())),
        IndexSlot(ByTitle{}, string_index(&Book::title, std::make_unique<AvlDict<std::string, ids>>())),
        IndexSlot(ByYear{}, year_index(&Book::year, std::make_unique<AvlDict<int, ids>>(compare_year))));

    group.insert(Book{"Lem", "Solaris", 1961}, 7);
    fail_year_compare = true;
    EXPECT_THROW(group.insert(Book{"Lem", "Eden", 1959}, 8), std::runtime_error);
    fail_year_compare = false;

    const auto author = group.get(ByAuthor{}).find("Lem");
    ASSERT_TRUE(author);
    EXPECT_EQ(author->get().size(), 1u);
    EXPECT_TRUE(author->get().contains(7));
    EXPECT_FALSE(group.get(ByTitle{}).find("Eden"));
    EXPECT_FALSE(group.get(ByYear{}).find(1959));
}

} // namespace
