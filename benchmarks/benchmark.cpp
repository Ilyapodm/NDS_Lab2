#include "student_benchmark.hpp"

#include <charconv>
#include <cstddef>
#include <cstdint>
#include <exception>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <limits>
#include <stdexcept>
#include <string>
#include <string_view>
#include <utility>

namespace {

constexpr std::uint32_t base_seed = 2026;
constexpr std::size_t default_sizes[] = {500, 2000, 8000, 16000};

std::size_t positive_number(std::string_view text, std::size_t limit) {
    std::size_t value = 0;
    const auto end = text.data() + text.size();
    const auto result = std::from_chars(text.data(), end, value);
    if (result.ec != std::errc{} || result.ptr != end || value == 0 || value > limit) {
        throw std::invalid_argument("expected a positive integer in range: " + std::string(text));
    }
    return value;
}

void run_size(ArraySequence<student_benchmark::Sample>& output, std::size_t size, std::size_t repeats) {
    for (std::size_t repeat = 0; repeat < repeats; ++repeat) {
        const auto seed = base_seed + static_cast<std::uint32_t>(repeat);
        const auto original = students::generate_students({.count = size, .seed = seed});
        students::StudentRoster roster;
        for (RecordId id = 0; id < original.size(); ++id) {
            auto student = original.at(id);
            // leave gaps for unsuccessful lookups between existing ids
            student.id *= 2;
            roster.append(std::move(student));
        }
        const auto samples = student_benchmark::run_comparison(roster, repeat, seed);
        for (std::size_t i = 0; i < samples.size(); ++i) {
            output.append(samples[i]);
        }
    }
    std::cout << "completed n=" << size << '\n';
}

} // namespace

int main(int argc, char* argv[]) {
    try {
        if (argc > 1 && std::string_view(argv[1]) == "--help") {
            std::cout << "usage: bench_students [output.csv] [repeats] [sizes...]\n"
                      << "default: benchmarks/results/students.csv, 5 repeats, sizes 500 2000 8000 16000\n";
            return 0;
        }
        const auto size_limit = static_cast<std::size_t>(std::numeric_limits<int>::max() / 2);
        const auto repeats = argc > 2 ? positive_number(argv[2], UINT32_MAX - base_seed) : 5;
        ArraySequence<std::size_t> sizes;
        for (int arg = 3; arg < argc; ++arg) {
            const auto size = positive_number(argv[arg], size_limit);
            for (std::size_t i = 0; i < sizes.size(); ++i) {
                if (sizes[i] == size) {
                    throw std::invalid_argument("duplicate dataset size");
                }
            }
            sizes.append(size);
        }
        if (sizes.empty()) {
            for (auto size : default_sizes) {
                sizes.append(size);
            }
        }

        const std::filesystem::path path = argc > 1 ? argv[1] : "benchmarks/results/students.csv";
        if (path.has_parent_path()) {
            std::filesystem::create_directories(path.parent_path());
        }
        ArraySequence<student_benchmark::Sample> samples;
        for (std::size_t i = 0; i < sizes.size(); ++i) {
            run_size(samples, sizes[i], repeats);
        }
        std::ofstream output;
        output.exceptions(std::ios::badbit | std::ios::failbit);
        output.open(path);
        student_benchmark::write_csv(output, samples);
        output.close();
        std::cout << "saved " << path << '\n';
        return 0;
    } catch (const std::exception& error) {
        std::cerr << "benchmark failed: " << error.what() << '\n';
        return 1;
    }
}
