#include "Track.h"
#include <limits>

Track::Track(Station* src, Station* dest, double dist, double speed)
    : source(src), destination(dest), distance(dist), speedLimit(speed), isOccupied(false) {
    // Tính trước trọng số thời gian cơ sở; tránh chia cho 0 nếu cấu hình lỗi
    if (speedLimit > 0.0) {
        weight = distance / speedLimit;
    } else {
        weight = std::numeric_limits<double>::infinity();
    }
}

double Track::getWeight() const {
    if (isOccupied) {
        return std::numeric_limits<double>::infinity();
    }
    return weight;
}

void Track::setOccupied(bool status) {
    isOccupied = status;
}
