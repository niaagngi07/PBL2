#include "Graph.h"
#include "Station.h"
#include "Track.h"
#include <algorithm>
#include <functional>
#include <limits>
#include <queue>
#include <utility>

Graph::Graph() = default;
Graph::~Graph() = default; // unique_ptr tự động giải phóng toàn bộ Station và Track

void Graph::addStation(const std::string& id, const std::string& name) {
    if (stations.find(id) == stations.end()) {
        stations[id] = std::make_unique<Station>(id, name);
    }
}

void Graph::addTrack(const std::string& srcId, const std::string& destId, double distance, double speedLimit) {
    auto itSrc = stations.find(srcId);
    auto itDest = stations.find(destId);
    if (itSrc == stations.end() || itDest == stations.end()) return;

    Station* src = itSrc->second.get();
    Station* dest = itDest->second.get();

    // Tạo cung ray chiều đi: src -> dest
    auto forwardTrack = std::make_unique<Track>(src, dest, distance, speedLimit);
    src->addTrack(forwardTrack.get());
    tracks.push_back(std::move(forwardTrack));

    // Tạo cung ray chiều về: dest -> src (mô hình đường ray đôi 2 chiều)
    auto reverseTrack = std::make_unique<Track>(dest, src, distance, speedLimit);
    dest->addTrack(reverseTrack.get());
    tracks.push_back(std::move(reverseTrack));
}

void Graph::setTrackOccupancy(const std::string& srcId, const std::string& destId, bool status) {
    if (Track* track = getTrack(srcId, destId)) {
        track->setOccupied(status);
    }
}

Station* Graph::getStation(const std::string& id) const {
    auto it = stations.find(id);
    return (it != stations.end()) ? it->second.get() : nullptr;
}

Track* Graph::getTrack(const std::string& srcId, const std::string& destId) const {
    auto it = stations.find(srcId);
    if (it == stations.end()) return nullptr;
    for (Track* track : it->second->adjTracks) {
        if (track->destination && track->destination->id == destId) {
            return track;
        }
    }
    return nullptr;
}

const std::vector<std::unique_ptr<Track>>& Graph::getTracks() const {
    return tracks;
}

std::vector<Station*> Graph::priorityDijkstra(const std::string& startId, const std::string& endId, TrainType trainType) {
    // ── BƯỚC 1: Kiểm tra hợp lệ của ga xuất phát và ga đích ──────────────────
    Station* startStation = getStation(startId);
    Station* targetStation = getStation(endId);
    if (!startStation || !targetStation) return {};

    // Nếu ga đầu hoặc ga cuối đang gặp sự cố/tắc nghẽn thì không thể lập tuyến
    if (startStation->isBlocked || targetStation->isBlocked) return {};

    // ── BƯỚC 2: Khởi tạo mảng chi phí nhỏ nhất (minWeight) và truy vết (prev) ─
    std::unordered_map<Station*, double> minWeight;
    std::unordered_map<Station*, Station*> previous;
    minWeight.reserve(stations.size());
    previous.reserve(stations.size());

    const double INF = std::numeric_limits<double>::infinity();
    for (const auto& [id, stPtr] : stations) {
        minWeight[stPtr.get()] = INF;
        previous[stPtr.get()] = nullptr;
    }
    minWeight[startStation] = 0.0;

    // Min-Heap lưu cặp (chi_phi_tich_luy, con_tro_ga) theo GIÁ TRỊ để đảm bảo
    // tính bất biến của Heap khi chi phí đỉnh được cập nhật giảm (relaxation).
    using HeapNode = std::pair<double, Station*>;
    std::priority_queue<HeapNode, std::vector<HeapNode>, std::greater<HeapNode>> pq;
    pq.push({0.0, startStation});

    // Xác định trần tốc độ thiết kế theo loại tàu
    double trainMaxSpeed = 80.0;
    if (trainType == TrainType::LRT) trainMaxSpeed = 60.0;
    else if (trainType == TrainType::LRT_TOURIST) trainMaxSpeed = 40.0;

    // ── BƯỚC 3: Vòng lặp chính của Dijkstra (Lazy Deletion cho phần tử cũ) ───
    while (!pq.empty()) {
        auto [curWeight, current] = pq.top();
        pq.pop();

        // Bỏ qua bản ghi cũ trong Heap đã có đường đi tốt hơn trước đó
        if (curWeight > minWeight[current]) continue;

        // Đã tìm được đường đi chi phí tối ưu nhất tới ga đích -> dừng sớm
        if (current == targetStation) break;

        for (Track* track : current->adjTracks) {
            Station* neighbor = track->destination;

            // Tránh tuyệt đối đoạn ray đang bị khóa hoặc nhà ga đang tắc nghẽn
            if (!neighbor || track->isOccupied || neighbor->isBlocked) continue;

            // (a) Thời gian di chuyển thực tế trên chặng: t = s / min(V_tau, V_ray)
            double effectiveSpeed = std::min(trainMaxSpeed, track->speedLimit);
            if (effectiveSpeed <= 0.0) continue;
            double edgeCost = track->distance / effectiveSpeed;

            // (b) Hiệu chỉnh trọng số ưu tiên làn (Priority Tuning):
            //     - MRT ưu tiên trục cao tốc (>=75 km/h), tránh tuyến du lịch hẹp (<=45 km/h)
            //     - LRT Du lịch ưu tiên tuyến ven biển/du lịch, nhường trục cao tốc cho MRT
            if (trainType == TrainType::MRT) {
                if (track->speedLimit <= 45.0)      edgeCost *= 2.5;
                else if (track->speedLimit >= 75.0) edgeCost *= 0.85;
            } else if (trainType == TrainType::LRT_TOURIST) {
                if (track->speedLimit <= 45.0)      edgeCost *= 0.8;
                else if (track->speedLimit >= 75.0) edgeCost *= 1.5;
            }

            // (c) Relaxation: cập nhật nếu tìm được đường ngắn hơn tới neighbor
            double nextWeight = curWeight + edgeCost;
            if (nextWeight < minWeight[neighbor]) {
                minWeight[neighbor] = nextWeight;
                previous[neighbor] = current;
                pq.push({nextWeight, neighbor});
            }
        }
    }

    // ── BƯỚC 4: Truy vết ngược từ ga đích về ga xuất phát ────────────────────
    std::vector<Station*> path;
    if (previous[targetStation] != nullptr || targetStation == startStation) {
        for (Station* cur = targetStation; cur != nullptr; cur = previous[cur]) {
            path.push_back(cur);
        }
        std::reverse(path.begin(), path.end());
    }
    return path;
}

std::vector<Station*> Graph::dynamicDijkstra(const std::string& startId, const std::string& endId) {
    return priorityDijkstra(startId, endId, TrainType::MRT);
}
