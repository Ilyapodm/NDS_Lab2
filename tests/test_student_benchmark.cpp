#include "student_benchmark.hpp"

#include <gtest/gtest.h>

#include <algorithm>
#include <limits>
#include <sstream>
#include <stdexcept>

TEST(StudentBenchmark, ComparesManualAndGeneratedIdsAndWritesAllMeasurements) {
    using namespace student_benchmark;

    auto roster = students::generate_students({.count = 12, .seed = 42});
    roster.append({std::numeric_limits<int>::max(), "Анна", "Ким", 2000, 4.5});
    roster.append({50, "Иван", "Ким", 2000, 4.5});

    const auto samples = run_comparison(roster, 1, 2026);
    ASSERT_EQ(samples.size(), 24u);
    for (std::size_t i = 0; i < samples.size(); ++i) {
        const auto& sample = samples[i];
        EXPECT_EQ(sample.size, roster.size());
        EXPECT_EQ(sample.repeat, 1u);
        EXPECT_EQ(sample.seed, 2026u);
        if (sample.operation == Operation::find_id_hit) {
            EXPECT_EQ(sample.matches, sample.operations);
        }
        if (sample.operation == Operation::find_id_miss) {
            EXPECT_EQ(sample.matches, 0u);
        }
        std::size_t paired = 0;
        for (std::size_t j = 0; j < samples.size(); ++j) {
            const auto& other = samples[j];
            if (other.backend != sample.backend && other.order == sample.order && other.operation == sample.operation) {
                EXPECT_EQ(other.matches, sample.matches);
                EXPECT_EQ(other.operations, sample.operations);
                ++paired;
            }
        }
        EXPECT_EQ(paired, 1u);
    }
    EXPECT_EQ(roster.at(12).id, std::numeric_limits<int>::max());
    EXPECT_EQ(roster.at(13).id, 50);
    std::ostringstream output;
    write_csv(output, samples);
    const auto csv = output.str();
    EXPECT_TRUE(csv.starts_with("n,order,repeat,seed,backend,operation"));
    EXPECT_EQ(std::count(csv.begin(), csv.end(), '\n'), 25);
}

TEST(StudentBenchmark, MeasuresTheSameQueryForBothDictionariesOnCurrentRecords) {
    using students::Backend;
    students::StudentCatalog source(Backend::sorted_array);
    source.append({90, "Анна", "Ким", 2004, 4.0});
    source.append({12, "Иван", "Ким", 2005, 4.5});
    source.append({7, "Мария", "Орлова", 2004, 4.5});
    std::size_t avl_calls = 0;
    std::size_t array_calls = 0;

    const auto result = student_benchmark::compare_query(source, [&](const auto& catalog) {
        if (catalog.backend() == Backend::avl) {
            ++avl_calls;
        } else {
            ++array_calls;
        }
        EXPECT_EQ(catalog.at(0).id, 90);
        EXPECT_EQ(catalog.at(1).id, 12);
        return catalog.find_last_name_year_range("Ким", 2004, 2005);
    });

    const auto expected_calls = student_benchmark::QueryComparison::search_repetitions + 1;
    EXPECT_EQ(avl_calls, expected_calls);
    EXPECT_EQ(array_calls, expected_calls);
    EXPECT_EQ(result.matches, 2u);
    EXPECT_EQ(source.backend(), Backend::sorted_array);
    EXPECT_EQ(source.size(), 3u);

    const auto missing = student_benchmark::compare_query(source, [](const auto& catalog) {
        return catalog.find_by_id(999);
    });
    EXPECT_EQ(missing.matches, 0u);
}

TEST(StudentBenchmark, RejectsDifferentAnswersWithTheSameCount) {
    using students::Backend;
    students::StudentCatalog source;
    source.append({5, "Анна", "Ким", 2004, 4.0});
    source.append({7, "Иван", "Ким", 2005, 4.5});

    EXPECT_THROW((void)student_benchmark::compare_query(source, [](const auto& catalog) {
        return catalog.find_by_id(catalog.backend() == Backend::avl ? 5 : 7);
    }), std::runtime_error);
}
