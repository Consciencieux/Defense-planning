#pragma once
#include "Graph.h"

// 顺序存储完全二叉树。父结点的里程不大于两个孩子的里程。
class MinHeap {
    SeqList<Road> heap;

    bool less(const Road &a, const Road &b) const {
        if (a.length != b.length) return a.length < b.length;
        return a.order < b.order;
    }

    // 暂存父结点，用较小的孩子逐层填补空位，直到找到插入位置。
    void siftDown(int i) {
        Road temp = heap[i];
        int child = 2 * i + 1;
        while (child < heap.size()) {
            if (child + 1 < heap.size() && less(heap[child + 1], heap[child]))
                ++child;
            if (!less(heap[child], temp)) break;
            heap[i] = heap[child];
            i = child;
            child = 2 * i + 1;
        }
        heap[i] = temp;
    }

public:
    explicit MinHeap(const SeqList<Road> &roads) : heap(roads) {
        // 从最后一个非叶结点开始，自底向上建堆。
        for (int i = heap.size() / 2 - 1; i >= 0; --i)
            siftDown(i);
    }

    bool empty() const { return heap.empty(); }

    Road removeMin() { // 取出堆顶最小元素并恢复堆序，调用前须非空。
        Road minimum = heap[0];
        heap[0] = heap[heap.size() - 1];
        heap.remove(heap.size() - 1);
        if (!heap.empty()) siftDown(0);
        return minimum;
    }
};
