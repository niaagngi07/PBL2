#ifndef STATION_H
#define STATION_H

#include <string>
#include <vector>

class Track; // Forward declaration tránh phụ thuộc vòng với Track.h

// ============================================================================
// LỚP STATION: Biểu diễn một đỉnh (nhà ga) trong đồ thị mạng lưới đường sắt
// ============================================================================
class Station {
public:
    std::string id;               // Mã định danh kỹ thuật duy nhất (VD: "MRT1_1")
    std::string name;             // Tên hiển thị đầy đủ của nhà ga
    bool isBlocked;               // Trạng thái sự cố/tắc nghẽn (true = cấm tàu đi qua)
    std::vector<Track*> adjTracks;// Danh sách cạnh kề đi ra từ ga này (Adjacency List)

    Station(std::string id, std::string name);

    // Gắn thêm một đoạn ray có hướng xuất phát từ nhà ga hiện tại
    void addTrack(Track* track);
};

#endif // STATION_H
