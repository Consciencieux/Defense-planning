#pragma once
#include "Array.h"

// 权值相同时先取编号小的元素，保持规划结果和回放顺序稳定。
class MinHeap {
    using Entry = std::pair<long long, int>;
    Array<Entry> entries;

  public:
    bool empty() const { return entries.empty(); }
    void push(Entry value) {
        int i = entries.size();
        entries.push_back(value);
        while (i > 0) {
            int parent = (i - 1) / 2;
            if (entries[parent] <= value) break;
            entries[i] = entries[parent];
            i = parent;
        }
        entries[i] = value;
    }
    Entry pop() {
        if (empty()) throw std::out_of_range("MinHeap");
        Entry first = entries[0], last = entries.back();
        entries.pop_back();
        if (empty()) return first;
        int i = 0;
        while (i < entries.size() / 2) {
            int child = 2 * i + 1;
            if (child + 1 < entries.size() && entries[child + 1] < entries[child]) ++child;
            if (last <= entries[child]) break;
            entries[i] = entries[child];
            i = child;
        }
        entries[i] = last;
        return first;
    }
};
