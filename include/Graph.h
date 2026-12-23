#ifndef GRAPH_H
#define GRAPH_H

#include <memory>
#include <string>
#include <unordered_map>
#include <vector>
#include "Train.h"

class Station;
class Track;

// ============================================================================
// LỚP GRAPH: Biểu diễn mạng lưới đường sắt có hướng, có trọng số (Danh sách kề)
// và hiện thực thuật toán Dijkstra phân cấp ưu tiên theo loại tàu.
// ============================================================================
class Graph {
private:
    // Sử dụng unique_ptr quản lý bộ nhớ tự động (tránh rò rỉ / double-free)
    std::unordered_map<std::string, std::unique_ptr<Station>> stations;
    std::vector<std::unique_ptr<Track>> tracks;

public:
    Graph();
    ~Graph();

    // Không cho phép copy trực tiếp để đảm bảo tính duy nhất quyền sở hữu đồ thị
    Graph(const Graph&) = delete;
    Graph& operator=(const Graph&) = delete;

    // Thêm đỉnh nhà ga vào đồ thị theo mã id duy nhất
    void addStation(const std::string& id, const std::string& name);

    // Thêm cặp cung ray đôi 2 chiều (src -> dest và dest -> src)
    void addTrack(const std::string& srcId, const std::string& destId, double distance, double speedLimit);

    // Định tuyến mặc định (dùng cấu hình ưu tiên tàu MRT)
    std::vector<Station*> dynamicDijkstra(const std::string& startId, const std::string& endId);

    // Định tuyến tối ưu theo loại tàu bằng Dijkstra Min-Heap O((V + E) log V)
    std::vector<Station*> priorityDijkstra(const std::string& startId, const std::string& endId, TrainType trainType);

    // Cập nhật trạng thái khóa cục bộ của 1 cung ray có hướng
    void setTrackOccupancy(const std::string& srcId, const std::string& destId, bool status);

    // Các hàm tra cứu phục vụ tầng mô phỏng và hiển thị
    Station* getStation(const std::string& id) const;
    Track*   getTrack(const std::string& srcId, const std::string& destId) const;
    const std::vector<std::unique_ptr<Track>>& getTracks() const;
};

#endif // GRAPH_H
