#pragma once

#include "containers/array_sequence.hpp"
#include "students/student_catalog.hpp"

#include <cstddef>
#include <cstdint>
#include <functional>
#include <iosfwd>
#include <string_view>

namespace student_benchmark {

enum class Order { ascending, descending, random };
enum class Operation { build, find_id_hit, find_id_miss, find_last_name_year_range };

struct Sample {
    std::size_t size;
    Order order;
    std::size_t repeat;
    std::uint32_t seed;
    students::Backend backend;
    Operation operation;
    std::size_t operations;
    std::size_t matches;
    double milliseconds;

    [[nodiscard]] double ns_per_operation() const noexcept {
        return milliseconds * 1000000.0 / static_cast<double>(operations);
    }
};

struct QueryTiming {
    double build_ms;
    double search_us;
};

struct QueryComparison {
    static constexpr std::size_t search_repetitions = 31;

    QueryTiming avl;
    QueryTiming sorted_array;
    std::size_t matches;
};

using catalog_query = std::function<Set<RecordId>(const students::StudentCatalog&)>;

[[nodiscard]] QueryComparison compare_query(const students::StudentCatalog& source, const catalog_query& query);
[[nodiscard]] std::string_view csv_name(Order order);
[[nodiscard]] std::string_view csv_name(Operation operation);
[[nodiscard]] ArraySequence<Sample> run_comparison(const students::StudentRoster& roster,
                                                   std::size_t repeat, std::uint32_t seed);
void write_csv(std::ostream& output, const ArraySequence<Sample>& samples);

} // namespace student_benchmark
