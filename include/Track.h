#ifndef TRACK_H
#define TRACK_H

class Station; // Forward declaration tránh phụ thuộc vòng với Station.h

// ============================================================================
// LỚP TRACK: Biểu diễn một cung ray có hướng (cạnh đồ thị) nối 2 nhà ga kề nhau
// Hệ thống đường ray đôi 2 chiều gồm 2 đối tượng Track ngược chiều nhau.
// ============================================================================
class Track {
public:
    Station* source;       // Ga xuất phát của cung ray
    Station* destination;  // Ga đích đến của cung ray
    double distance;       // Chiều dài thực tế của đoạn ray (km)
    double speedLimit;     // Tốc độ thiết kế tối đa (km/h): 80 (MRT), 60 (LRT), 40 (DL)
    double weight;         // Thời gian di chuyển cơ sở: t = distance / speedLimit (giờ)
    bool isOccupied;       // Trạng thái khóa đoạn ray (bảo trì / tắc cục bộ)

    Track(Station* src, Station* dest, double dist, double speed);

    // Trả về trọng số hiệu dụng (vô cực nếu đoạn ray đang bị khóa)
    double getWeight() const;

    // Bật/tắt trạng thái khóa cho đoạn ray
    void setOccupied(bool status);
};

#endif // TRACK_H
