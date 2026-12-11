#pragma once

#include "dynamic_array.hpp"

#include <cstddef>
#include <utility>

template <typename T>
class ArraySequence {
public:
    [[nodiscard]] std::size_t size() const noexcept { 
        return elements_.size(); 
    }

    [[nodiscard]] std::size_t capacity() const noexcept { 
        return elements_.capacity(); 
    }

    [[nodiscard]] bool empty() const noexcept { 
        return elements_.empty(); 
    }

    T& operator[](std::size_t index) noexcept { 
        return elements_[index]; 
    }

    const T& operator[](std::size_t index) const noexcept { 
        return elements_[index]; 
    }

    T& at(std::size_t index) { 
        return elements_.at(index); 
    }

    const T& at(std::size_t index) const { 
        return elements_.at(index); 
    }

    void reserve(std::size_t capacity) requires requires(DynamicArray<T>& array) {
        array.reserve(capacity);
    } {
        elements_.reserve(capacity);
    }

    template <typename U>
        requires requires(DynamicArray<T>& array, U&& value) {
            array.push_back(std::forward<U>(value));
        }
    void append(U&& value) {
        elements_.push_back(std::forward<U>(value));
    }

    template <typename U>
        requires requires(DynamicArray<T>& array, std::size_t index, U&& value) {
            array.insert(index, std::forward<U>(value));
        }
    void insert_at(std::size_t index, U&& value) {
        elements_.insert(index, std::forward<U>(value));
    }

    void erase_at(std::size_t index) requires requires(DynamicArray<T>& array) {
        array.erase(index);
    } {
        elements_.erase(index);
    }

    void pop_back() noexcept { elements_.pop_back(); }
    void clear() noexcept { elements_.clear(); }

private:
    DynamicArray<T> elements_;
};
