#ifndef MAP_DATABASE_H
#define MAP_DATABASE_H

#include <string>
#include <vector>

// Cấu trúc dữ liệu định nghĩa một nhà ga trong cơ sở dữ liệu
struct StationData {
    std::string id;   // Mã định danh kỹ thuật (ví dụ: "MRT1_1", "LRT9_A")
    std::string name; // Tên đầy đủ của nhà ga
    float       imgX; // Tọa độ X trên bản đồ quy hoạch gốc (1038x1249 pixel)
    float       imgY; // Tọa độ Y trên bản đồ quy hoạch gốc (1038x1249 pixel)
};

// Cấu trúc dữ liệu định nghĩa một đoạn ray liên kết giữa 2 ga kề nhau
struct TrackData {
    std::string srcId;      // Mã ga xuất phát
    std::string destId;     // Mã ga đích đến
    double      distance;   // Chiều dài đoạn đường (km)
    double      speedLimit; // Tốc độ tối đa cho phép (km/h): 80 (MRT), 60 (LRT), 40 (DL)
};

// Lớp quản lý cơ sở dữ liệu mạng lưới đường sắt TP. Đà Nẵng
class MapDatabase {
public:
    // Trích xuất toàn bộ cơ sở dữ liệu 32 nhà ga
    static const std::vector<StationData>& getStations();

    // Trích xuất toàn bộ cơ sở dữ liệu 39 đoạn ray kết nối 2 chiều
    static const std::vector<TrackData>& getTracks();
};

#endif // MAP_DATABASE_H
