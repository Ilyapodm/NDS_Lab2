#pragma once

#include <string>

namespace students {

struct Student {
    int id = 0;
    std::string first_name;
    std::string last_name;
    int birth_year = 2000;
    double average_score = 0.0;

    bool operator==(const Student&) const = default;
};

} // namespace students
