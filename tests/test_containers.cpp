#include "containers/array_sequence.hpp"
#include "containers/dynamic_array.hpp"

#include <gtest/gtest.h>

#include <stdexcept>
#include <string>
#include <utility>

TEST(DynamicArray, EmptyArrayRejectsInvalidIndices) {
    DynamicArray<int> values;
    EXPECT_TRUE(values.empty());
    EXPECT_EQ(values.size(), 0u);
    EXPECT_THROW(values.at(0), std::out_of_range);
    EXPECT_THROW(values.insert(1, 10), std::out_of_range);
    EXPECT_THROW(values.erase(0), std::out_of_range);
    EXPECT_TRUE(values.empty());
}

TEST(DynamicArray, PushBackPreservesOrderAfterGrowth) {
    DynamicArray<int> values;
    values.push_back(10);
    values.push_back(30);
    values.push_back(40);
    ASSERT_EQ(values.size(), 3u);
    EXPECT_GE(values.capacity(), values.size());
    EXPECT_EQ(values[0], 10);
    EXPECT_EQ(values[1], 30);
    EXPECT_EQ(values[2], 40);
}

TEST(DynamicArray, InsertsAndErasesInReservedBuffer) {
    DynamicArray<int> values;
    // reserve room to exercise insertion into the existing buffer
    values.reserve(4);
    values.push_back(10);
    values.push_back(30);
    values.push_back(40);
    const auto capacity = values.capacity();

    values.insert(1, 20);
    ASSERT_EQ(values.size(), 4u);
    EXPECT_EQ(values[0], 10);
    EXPECT_EQ(values[1], 20);
    EXPECT_EQ(values[2], 30);
    EXPECT_EQ(values[3], 40);
    EXPECT_EQ(values.capacity(), capacity);

    values.erase(2);
    ASSERT_EQ(values.size(), 3u);
    EXPECT_EQ(values[0], 10);
    EXPECT_EQ(values[1], 20);
    EXPECT_EQ(values[2], 40);
    EXPECT_EQ(values.capacity(), capacity);
}

TEST(DynamicArray, InsertsAnExistingElementDuringGrowth) {
    DynamicArray<std::string> values;
    values.reserve(2);
    values.push_back("first");
    values.push_back("last");
    ASSERT_EQ(values.size(), values.capacity());

    // the argument refers to the old buffer that insertion will replace
    values.insert(1, values[0]);

    ASSERT_EQ(values.size(), 3u);
    EXPECT_EQ(values[0], "first");
    EXPECT_EQ(values[1], "first");
    EXPECT_EQ(values[2], "last");
}

TEST(DynamicArray, CopiesAreIndependentAndMoveTransfersElements) {
    DynamicArray<std::string> original;
    original.push_back("original");

    auto copy = original;
    copy.at(0) = "copy";
    EXPECT_EQ(original.at(0), "original");

    auto moved = std::move(copy);
    ASSERT_EQ(moved.size(), 1u);
    EXPECT_EQ(moved.at(0), "copy");
    EXPECT_TRUE(copy.empty());
}

TEST(ArraySequence, AppendInsertAndErasePreserveOrder) {
    ArraySequence<int> sequence;
    sequence.append(1);
    sequence.append(3);
    sequence.insert_at(1, 2);
    ASSERT_EQ(sequence.size(), 3u);
    EXPECT_EQ(sequence.at(0), 1);
    EXPECT_EQ(sequence.at(1), 2);
    EXPECT_EQ(sequence.at(2), 3);

    sequence.erase_at(0);
    sequence.pop_back();
    ASSERT_EQ(sequence.size(), 1u);
    EXPECT_EQ(sequence.at(0), 2);
}

TEST(ArraySequence, ClearsAndAllowsReuse) {
    ArraySequence<int> sequence;
    sequence.reserve(4);
    sequence.append(1);
    const auto capacity = sequence.capacity();
    sequence.clear();

    // reserved storage remains available even though there are no live elements
    EXPECT_TRUE(sequence.empty());
    EXPECT_EQ(sequence.capacity(), capacity);
    EXPECT_THROW(sequence.at(0), std::out_of_range);
    sequence.append(7);
    EXPECT_EQ(sequence.at(0), 7);
}

TEST(ArraySequence, RejectsInvalidPositions) {
    ArraySequence<int> sequence;
    sequence.append(5);
    const auto& read_only = sequence;

    EXPECT_THROW(read_only.at(1), std::out_of_range);
    EXPECT_THROW(sequence.insert_at(2, 9), std::out_of_range);
    EXPECT_THROW(sequence.erase_at(1), std::out_of_range);
    ASSERT_EQ(sequence.size(), 1u);
    EXPECT_EQ(read_only[0], 5);
}
