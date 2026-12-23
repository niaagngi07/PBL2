#include "SegmentTree.h"

SegmentTree::SegmentTree() : size(0) {}

SegmentTree::SegmentTree(const std::vector<double>& data) : size(0) {
    init(data);
}

void SegmentTree::init(const std::vector<double>& data) {
    size = static_cast<int>(data.size());
    tree.clear();
    if (size > 0) {
        // Cấp phát 4*N nút đảm bảo đủ không gian cho cây nhị phân biểu diễn mảng
        tree.assign(4 * size, 0.0);
        buildTree(data, 1, 0, size - 1);
    }
}

void SegmentTree::buildTree(const std::vector<double>& data, int node, int start, int end) {
    if (start == end) {
        // Nút lá: lưu trực tiếp giá trị của chặng thứ start
        tree[node] = data[start];
        return;
    }
    int mid = start + (end - start) / 2;
    buildTree(data, 2 * node, start, mid);
    buildTree(data, 2 * node + 1, mid + 1, end);
    // Nút cha lưu tổng của 2 nút con (trái + phải)
    tree[node] = tree[2 * node] + tree[2 * node + 1];
}

double SegmentTree::queryRange(int node, int start, int end, int l, int r) const {
    // 1. Đoạn hiện tại nằm hoàn toàn ngoài khoảng truy vấn [l, r]
    if (r < start || end < l) {
        return 0.0;
    }
    // 2. Đoạn hiện tại nằm trọn trong [l, r] -> trả kết quả ngay
    if (l <= start && end <= r) {
        return tree[node];
    }
    // 3. Giao nhau một phần -> chia đôi truy vấn xuống 2 nhánh con
    int mid = start + (end - start) / 2;
    return queryRange(2 * node, start, mid, l, r)
         + queryRange(2 * node + 1, mid + 1, end, l, r);
}

double SegmentTree::query(int left, int right) const {
    if (size == 0 || left > right || left < 0 || right >= size) return 0.0;
    return queryRange(1, 0, size - 1, left, right);
}

void SegmentTree::updateValue(int node, int start, int end, int idx, double value) {
    if (start == end) {
        tree[node] = value;
        return;
    }
    int mid = start + (end - start) / 2;
    if (idx <= mid) {
        updateValue(2 * node, start, mid, idx, value);
    } else {
        updateValue(2 * node + 1, mid + 1, end, idx, value);
    }
    // Cập nhật ngược tổng lên nút cha sau khi nhánh con thay đổi
    tree[node] = tree[2 * node] + tree[2 * node + 1];
}

void SegmentTree::update(int index, double value) {
    if (index >= 0 && index < size) {
        updateValue(1, 0, size - 1, index, value);
    }
}
