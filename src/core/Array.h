#pragma once
#include <climits>
#include <initializer_list>
#include <memory>
#include <stdexcept>
#include <utility>

// 连续存储，容量用尽时翻倍。副本只复制有效元素。
template<class T>
class Array {
    std::unique_ptr<T[]> items;
    int count = 0, capacity = 0;

    void grow() {
        if (count < capacity) return;
        if (capacity > INT_MAX / 2) throw std::length_error("Array capacity");
        int next = capacity ? capacity * 2 : 4;
        auto buffer = std::make_unique<T[]>(next);
        for (int i = 0; i < count; ++i) buffer[i] = std::move(items[i]);
        items = std::move(buffer);
        capacity = next;
    }

  public:
    Array() = default;
    explicit Array(int n) : items(n ? new T[n]{} : nullptr), count(n), capacity(n) {}
    Array(int n, const T &value) : Array(n) {
        for (auto &item : *this) item = value;
    }
    Array(std::initializer_list<T> values) : Array(int(values.size())) {
        int i = 0;
        for (const auto &value : values) items[i++] = value;
    }
    Array(const Array &other) : Array(other.count) {
        for (int i = 0; i < count; ++i) items[i] = other[i];
    }
    Array(Array &&other) noexcept
        : items(std::move(other.items)), count(std::exchange(other.count, 0)),
          capacity(std::exchange(other.capacity, 0)) {}
    Array &operator=(Array other) noexcept {
        items.swap(other.items);
        std::swap(count, other.count);
        std::swap(capacity, other.capacity);
        return *this;
    }

    int size() const { return count; }
    bool empty() const { return count == 0; }
    T *begin() { return items.get(); }
    T *end() { return begin() + count; }
    const T *begin() const { return items.get(); }
    const T *end() const { return begin() + count; }
    T &operator[](int i) { return items[i]; }
    const T &operator[](int i) const { return items[i]; }
    T &back() { return items[count - 1]; }
    void clear() { *this = Array(); }
    void push_back(T value) {
        grow();
        items[count] = std::move(value);
        ++count;
    }
    void insertAt(int index, T value) {
        if (index < 0 || index > count) throw std::out_of_range("Array");
        grow();
        for (int i = count; i > index; --i) items[i] = std::move(items[i - 1]);
        items[index] = std::move(value);
        ++count;
    }
    void pop_back() {
        if (empty()) throw std::out_of_range("Array");
        items[--count] = T{};
    }
    void removeAt(int i) {
        if (i < 0 || i >= count) throw std::out_of_range("Array");
        for (; i + 1 < count; ++i) items[i] = std::move(items[i + 1]);
        pop_back();
    }
    int indexOf(const T &value) const {
        for (int i = 0; i < count; ++i)
            if (items[i] == value) return i;
        return -1;
    }
    bool contains(const T &value) const { return indexOf(value) >= 0; }
};
