#pragma once
#include "Array.h"

// 权值相同时先取编号小的元素，保持规划结果和回放顺序稳定。
class MinHeap {
public:
    // index 可表示顶点或边下标，weight 决定取出顺序。
    struct Entry {
        long long weight;
        int index;
    };

private:
    static bool less(Entry a, Entry b) {
        return a.weight < b.weight || (a.weight == b.weight && a.index < b.index);
    }
    // 零基数组按层存储二叉堆；父节点下标 (i-1)/2，左右子节点 2i+1、2i+2。
    Array<Entry> entries;

public:
    bool empty() const { return entries.empty(); }
    void push(Entry value) {
        int i = entries.size();
        entries.push_back(value);
        // 新元素沿父节点上移，直到父节点不大于它。
        while (i > 0) {
            int parent = (i - 1) / 2;
            if (!less(value, entries[parent])) break;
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
        // 用末项填补堆顶，沿较小子节点下移。
        while (i < entries.size() / 2) {
            int child = 2 * i + 1;
            if (child + 1 < entries.size() && less(entries[child + 1], entries[child])) ++child;
            if (!less(entries[child], last)) break;
            entries[i] = entries[child];
            i = child;
        }
        entries[i] = last;
        return first;
    }
};
