#include "student_catalog.hpp"

#include "dictionaries/avl_dict.hpp"
#include "dictionaries/sorted_array_dict.hpp"

#include <cmath>
#include <iterator>
#include <limits>
#include <memory>
#include <random>
#include <stdexcept>
#include <string_view>
#include <utility>

namespace students {
namespace {

// create dict -> put into index -- add tag --> return IndexSlot
template <typename Key, typename Tag, typename Extractor>
auto make_slot(Tag tag, Extractor extractor, Backend backend) {
    using group_type = Set<RecordId>;
    std::unique_ptr<IDict<Key, group_type>> dictionary;
    switch (backend) {
        case Backend::avl:
            dictionary = std::make_unique<AvlDict<Key, group_type>>();
            break;
        case Backend::sorted_array:
            dictionary = std::make_unique<SortedArrayDict<Key, group_type>>();
            break;
        default:
            throw std::invalid_argument("unknown student index backend");
    }
    return IndexSlot(tag, Index<Student, Key>(std::move(extractor), std::move(dictionary)));
}

template <typename Key>
Set<RecordId> copy_matches(const Index<Student, Key>& index, const Key& key) {
    const auto found = index.find(key);
    return found ? found->get() : Set<RecordId>{};
}

bool valid_year(int year) {
    return year >= 1 && year <= 9999;
}

void validate_score(double score) {
    // nan cannot be used as an ordered dictionary key
    if (!std::isfinite(score) || score < 0.0 || score > 5.0) {
        throw std::invalid_argument("average score must be between 0 and 5");
    }
}

void validate_student(const Student& student) {
    if (student.id <= 0) {
        throw std::invalid_argument("student id must be positive");
    }
    if (student.first_name.find_first_not_of(" \t\r\n\v\f") == std::string::npos
        || student.last_name.find_first_not_of(" \t\r\n\v\f") == std::string::npos) {
        throw std::invalid_argument("first and last names must not be blank");
    }
    if (!valid_year(student.birth_year)) {
        throw std::invalid_argument("birth year must be between 1 and 9999");
    }
    validate_score(student.average_score);
}

ArraySequence<Student> copy_records(const auto& source) {
    ArraySequence<Student> records;
    records.reserve(source.size());
    for (RecordId position = 0; position < source.size(); ++position) {
        records.append(source.at(position));
    }
    return records;
}

struct FirstName {
    std::string_view text;
    bool feminine;
};

struct LastName {
    std::string_view masculine;
    std::string_view feminine;
};

template <typename Collection>
Collection generate(const GenerationOptions& options, Collection collection) {
    if (!valid_year(options.first_year) || !valid_year(options.last_year)
        || options.first_year > options.last_year) {
        throw std::invalid_argument("invalid birth year range");
    }
    if (options.count > static_cast<std::size_t>(std::numeric_limits<int>::max())) {
        throw std::length_error("student count exceeds available ids");
    }

    constexpr FirstName first_names[] = {
        {"Анна", true}, {"Иван", false}, {"Мария", true}, {"Павел", false}, {"София", true}, {"Артём", false}
    };
    constexpr LastName last_names[] = {
        {"Иванов", "Иванова"}, {"Петров", "Петрова"}, {"Смирнов", "Смирнова"},
        {"Ким", "Ким"}, {"Орлов", "Орлова"}, {"Волков", "Волкова"}
    };
    std::mt19937 random_engine(options.seed);
    std::uniform_int_distribution<std::size_t> first_name(0, std::size(first_names) - 1);
    std::uniform_int_distribution<std::size_t> last_name(0, std::size(last_names) - 1);
    std::uniform_int_distribution<int> birth_year(options.first_year, options.last_year);
    std::uniform_int_distribution<int> score_hundredths(0, 500);

    for (std::size_t position = 0; position < options.count; ++position) {
        const auto& name = first_names[first_name(random_engine)];
        const auto& surname = last_names[last_name(random_engine)];
        collection.append(Student{
            static_cast<int>(position + 1),
            std::string(name.text),
            std::string(name.feminine ? surname.feminine : surname.masculine),
            birth_year(random_engine),
            score_hundredths(random_engine) / 100.0
        });
    }
    return collection;
}

} // namespace

StudentRoster::StudentRoster()
    : records_(IndexGroup(make_slot<int>(detail::ById{}, &Student::id, Backend::avl))) {}

bool StudentRoster::contains_id(int id) const {
    return records_.get(detail::ById{}).find(id).has_value();
}

RecordId StudentRoster::append(Student student) {
    validate_student(student);
    if (contains_id(student.id)) {
        throw std::invalid_argument("student id already exists");
    }
    return records_.append(std::move(student));
}

StudentRoster generate_students(const GenerationOptions& options) {
    return generate(options, StudentRoster{});
}

StudentCatalog generate_student_catalog(const GenerationOptions& options, Backend backend) {
    return generate(options, StudentCatalog(backend));
}

StudentCatalog::StudentCatalog(Backend backend)
    : StudentCatalog(ArraySequence<Student>{}, backend) {}

StudentCatalog::StudentCatalog(ArraySequence<Student> records, Backend backend)
    : backend_(backend),
      records_(std::move(records), IndexGroup(
          make_slot<int>(detail::ById{}, &Student::id, backend),
          make_slot<int>(detail::ByYear{}, &Student::birth_year, backend),
          make_slot<std::string>(detail::ByFirstName{}, &Student::first_name, backend),
          make_slot<std::string>(detail::ByLastName{}, &Student::last_name, backend),
          make_slot<detail::last_name_year_key>(detail::ByLastNameAndYear{}, [](const Student& student) {
              return detail::last_name_year_key{student.last_name, student.birth_year};
          }, backend),
          make_slot<double>(detail::ByScore{}, &Student::average_score, backend))) {}

StudentCatalog::StudentCatalog(const StudentRoster& roster, Backend backend)
    : StudentCatalog(copy_records(roster), backend) {}

StudentCatalog StudentCatalog::reindexed(Backend backend) const {
    return StudentCatalog(copy_records(*this), backend);
}

RecordId StudentCatalog::append(Student student) {
    validate_student(student);
    if (contains_id(student.id)) {
        throw std::invalid_argument("student id already exists");
    }
    return records_.append(std::move(student));
}

bool StudentCatalog::contains_id(int id) const {
    return records_.get(detail::ById{}).find(id).has_value();
}

Set<RecordId> StudentCatalog::find_by_id(int id) const {
    return copy_matches(records_.get(detail::ById{}), id);
}

Set<RecordId> StudentCatalog::find_by_year(int year) const {
    return copy_matches(records_.get(detail::ByYear{}), year);
}

Set<RecordId> StudentCatalog::find_year_range(int lower, int upper) const {
    return records_.get(detail::ByYear{}).find_range(lower, upper);
}

Set<RecordId> StudentCatalog::find_by_first_name(const std::string& first_name) const {
    return copy_matches(records_.get(detail::ByFirstName{}), first_name);
}

Set<RecordId> StudentCatalog::find_by_last_name(const std::string& last_name) const {
    return copy_matches(records_.get(detail::ByLastName{}), last_name);
}

Set<RecordId> StudentCatalog::find_by_last_name_and_year(const std::string& last_name, int year) const {
    return copy_matches(records_.get(detail::ByLastNameAndYear{}), detail::last_name_year_key{last_name, year});
}

Set<RecordId> StudentCatalog::find_last_name_year_range(const std::string& last_name, int lower, int upper) const {
    return records_.get(detail::ByLastNameAndYear{}).find_range({last_name, lower}, {last_name, upper});
}

Set<RecordId> StudentCatalog::find_by_score(double score) const {
    validate_score(score);
    return copy_matches(records_.get(detail::ByScore{}), score);
}

Set<RecordId> StudentCatalog::find_score_range(double lower, double upper) const {
    validate_score(lower);
    validate_score(upper);
    return records_.get(detail::ByScore{}).find_range(lower, upper);
}

} // namespace students
