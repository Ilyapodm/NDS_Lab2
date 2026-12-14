#pragma once

#include "containers/pair.hpp"  // for ByLastNameAndYear key
#include "indexing/indexed_collection.hpp"
#include "student.hpp"

#include <cstddef>
#include <cstdint>
#include <string>

namespace students {

// how to store dicts
enum class Backend { avl, sorted_array };

struct GenerationOptions {
    std::size_t count = 100;
    std::uint32_t seed = 42;
    int first_year = 1998;
    int last_year = 2007;
};

namespace detail {

// tags
struct ById {};
struct ByYear {};
struct ByFirstName {};
struct ByLastName {};
struct ByLastNameAndYear {};
struct ByScore {};

template <typename Tag, typename Key>
using slot = IndexSlot<Tag, Index<Student, Key>>;

using last_name_year_key = Pair<std::string, int>;
using id_slot = slot<ById, int>;

} // namespace detail


// collection of students + 1 avl index (id)
class StudentRoster {
public:
    StudentRoster();

    RecordId append(Student student);
    [[nodiscard]] std::size_t size() const noexcept { return records_.size(); }
    [[nodiscard]] bool contains_id(int id) const;
    [[nodiscard]] const Student& at(RecordId id) const & { return records_.at(id); }
    const Student& at(RecordId) const && = delete;

private:
    IndexedCollection<Student, detail::id_slot> records_;
};

[[nodiscard]] StudentRoster generate_students(const GenerationOptions& options);


class StudentCatalog {
public:
    explicit StudentCatalog(Backend backend = Backend::avl);
    StudentCatalog(const StudentRoster& roster, Backend backend);

    RecordId append(Student student);
    [[nodiscard]] Backend backend() const noexcept { return backend_; }
    [[nodiscard]] StudentCatalog reindexed(Backend backend) const;
    [[nodiscard]] std::size_t size() const noexcept { return records_.size(); }
    [[nodiscard]] const Student& at(RecordId id) const & { return records_.at(id); }
    const Student& at(RecordId) const && = delete;

    [[nodiscard]] bool contains_id(int id) const;
    [[nodiscard]] Set<RecordId> find_by_id(int id) const;
    [[nodiscard]] Set<RecordId> find_by_year(int year) const;
    [[nodiscard]] Set<RecordId> find_year_range(int lower, int upper) const;
    [[nodiscard]] Set<RecordId> find_by_first_name(const std::string& first_name) const;
    [[nodiscard]] Set<RecordId> find_by_last_name(const std::string& last_name) const;
    [[nodiscard]] Set<RecordId> find_by_last_name_and_year(const std::string& last_name, int year) const;
    [[nodiscard]] Set<RecordId> find_last_name_year_range(const std::string& last_name, int lower, int upper) const;
    [[nodiscard]] Set<RecordId> find_by_score(double score) const;
    [[nodiscard]] Set<RecordId> find_score_range(double lower, double upper) const;

private:
    StudentCatalog(ArraySequence<Student> records, Backend backend);

    Backend backend_;
    IndexedCollection<Student, detail::id_slot, detail::slot<detail::ByYear, int>,
                      detail::slot<detail::ByFirstName, std::string>,
                      detail::slot<detail::ByLastName, std::string>,
                      detail::slot<detail::ByLastNameAndYear, detail::last_name_year_key>,
                      detail::slot<detail::ByScore, double>> records_;
};

[[nodiscard]] StudentCatalog generate_student_catalog(const GenerationOptions& options, Backend backend = Backend::avl);

} // namespace students
