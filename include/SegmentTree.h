#ifndef SEGMENT_TREE_H
#define SEGMENT_TREE_H

#include <vector>

// ============================================================================
// LỚP SEGMENT TREE (CÂY PHÂN ĐOẠN):
// Quản lý tổng quãng đường (km) và thời gian (phút) theo từng chặng của lộ trình.
//   - Khởi tạo cây (init)   : O(N)
//   - Truy vấn đoạn (query) : O(log N) — tính tổng cự ly/thời gian còn lại
//   - Cập nhật điểm (update): O(log N) — đặt chặng đã hoàn thành về 0
// ============================================================================
class SegmentTree {
private:
    std::vector<double> tree; // Mảng lưu cây nhị phân đầy đủ (kích thước 4 * N)
    int size;                 // Số lượng chặng (phần tử lá)

    void buildTree(const std::vector<double>& data, int node, int start, int end);
    double queryRange(int node, int start, int end, int l, int r) const;
    void updateValue(int node, int start, int end, int idx, double value);

public:
    SegmentTree();
    explicit SegmentTree(const std::vector<double>& data);

    // Xây dựng lại cây từ mảng trọng số từng chặng
    void init(const std::vector<double>& data);

    // Truy vấn tổng giá trị trên đoạn chỉ số [left, right]
    double query(int left, int right) const;

    // Cập nhật giá trị tại chặng index (VD: gán 0.0 khi tàu đi qua chặng đó)
    void update(int index, double value);

    int getSize() const { return size; }
};

#endif // SEGMENT_TREE_H
