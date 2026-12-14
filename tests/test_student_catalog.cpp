#include "students/student_catalog.hpp"

#include <gtest/gtest.h>

#include <limits>
#include <stdexcept>

namespace {

using students::Backend;
using students::Student;
using students::StudentCatalog;
using students::StudentRoster;

template <typename Predicate>
Set<RecordId> linear_find(const StudentRoster& roster, Predicate matches) {
    Set<RecordId> result;
    for (RecordId id = 0; id < roster.size(); ++id) {
        if (matches(roster.at(id))) {
            result.insert(id);
        }
    }
    return result;
}

TEST(StudentCatalog, BothBackendsMatchLinearSearch) {
    auto roster = students::generate_students({.count = 24, .seed = 17, .first_year = 2003, .last_year = 2005});
    const auto first_manual = roster.append({100, "Анна", "Ким", 2003, 4.5});
    roster.append({101, "Иван", "Ким", 2005, 4.5});
    roster.append({102, "Мария", "Ким", 2003, 5.0});
    roster.append({103, "Павел", "Орлов", 2005, 4.0});

    const StudentCatalog avl(roster, Backend::avl);
    const StudentCatalog array(roster, Backend::sorted_array);
    ASSERT_EQ(avl.size(), roster.size());
    ASSERT_EQ(array.size(), roster.size());
    EXPECT_EQ(avl.at(first_manual).id, 100);
    for (RecordId id = 0; id < roster.size(); ++id) {
        EXPECT_EQ(avl.at(id), roster.at(id));
        EXPECT_EQ(array.at(id), roster.at(id));
    }

    const auto verify = [&](const auto& search, const auto& matches) {
        const auto expected = linear_find(roster, matches);
        EXPECT_EQ(search(avl), expected);
        EXPECT_EQ(search(array), expected);
    };
    verify([](const auto& catalog) { return catalog.find_by_id(100); },
           [](const Student& student) { return student.id == 100; });
    verify([](const auto& catalog) { return catalog.find_by_id(999); },
           [](const Student& student) { return student.id == 999; });
    verify([](const auto& catalog) { return catalog.find_by_year(2005); },
           [](const Student& student) { return student.birth_year == 2005; });
    verify([](const auto& catalog) { return catalog.find_year_range(2003, 2004); },
           [](const Student& student) { return 2003 <= student.birth_year && student.birth_year <= 2004; });
    verify([](const auto& catalog) { return catalog.find_by_first_name("Анна"); },
           [](const Student& student) { return student.first_name == "Анна"; });
    verify([](const auto& catalog) { return catalog.find_by_first_name("анна"); },
           [](const Student& student) { return student.first_name == "анна"; });
    verify([](const auto& catalog) { return catalog.find_by_last_name("Ким"); },
           [](const Student& student) { return student.last_name == "Ким"; });
    verify([](const auto& catalog) { return catalog.find_by_last_name_and_year("Ким", 2003); },
           [](const Student& student) { return student.last_name == "Ким" && student.birth_year == 2003; });
    verify([](const auto& catalog) { return catalog.find_last_name_year_range("Ким", 2003, 2004); },
           [](const Student& student) {
               return student.last_name == "Ким" && 2003 <= student.birth_year && student.birth_year <= 2004;
           });
    verify([](const auto& catalog) { return catalog.find_by_score(4.5); },
           [](const Student& student) { return student.average_score == 4.5; });
    verify([](const auto& catalog) { return catalog.find_score_range(4.5, 5.0); },
           [](const Student& student) { return 4.5 <= student.average_score && student.average_score <= 5.0; });
}

TEST(StudentCatalog, BuildsFromSavedRecordsAndCanBeRebuiltAfterAppend) {
    const students::GenerationOptions options{.count = 12, .seed = 11, .first_year = 2006, .last_year = 2006};
    auto roster = students::generate_students(options);
    const auto repeated = students::generate_students(options);
    ASSERT_EQ(roster.size(), 12u);
    for (RecordId id = 0; id < roster.size(); ++id) {
        EXPECT_EQ(roster.at(id), repeated.at(id));
        EXPECT_EQ(roster.at(id).birth_year, 2006);
    }

    const StudentCatalog first(roster, Backend::avl);
    const auto added = roster.append({100, "Анна", "Орлова", 2005, 5.0});
    EXPECT_TRUE(first.find_by_id(100).empty());

    const StudentCatalog rebuilt(roster, Backend::sorted_array);
    EXPECT_TRUE(rebuilt.find_by_id(100).contains(added));
    EXPECT_EQ(rebuilt.at(added), roster.at(added));
}

TEST(StudentCatalog, AppendingToLiveAvlCatalogUpdatesEveryIndex) {
    const students::GenerationOptions options{.count = 12, .seed = 11, .first_year = 2006, .last_year = 2006};
    auto catalog = students::generate_student_catalog(options);
    const auto roster = students::generate_students(options);
    ASSERT_EQ(catalog.size(), roster.size());
    for (RecordId id = 0; id < roster.size(); ++id) {
        EXPECT_EQ(catalog.at(id), roster.at(id));
    }
    EXPECT_TRUE(catalog.find_by_id(100).empty());

    const Student student{100, "Анна", "Ким", 2004, 4.5};
    const auto position = catalog.append(student);
    EXPECT_EQ(position, roster.size());
    EXPECT_EQ(catalog.at(position), student);
    EXPECT_TRUE(catalog.find_by_id(100).contains(position));
    EXPECT_TRUE(catalog.find_by_first_name("Анна").contains(position));
    EXPECT_TRUE(catalog.find_by_last_name("Ким").contains(position));
    EXPECT_TRUE(catalog.find_by_year(2004).contains(position));
    EXPECT_TRUE(catalog.find_by_last_name_and_year("Ким", 2004).contains(position));
    EXPECT_TRUE(catalog.find_by_score(4.5).contains(position));

    EXPECT_THROW(catalog.append({100, "Пётр", "Орлов", 2005, 3.0}), std::invalid_argument);
    EXPECT_EQ(catalog.size(), roster.size() + 1);
    EXPECT_TRUE(catalog.find_by_first_name("Пётр").empty());
    EXPECT_EQ(catalog.at(position), student);
}

TEST(StudentCatalog, SwitchingDictionariesPreservesRecordsAndSearchResults) {
    auto array = students::generate_student_catalog({.count = 12, .seed = 42}, Backend::sorted_array);
    ASSERT_EQ(array.backend(), Backend::sorted_array);
    const auto first_position = array.append({100, "Анна", "Ким", 2004, 4.5});

    auto tree = array.reindexed(Backend::avl);
    ASSERT_EQ(tree.backend(), Backend::avl);
    EXPECT_TRUE(tree.find_by_id(100).contains(first_position));
    const auto second_position = tree.append({50, "Иван", "Ким", 2005, 4.0});

    const auto rebuilt = tree.reindexed(Backend::sorted_array);
    ASSERT_EQ(rebuilt.backend(), Backend::sorted_array);
    ASSERT_EQ(rebuilt.size(), tree.size());
    for (RecordId id = 0; id < tree.size(); ++id) {
        EXPECT_EQ(rebuilt.at(id), tree.at(id));
    }
    EXPECT_TRUE(rebuilt.find_by_id(50).contains(second_position));
    EXPECT_EQ(rebuilt.find_by_first_name("Анна"), tree.find_by_first_name("Анна"));
    EXPECT_EQ(rebuilt.find_by_last_name("Ким"), tree.find_by_last_name("Ким"));
    EXPECT_EQ(rebuilt.find_year_range(2004, 2005), tree.find_year_range(2004, 2005));
    EXPECT_EQ(rebuilt.find_last_name_year_range("Ким", 2004, 2005), tree.find_last_name_year_range("Ким", 2004, 2005));
    EXPECT_EQ(rebuilt.find_score_range(4.0, 4.5), tree.find_score_range(4.0, 4.5));
    EXPECT_FALSE(array.contains_id(50));
}

TEST(StudentRoster, GeneratesMasculineAndFeminineSurnameForms) {
    const auto roster = students::generate_students({.count = 256, .seed = 42});
    bool saw_ivanov = false;
    bool saw_ivanova = false;
    bool saw_feminine_kim = false;
    for (RecordId id = 0; id < roster.size(); ++id) {
        const auto& student = roster.at(id);
        const bool feminine = student.first_name == "Анна" || student.first_name == "Мария"
                           || student.first_name == "София";
        if (student.last_name == "Ким") {
            saw_feminine_kim |= feminine;
        } else {
            EXPECT_EQ(student.last_name.ends_with("а"), feminine) << student.first_name << ' ' << student.last_name;
        }
        saw_ivanov |= student.last_name == "Иванов";
        saw_ivanova |= student.last_name == "Иванова";
    }
    EXPECT_TRUE(saw_ivanov);
    EXPECT_TRUE(saw_ivanova);
    EXPECT_TRUE(saw_feminine_kim);
}

TEST(StudentRoster, RejectsDuplicateIdsAndInvalidInput) {
    StudentRoster roster;
    EXPECT_EQ(roster.append({7, "Анна", "Ким", 2004, 4.5}), 0u);
    EXPECT_THROW(roster.append({7, "Иван", "Ким", 2000, 3.0}), std::invalid_argument);
    EXPECT_THROW(roster.append({0, "Иван", "Ким", 2000, 3.0}), std::invalid_argument);
    EXPECT_THROW(roster.append({8, " ", "Ким", 2000, 3.0}), std::invalid_argument);
    EXPECT_THROW(roster.append({8, "Иван", "Ким", 0, 3.0}), std::invalid_argument);
    const auto nan = std::numeric_limits<double>::quiet_NaN();
    EXPECT_THROW(roster.append({8, "Иван", "Ким", 2000, nan}), std::invalid_argument);
    EXPECT_THROW((void)students::generate_students({.first_year = 2005, .last_year = 2004}), std::invalid_argument);
    EXPECT_EQ(roster.size(), 1u);

    const StudentCatalog catalog(roster, Backend::avl);
    EXPECT_THROW((void)catalog.find_score_range(5.0, 4.0), std::invalid_argument);
    EXPECT_THROW((void)catalog.find_by_score(nan), std::invalid_argument);
}

} // namespace
