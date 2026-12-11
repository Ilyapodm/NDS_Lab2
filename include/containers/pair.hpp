#pragma once

#include <concepts>

template <typename First, typename Second>
struct Pair {
    First first{};
    Second second{};

    friend constexpr bool operator==(const Pair&, const Pair&) = default;

    friend constexpr bool operator<(const Pair& left, const Pair& right)
        noexcept(noexcept(static_cast<bool>(left.first < right.first))
                 && noexcept(static_cast<bool>(left.second < right.second)))
        requires requires {
            { left.first < right.first } -> std::convertible_to<bool>;
            { left.second < right.second } -> std::convertible_to<bool>;
        }
    {
        // use ordering equivalence for the first component so equality is not required
        if (static_cast<bool>(left.first < right.first)) {
            return true;
        }
        if (static_cast<bool>(right.first < left.first)) {
            return false;
        }
        return static_cast<bool>(left.second < right.second);
    }
};
