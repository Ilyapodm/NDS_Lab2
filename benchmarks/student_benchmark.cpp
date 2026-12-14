#include "student_benchmark.hpp"

#include <algorithm>
#include <chrono>
#include <iomanip>
#include <locale>
#include <ostream>
#include <random>
#include <stdexcept>
#include <string>
#include <utility>

namespace student_benchmark {

namespace {

using clock_type = std::chrono::steady_clock;
using students::Backend;
using students::StudentCatalog;
using students::StudentRoster;

constexpr std::size_t exact_queries = 30000;
constexpr std::size_t range_queries = 32;
constexpr Order orders[] = {Order::ascending, Order::descending, Order::random};

struct RangeQuery {
    std::string last_name;
    int first_year;
    int last_year;
};

struct IdQuery {
    int hit;
    int miss;
};

struct Queries {
    ArraySequence<IdQuery> ids;
    ArraySequence<RangeQuery> ranges;
};

struct Measurement {
    double milliseconds;
    std::size_t matches;
};

struct MeasuredQuery {
    QueryTiming timing;
    Set<RecordId> answer;
};

StudentRoster ordered_roster(const StudentRoster& original, Order order, std::uint32_t seed) {
    ArraySequence<RecordId> positions;
    positions.reserve(original.size());
    for (RecordId id = 0; id < original.size(); ++id) {
        positions.append(id);
    }
    if (order == Order::random) {
        std::mt19937 random(seed);
        for (auto remaining = positions.size(); remaining > 1; --remaining) {
            std::uniform_int_distribution<std::size_t> pick(0, remaining - 1);
            std::swap(positions[remaining - 1], positions[pick(random)]);
        }
    } else {
        auto* first = &positions[0];
        std::sort(first, first + positions.size(), [&](RecordId left, RecordId right) {
            return order == Order::ascending ? original.at(left).id < original.at(right).id
                                             : original.at(left).id > original.at(right).id;
        });
    }

    StudentRoster roster;
    for (RecordId position = 0; position < positions.size(); ++position) {
        roster.append(original.at(positions[position]));
    }
    return roster;
}

Queries make_queries(const StudentRoster& original, std::uint32_t seed) {
    std::mt19937 random(seed);
    std::uniform_int_distribution<RecordId> pick(0, original.size() - 1);
    Queries queries;
    queries.ids.reserve(exact_queries);
    for (std::size_t i = 0; i < exact_queries; ++i) {
        const int id = original.at(pick(random)).id;
        // prefer a gap near a hit and use a negative id when the predecessor exists
        queries.ids.append(IdQuery{id, original.contains_id(id - 1) ? -id : id - 1});
    }
    queries.ranges.reserve(range_queries);
    for (std::size_t i = 0; i < range_queries; ++i) {
        const auto& student = original.at(pick(random));
        queries.ranges.append(RangeQuery{student.last_name, student.birth_year, std::min(student.birth_year + 1, 9999)});
    }
    return queries;
}

ArraySequence<Set<RecordId>> reference_ranges(const StudentRoster& roster, const Queries& queries) {
    ArraySequence<Set<RecordId>> answers;
    answers.reserve(queries.ranges.size());
    for (std::size_t i = 0; i < queries.ranges.size(); ++i) {
        const auto& query = queries.ranges[i];
        Set<RecordId> ids;
        for (RecordId id = 0; id < roster.size(); ++id) {
            const auto& student = roster.at(id);
            if (student.last_name == query.last_name && student.birth_year >= query.first_year
                && student.birth_year <= query.last_year) {
                ids.insert(id);
            }
        }
        answers.append(std::move(ids));
    }
    return answers;
}

double elapsed_ms(clock_type::time_point start) {
    return std::chrono::duration<double, std::milli>(clock_type::now() - start).count();
}

MeasuredQuery measure_query(const StudentCatalog& source, Backend backend, const catalog_query& query) {
    const auto build_start = clock_type::now();
    const auto catalog = source.reindexed(backend);
    const double build_ms = elapsed_ms(build_start);

    // warm up the lookup once and keep its answer for the comparison
    auto answer = query(catalog);
    double times[QueryComparison::search_repetitions];
    for (auto& microseconds : times) {
        const auto search_start = clock_type::now();
        const auto found = query(catalog);
        microseconds = std::chrono::duration<double, std::micro>(clock_type::now() - search_start).count();
        if (found.size() != answer.size()) {
            throw std::runtime_error("repeated query changed its result count");
        }
    }
    std::sort(times, times + QueryComparison::search_repetitions);
    return {{build_ms, times[QueryComparison::search_repetitions / 2]}, std::move(answer)};
}

template <typename Query, typename Search>
Measurement measure_search(const ArraySequence<Query>& queries, Search search) {
    std::size_t matches = 0;
    const auto start = clock_type::now();
    for (std::size_t i = 0; i < queries.size(); ++i) {
        matches += search(queries[i]);
    }
    return {elapsed_ms(start), matches};
}

Set<RecordId> search_range(const StudentCatalog& catalog, const RangeQuery& query) {
    return catalog.find_last_name_year_range(query.last_name, query.first_year, query.last_year);
}

void verify_results(const StudentRoster& roster, const StudentCatalog& catalog, const Queries& queries,
                    const ArraySequence<Set<RecordId>>& expected, std::size_t observed_range_matches) {
    if (catalog.size() != roster.size()) {
        throw std::runtime_error("catalog size differs from input");
    }
    for (RecordId id = 0; id < roster.size(); ++id) {
        if (catalog.at(id) != roster.at(id)) {
            throw std::runtime_error("catalog changed the source order");
        }
    }
    for (std::size_t i = 0; i < 16; ++i) {
        const auto query = queries.ids[i];
        const auto found = catalog.find_by_id(query.hit);
        if (found.size() != 1 || !catalog.find_by_id(query.miss).empty()) {
            throw std::runtime_error("unexpected exact search result");
        }
        found.for_each([&](RecordId id) {
            if (roster.at(id).id != query.hit) {
                throw std::runtime_error("exact search points to a different student");
            }
        });
    }
    std::size_t expected_range_matches = 0;
    for (std::size_t i = 0; i < queries.ranges.size(); ++i) {
        expected_range_matches += expected[i].size();
        if (search_range(catalog, queries.ranges[i]) != expected[i]) {
            throw std::runtime_error("range result differs from linear search");
        }
    }
    if (observed_range_matches != expected_range_matches) {
        throw std::runtime_error("unexpected range result count in timed batch");
    }
}

void run_backend(ArraySequence<Sample>& samples, const StudentRoster& roster, const Queries& queries,
                 const ArraySequence<Set<RecordId>>& expected, Backend backend, Order order,
                 std::size_t repeat, std::uint32_t seed) {
    const auto start = clock_type::now();
    const StudentCatalog catalog(roster, backend);
    const auto build_ms = elapsed_ms(start);

    const auto hit = measure_search(queries.ids, [&](const IdQuery& query) { return catalog.contains_id(query.hit); });
    const auto miss = measure_search(queries.ids, [&](const IdQuery& query) { return catalog.contains_id(query.miss); });
    const auto range = measure_search(queries.ranges, [&](const RangeQuery& query) {
        return search_range(catalog, query).size();
    });

    if (hit.matches != queries.ids.size() || miss.matches != 0) {
        throw std::runtime_error("unexpected exact search count in timed batch");
    }
    verify_results(roster, catalog, queries, expected, range.matches);

    const auto add_sample = [&](Operation operation, std::size_t count, Measurement measurement) {
        samples.append(Sample{roster.size(), order, repeat, seed, backend, operation, count,
                              measurement.matches, measurement.milliseconds});
    };
    add_sample(Operation::build, roster.size(), {build_ms, catalog.size()});
    add_sample(Operation::find_id_hit, queries.ids.size(), hit);
    add_sample(Operation::find_id_miss, queries.ids.size(), miss);
    add_sample(Operation::find_last_name_year_range, queries.ranges.size(), range);
}

} // namespace

QueryComparison compare_query(const StudentCatalog& source, const catalog_query& query) {
    if (source.size() == 0) {
        throw std::invalid_argument("comparison requires at least one student");
    }
    if (!query) {
        throw std::invalid_argument("comparison requires a query");
    }

    const auto avl = measure_query(source, Backend::avl, query);
    const auto array = measure_query(source, Backend::sorted_array, query);
    if (avl.answer != array.answer) {
        throw std::runtime_error("catalog backends returned different query results");
    }
    return {avl.timing, array.timing, avl.answer.size()};
}

std::string_view csv_name(Order order) {
    switch (order) {
        case Order::ascending: return "ascending";
        case Order::descending: return "descending";
        case Order::random: return "random";
    }
    throw std::invalid_argument("unknown input order");
}

std::string_view csv_name(Operation operation) {
    switch (operation) {
        case Operation::build: return "build";
        case Operation::find_id_hit: return "find_id_hit";
        case Operation::find_id_miss: return "find_id_miss";
        case Operation::find_last_name_year_range: return "find_last_name_year_range";
    }
    throw std::invalid_argument("unknown benchmark operation");
}

ArraySequence<Sample> run_comparison(const StudentRoster& original, std::size_t repeat, std::uint32_t seed) {
    if (original.size() == 0) {
        throw std::invalid_argument("comparison requires at least one student");
    }
    const auto queries = make_queries(original, seed ^ 0x9e3779b9u);
    const auto first = repeat % 2 == 0 ? Backend::avl : Backend::sorted_array;
    const auto second = first == Backend::avl ? Backend::sorted_array : Backend::avl;
    ArraySequence<Sample> samples;
    for (const auto order : orders) {
        const auto roster = ordered_roster(original, order, seed);
        const auto expected = reference_ranges(roster, queries);
        run_backend(samples, roster, queries, expected, first, order, repeat, seed);
        run_backend(samples, roster, queries, expected, second, order, repeat, seed);
    }
    return samples;
}

void write_csv(std::ostream& output, const ArraySequence<Sample>& samples) {
    output.imbue(std::locale::classic());
    output << std::setprecision(12)
           << "n,order,repeat,seed,backend,operation,operations,matches,total_ms,ns_per_operation\n";
    for (std::size_t i = 0; i < samples.size(); ++i) {
        const auto& sample = samples[i];
        output << sample.size << ',' << csv_name(sample.order) << ',' << sample.repeat << ',' << sample.seed << ','
               << (sample.backend == Backend::avl ? "avl" : "array") << ',' << csv_name(sample.operation) << ','
               << sample.operations << ',' << sample.matches << ',' << sample.milliseconds << ','
               << sample.ns_per_operation() << '\n';
    }
}

} // namespace student_benchmark
