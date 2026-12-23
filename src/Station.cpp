#include "Station.h"
#include <utility>

Station::Station(std::string id, std::string name)
    : id(std::move(id)), name(std::move(name)), isBlocked(false) {}

void Station::addTrack(Track* track) {
    // Mỗi cạnh kề lưu con trỏ không sở hữu (Graph sở hữu vòng đời Track)
    adjTracks.push_back(track);
}
