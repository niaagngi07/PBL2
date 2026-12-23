#ifndef TRAIN_H
#define TRAIN_H

#include <queue>
#include <string>
#include <vector>
#include "SegmentTree.h"

class Station;

// Phân loại đoàn tàu theo cấp vận hành và độ ưu tiên điều phối
enum class TrainType {
    MRT,         // Cao tốc (80 km/h)  — Ưu tiên 1 (Cao nhất)
    LRT,         // Đô thị  (60 km/h)  — Ưu tiên 2
    LRT_TOURIST  // Du lịch (40 km/h)  — Ưu tiên 3
};

// ============================================================================
// LỚP TRAIN: Lưu trạng thái hành trình, hàng đợi lộ trình FIFO và SegmentTree
// theo dõi quãng đường & thời gian còn lại theo thời gian thực.
// ============================================================================
class Train {
public:
    std::string id;                // Số hiệu tàu (VD: "MRT-1", "LRT-3")
    TrainType type;                // Loại tàu
    int priority;                  // Cấp ưu tiên: 1 (MRT) < 2 (LRT) < 3 (DL)
    std::queue<Station*> route;    // Hàng đợi FIFO chứa các ga sắp đi qua
    Station* originStation;        // Ga xuất phát ban đầu
    Station* currentStation;       // Ga gần nhất tàu đã đi qua / đang dừng
    Station* destinationStation;   // Ga đích cuối cùng của hành trình

    // Hai cây phân đoạn theo dõi quãng đường (km) và thời gian (phút) còn lại
    SegmentTree distTree;
    SegmentTree timeTree;
    int totalSegments;             // Tổng số chặng của lộ trình hiện tại
    int completedSegments;         // Số chặng đã hoàn thành

    Train(std::string id, TrainType type);

    // Gán lộ trình mới (dùng khi khởi hành hoặc tái định tuyến tránh ga nghẽn)
    void setRoute(const std::queue<Station*>& newRoute, Station* dest = nullptr);

    // Nạp chiều dài & thời gian từng chặng vào 2 cây SegmentTree
    void initSegmentTrees(const std::vector<double>& segDists, const std::vector<double>& segTimes);

    // Truy vấn tổng quãng đường (km) và thời gian (phút) còn lại trong O(log N)
    double getRemainingDistance() const;
    double getRemainingMinutes() const;

    // Xác nhận hoàn thành 1 chặng: pop ga đầu hàng đợi và cập nhật cây về 0
    void moveNext();

    // Xem ga kế tiếp cần tới mà không pop khỏi hàng đợi
    Station* getNextStation() const;

    // Kiểm tra tàu đã đi hết hàng đợi lộ trình hay chưa
    bool hasReachedDestination() const;

    // Kiểm tra lộ trình còn lại có đi qua ga stId hay không (phục vụ tái định tuyến)
    bool containsStationInRoute(const std::string& stId) const;
};

#endif // TRAIN_H
