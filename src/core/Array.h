#pragma once
#include <climits>
#include <stdexcept>
#include <utility>

// 连续存储，容量用尽时翻倍。副本只复制有效元素。
template <class T>
class Array {
    T *items = nullptr;
    // count 是当前有效元素数，capacity 是已分配的元素槽位数。
    int count = 0, capacity = 0;

    void grow() {
        if (count < capacity) return;
        if (capacity > INT_MAX / 2) throw std::length_error("Array capacity");
        int next = capacity ? capacity * 2 : 4;
        // 临时数组接管新空间，交换后由其析构函数释放旧空间。
        Array buffer(next);
        for (int i = 0; i < count; ++i) buffer[i] = std::move(items[i]);
        buffer.count = count;
        swap(buffer);
    }

    void swap(Array &other) noexcept {
        std::swap(items, other.items);
        std::swap(count, other.count);
        std::swap(capacity, other.capacity);
    }

public:
    Array() = default;
    ~Array() { delete[] items; }
    explicit Array(int n) : items(n ? new T[n]{} : nullptr), count(n), capacity(n) {}
    Array(int n, const T &value) : Array(n) {
        for (auto &item : *this) item = value;
    }
    template <int N>
    Array(const T (&values)[N]) : Array(N) {
        for (int i = 0; i < N; ++i) items[i] = values[i];
    }
    // 图的副本需要独立的存储空间，后台搜索才能安全读取。
    Array(const Array &other) : Array(other.count) {
        for (int i = 0; i < count; ++i) items[i] = other[i];
    }
    // 移动只交换存储指针与长度；赋值借助值参数和交换统一处理复制、移动。
    Array(Array &&other) noexcept { swap(other); }
    Array &operator=(Array other) noexcept {
        swap(other);
        return *this;
    }

    int size() const { return count; }
    bool empty() const { return count == 0; }
    T *begin() { return items; }
    T *end() { return begin() + count; }
    const T *begin() const { return items; }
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
    // 从尾部向后移动，避免覆盖尚未搬移的元素。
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
    // 删除后保持其余元素的相对顺序，后续下标统一前移。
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
