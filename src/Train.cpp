#include "Train.h"
#include "Station.h"
#include <utility>

Train::Train(std::string id, TrainType type)
    : id(std::move(id)),
      type(type),
      originStation(nullptr),
      currentStation(nullptr),
      destinationStation(nullptr),
      totalSegments(0),
      completedSegments(0) {
    // Gán mức ưu tiên theo quy tắc điều phối: số nhỏ hơn = ưu tiên cao hơn
    if (type == TrainType::MRT) {
        priority = 1;
    } else if (type == TrainType::LRT) {
        priority = 2;
    } else {
        priority = 3;
    }
}

void Train::setRoute(const std::queue<Station*>& newRoute, Station* dest) {
    route = newRoute;
    destinationStation = dest;
}

void Train::initSegmentTrees(const std::vector<double>& segDists, const std::vector<double>& segTimes) {
    totalSegments = static_cast<int>(segDists.size());
    completedSegments = 0;
    distTree.init(segDists);
    timeTree.init(segTimes);
}

double Train::getRemainingDistance() const {
    if (totalSegments <= 0 || completedSegments >= totalSegments) return 0.0;
    // Tổng các chặng chưa đi: [completedSegments .. totalSegments - 1]
    return distTree.query(completedSegments, totalSegments - 1);
}

double Train::getRemainingMinutes() const {
    if (totalSegments <= 0 || completedSegments >= totalSegments) return 0.0;
    return timeTree.query(completedSegments, totalSegments - 1);
}

void Train::moveNext() {
    if (route.empty()) return;

    // 1. Lấy ga vừa tới làm ga hiện tại và loại khỏi hàng đợi FIFO
    currentStation = route.front();
    route.pop();

    // 2. Đánh dấu chặng vừa đi xong = 0.0 trên cả 2 SegmentTree trong O(log N)
    if (completedSegments < totalSegments) {
        distTree.update(completedSegments, 0.0);
        timeTree.update(completedSegments, 0.0);
        completedSegments++;
    }
}

Station* Train::getNextStation() const {
    return route.empty() ? nullptr : route.front();
}

bool Train::hasReachedDestination() const {
    return route.empty();
}

bool Train::containsStationInRoute(const std::string& stId) const {
    // Sao chép hàng đợi để duyệt không làm thay đổi lộ trình gốc
    std::queue<Station*> copyQ = route;
    while (!copyQ.empty()) {
        if (copyQ.front() && copyQ.front()->id == stId) return true;
        copyQ.pop();
    }
    return false;
}
