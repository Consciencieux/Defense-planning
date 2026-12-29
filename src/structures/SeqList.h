#pragma once

// 动态顺序表。有效元素连续存放在下标 0 到 length-1。
template <class T>
class SeqList {
    T *data;
    int length;
    int capacity;

    void expand() {
        int larger = capacity * 2;
        T *temp = new T[larger];
        for (int i = 0; i < length; ++i)
            temp[i] = data[i];
        delete[] data;
        data = temp;
        capacity = larger;
    }

public:
    SeqList() : data(new T[4]), length(0), capacity(4) {}
    ~SeqList() { delete[] data; }

    // 复制路径时要另开数组，回溯对原表的修改才不会影响已经记下的解。
    SeqList(const SeqList &other) : data(nullptr) {
        *this = other;
    }
    SeqList &operator=(const SeqList &other) {
        if (this == &other) return *this;
        T *temp = new T[other.capacity];
        for (int i = 0; i < other.length; ++i)
            temp[i] = other.data[i];
        delete[] data;
        data = temp;
        length = other.length;
        capacity = other.capacity;
        return *this;
    }

    int size() const { return length; }
    bool empty() const { return length == 0; }
    T &operator[](int i) { return data[i]; }
    const T &operator[](int i) const { return data[i]; }

    bool insert(int pos, T value) { // 在 pos 前插入元素，下标越界时返回 false。
        if (pos < 0 || pos > length) return false;
        if (length == capacity) expand();
        // 从最后一个元素开始，依次向后移动一位。
        for (int i = length; i > pos; --i)
            data[i] = data[i - 1];
        data[pos] = value;
        ++length;
        return true;
    }

    void append(const T &value) { insert(length, value); }

    bool remove(int pos) { // 删除 pos 处元素，下标越界时返回 false。
        if (pos < 0 || pos >= length) return false;
        for (int i = pos; i < length - 1; ++i)
            data[i] = data[i + 1];
        --length;
        data[length] = T{};
        return true;
    }

    void clear() {
        while (length > 0) remove(length - 1);
    }

    int search(const T &value) const { // 顺序查找，返回首次匹配下标，未找到返回 -1。
        for (int i = 0; i < length; ++i)
            if (data[i] == value) return i;
        return -1;
    }
};
