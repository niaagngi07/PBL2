#include "SimulationApp.h"
#include "RenderUtils.h"
#include "MapDatabase.h"
#include "UIPanel.h"
#include <algorithm>
#include <cmath>
#include <queue>
#include <string>
#include <vector>

using namespace std;

SimulationApp::SimulationApp(int width, int height)
    : screenW(width), screenH(height), isFullscreen(false),
      mapTexture({0}), mapTextureLoaded(false), showSatelliteMap(true),
      mapScale(1.0f), mapOffsetX(0.0f), mapOffsetY(0.0f),
      activeTrainType(TrainType::MRT), selectedTrainNum(1),
      originIndex(0), destIndex(5),
      scrollOrigin(0), scrollDest(0), scrollBlocked(0), scrollSaved(0), scrollArrived(0),
      activeSearchField(SearchField::NONE),
      backspaceHoldTimer(0.0f), backspaceRepeatTimer(0.0f),
      currentTotalDistKm(0.0), currentTotalMin(0.0),
      trainCounter(0)
{
    buildMap();
    buildViews();
    runDijkstra();
    statusMsg = "HE THONG SAN SANG: Chon loai tau, ga dau & ga cuoi o bang ben trai, bam [LUU CHUYEN TAU]";
}

SimulationApp::~SimulationApp() {
    if (mapTextureLoaded) UnloadTexture(mapTexture);
    UnloadRenderFonts();
}

void SimulationApp::buildMap() {
    for (const auto& s : MapDatabase::getStations()) graph.addStation(s.id, s.name);
    for (const auto& t : MapDatabase::getTracks())   graph.addTrack(t.srcId, t.destId, t.distance, t.speedLimit);
}

void SimulationApp::buildViews() {
    for (const auto& s : MapDatabase::getStations()) {
        Station* st = graph.getStation(s.id);
        if (!st) continue;
        stationViews[s.id] = make_unique<StationView>(st, s.imgX, s.imgY);
        stationPositions[s.id] = {s.imgX, s.imgY};
    }
    for (const auto& tr : graph.getTracks()) {
        auto itS = stationViews.find(tr->source->id);
        auto itD = stationViews.find(tr->destination->id);
        if (itS != stationViews.end() && itD != stationViews.end()) {
            trackViews.push_back(make_unique<TrackView>(tr.get(), itS->second.get(), itD->second.get()));
        }
    }
}

void SimulationApp::recalculateViewport() {
    screenW = GetScreenWidth();
    screenH = GetScreenHeight();
    gUiScale = max(1.0f, (float)screenH / 1080.0f);

    float availH = (float)screenH - ScaleF(96.0f);
    mapScale = availH / 1249.0f;
    mapOffsetX = (screenW - 1038.0f * mapScale) * 0.5f;
    mapOffsetY = ScaleF(50.0f);

    for (const auto& s : MapDatabase::getStations()) {
        Vector2 pos = {mapOffsetX + s.imgX * mapScale, mapOffsetY + s.imgY * mapScale};
        stationPositions[s.id] = pos;
        if (stationViews.count(s.id)) {
            stationViews[s.id]->pos = pos;
            stationViews[s.id]->radius = ScaleF(13.0f);
        }
    }

    // Đồng bộ lại tọa độ & tốc độ của mọi đoàn tàu đang hoạt động theo tỷ lệ bản đồ mới
    for (auto& tv : trainViews) {
        tv->rescalePositions(stationPositions);
    }
}

int SimulationApp::getPanelWidth() const {
    float maxSideW = (screenW - 1038.0f * mapScale) * 0.5f - ScaleF(16.0f);
    return clamp(ScaleI(460.0f), ScaleI(380.0f), max(ScaleI(380.0f), (int)maxSideW));
}

Rectangle SimulationApp::getLeftPanelRec() const {
    int pw = getPanelWidth();
    int px = ScaleI(14.0f), py = ScaleI(52.0f), ph = screenH - py - ScaleI(54.0f);
    return {(float)px, (float)py, (float)pw, (float)ph};
}

Rectangle SimulationApp::getRightPanelRec() const {
    int pw = getPanelWidth();
    int px = screenW - pw - ScaleI(14.0f), py = ScaleI(52.0f), ph = screenH - py - ScaleI(54.0f);
    return {(float)px, (float)py, (float)pw, (float)ph};
}

void SimulationApp::toggleFullscreenMode() {
    isFullscreen = !isFullscreen;
    ToggleFullscreen();
    recalculateViewport();
}

void SimulationApp::selectTrainType(TrainType t) {
    activeTrainType = t;
    selectedTrainNum = 1;
    runDijkstra();
    string tName = (t == TrainType::MRT) ? "MRT (Cao toc 80 km/h, UT1)" : ((t == TrainType::LRT) ? "LRT (Do thi 60 km/h, UT2)" : "LRT Du Lich (40 km/h, UT3)");
    statusMsg = "Da chon loai tau: " + tName + ".";
}

void SimulationApp::selectTrainNum(int num) {
    selectedTrainNum = num;
    string prefix = (activeTrainType == TrainType::MRT) ? "MRT-" : ((activeTrainType == TrainType::LRT) ? "LRT-" : "DL-");
    statusMsg = "Da chon so hieu tau: " + prefix + to_string(num) + ".";
}

void SimulationApp::setOriginIndex(int idx) {
    const auto& stations = MapDatabase::getStations();
    if (idx < 0 || idx >= (int)stations.size()) return;
    originIndex = idx;
    for (auto& [id, sv] : stationViews) sv->isSelected = false;
    if (stationViews.count(stations[originIndex].id)) stationViews[stations[originIndex].id]->isSelected = true;
    if (destIndex >= 0 && destIndex < (int)stations.size() && stationViews.count(stations[destIndex].id))
        stationViews[stations[destIndex].id]->isSelected = true;
    runDijkstra();
    statusMsg = "Ga xuat phat: " + stations[originIndex].id + " (" + stations[originIndex].name + ").";
}

void SimulationApp::setDestIndex(int idx) {
    const auto& stations = MapDatabase::getStations();
    if (idx < 0 || idx >= (int)stations.size()) return;
    destIndex = idx;
    for (auto& [id, sv] : stationViews) sv->isSelected = false;
    if (originIndex >= 0 && originIndex < (int)stations.size() && stationViews.count(stations[originIndex].id))
        stationViews[stations[originIndex].id]->isSelected = true;
    if (stationViews.count(stations[destIndex].id)) stationViews[stations[destIndex].id]->isSelected = true;
    runDijkstra();
    statusMsg = "Ga dich den: " + stations[destIndex].id + " (" + stations[destIndex].name + ").";
}

void SimulationApp::buildPathMetrics(const vector<Station*>& path, TrainType t,
                                     vector<double>& outDists, vector<double>& outTimes) const {
    outDists.clear();
    outTimes.clear();
    if (path.size() < 2) return;

    double trainMaxSpeed = (t == TrainType::MRT) ? 80.0 : ((t == TrainType::LRT) ? 60.0 : 40.0);
    for (size_t i = 0; i + 1 < path.size(); ++i) {
        Track* tr = graph.getTrack(path[i]->id, path[i + 1]->id);
        double dist = tr ? tr->distance : 0.0;
        double effSpeed = tr ? min(trainMaxSpeed, tr->speedLimit) : trainMaxSpeed;
        double mins = (effSpeed > 0.0) ? (dist / effSpeed) * 60.0 : 0.0;
        outDists.push_back(dist);
        outTimes.push_back(mins);
    }
}

bool SimulationApp::reRouteTrain(TrainView* tv) {
    if (!tv || tv->isFinished || !tv->model || !tv->model->destinationStation) return false;
    Station* dest = tv->model->destinationStation;

    // ── TRƯỜNG HỢP 1: Tàu đang chạy tới toStation (chưa bị tắc), chỉ cần đổi tuyến từ toStation trở đi
    if (tv->moving && tv->toStation && !tv->toStation->isBlocked) {
        Station* nextAnchor = tv->toStation;
        vector<Station*> altPath = graph.priorityDijkstra(nextAnchor->id, dest->id, tv->model->type);
        if (altPath.size() < 2) return false;

        queue<Station*> newQ;
        newQ.push(nextAnchor); // Giữ nextAnchor ở đầu hàng đợi để khi chạm ga sẽ pop như bình thường
        for (size_t i = 1; i < altPath.size(); ++i) {
            newQ.push(altPath[i]);
        }

        // Xây lại mảng chặng cho SegmentTree bắt đầu từ chặng hiện tại (fromStation -> nextAnchor -> ...)
        vector<Station*> treePath;
        treePath.reserve(altPath.size() + 1);
        treePath.push_back(tv->fromStation);
        for (Station* st : altPath) treePath.push_back(st);

        vector<double> segDists, segTimes;
        buildPathMetrics(treePath, tv->model->type, segDists, segTimes);
        tv->model->setRoute(newQ, dest);
        tv->model->initSegmentTrees(segDists, segTimes);
        return true;
    }

    // ── TRƯỜNG HỢP 2: Tàu đang chạy lao về ga vừa bị tắc (toStation->isBlocked) HOẶC đang dừng tại fromStation
    Station* startReroute = tv->fromStation;
    if (!startReroute || startReroute->isBlocked) {
        // Không thể xuất phát lại từ ga đang bị phong tỏa -> dừng an toàn
        if (tv->moving && tv->toStation && tv->toStation->isBlocked) {
            tv->moving = false;
            tv->isWaitingBlock = true;
            tv->waitingForTrainId = "GA NGHEN: " + tv->toStation->id;
            tv->currentPos = tv->segmentStartPos;
            tv->trail.clear();
        }
        return false;
    }

    vector<Station*> altPath = graph.priorityDijkstra(startReroute->id, dest->id, tv->model->type);
    if (altPath.size() < 2) {
        // Không còn đường vòng nào tới đích: nếu tàu đang chạy vào ga tắc thì thu hồi dừng ngay tại fromStation
        if (tv->moving && tv->toStation && tv->toStation->isBlocked) {
            tv->moving = false;
            tv->isWaitingBlock = true;
            tv->waitingForTrainId = "GA NGHEN: " + tv->toStation->id;
            tv->currentPos = tv->segmentStartPos;
            tv->trail.clear();
        }
        return false;
    }

    queue<Station*> newQ;
    for (size_t i = 1; i < altPath.size(); ++i) {
        newQ.push(altPath[i]);
    }

    vector<double> segDists, segTimes;
    buildPathMetrics(altPath, tv->model->type, segDists, segTimes);
    tv->model->setRoute(newQ, dest);
    tv->model->initSegmentTrees(segDists, segTimes);

    // Chuyển hướng sang chặng vòng mới và để bước 2 trong update() kiểm tra tín hiệu chặn ray an toàn
    tv->setSegment(startReroute, altPath[1], stationPositions);
    tv->trail.clear();
    tv->isWaitingBlock = false;
    tv->waitingForTrainId.clear();
    tv->waitingOrder = 0;
    tv->moving = false;
    tv->dwellTimer = 0.2f;
    return true;
}

void SimulationApp::toggleBlockedStation(const string& stId) {
    Station* st = graph.getStation(stId);
    if (!st) return;
    st->isBlocked = !st->isBlocked;

    // 1. Tự động tái định tuyến cho các đoàn tàu đang chạy hoặc bị kẹt do sự cố
    int rerouted = 0;
    for (auto& tvPtr : trainViews) {
        TrainView* tv = tvPtr.get();
        if (tv->isFinished) continue;

        bool affectedByBlock = st->isBlocked &&
            (tv->model->containsStationInRoute(stId) || (tv->toStation && tv->toStation->id == stId));
        bool waitingDueToBlock = !st->isBlocked && tv->isWaitingBlock &&
            ((tv->toStation && tv->toStation->isBlocked) || tv->waitingForTrainId.rfind("GA NGHEN:", 0) == 0);

        if (affectedByBlock || waitingDueToBlock) {
            if (reRouteTrain(tv)) rerouted++;
        }
    }

    // 2. Cập nhật lại lộ trình và SegmentTree cho toàn bộ tàu đã lưu trong hàng đợi
    int invalidatedQueued = 0;
    for (auto& qd : pendingFleet) {
        vector<Station*> newPath = graph.priorityDijkstra(qd.startStation->id, qd.endStation->id, qd.type);
        if (newPath.size() >= 2) {
            qd.path = newPath;
            vector<double> dVec, tVec;
            buildPathMetrics(qd.path, qd.type, dVec, tVec);
            SegmentTree dTree(dVec), tTree(tVec);
            qd.totalDistanceKm = dTree.query(0, (int)dVec.size() - 1);
            qd.estimatedMinutes = tTree.query(0, (int)tVec.size() - 1);
        } else {
            // Xóa lộ trình cũ đi qua ga nghẽn để tránh xuất phát sai tuyến
            qd.path.clear();
            qd.totalDistanceKm = 0.0;
            qd.estimatedMinutes = 0.0;
            invalidatedQueued++;
        }
    }

    // 3. Cập nhật lại tuyến đang chọn ở bảng bên trái
    runDijkstra();

    string stStr = st->isBlocked ? " [TAC NGHEN / SU CO]" : " [HOAT DONG BINH THUONG]";
    statusMsg = "Ga " + stId + stStr;
    if (rerouted > 0) statusMsg += " -> Da tai dinh tuyen " + to_string(rerouted) + " tau!";
    if (invalidatedQueued > 0) statusMsg += " (" + to_string(invalidatedQueued) + " tau cho bi chan tuyen)";
}

void SimulationApp::runDijkstra() {
    const auto& stations = MapDatabase::getStations();
    if (originIndex < 0 || originIndex >= (int)stations.size() ||
        destIndex < 0 || destIndex >= (int)stations.size() || originIndex == destIndex) {
        currentPath.clear();
        routeDistTree.init({});
        routeTimeTree.init({});
        currentTotalDistKm = 0.0;
        currentTotalMin = 0.0;
        return;
    }
    string startId = stations[originIndex].id;
    string endId = stations[destIndex].id;
    currentPath = graph.priorityDijkstra(startId, endId, activeTrainType);

    if (currentPath.size() >= 2) {
        vector<double> segDists, segTimes;
        buildPathMetrics(currentPath, activeTrainType, segDists, segTimes);
        routeDistTree.init(segDists);
        routeTimeTree.init(segTimes);
        currentTotalDistKm = routeDistTree.query(0, (int)segDists.size() - 1);
        currentTotalMin    = routeTimeTree.query(0, (int)segTimes.size() - 1);
    } else {
        routeDistTree.init({});
        routeTimeTree.init({});
        currentTotalDistKm = 0.0;
        currentTotalMin = 0.0;
    }
}

void SimulationApp::saveCurrentTrainToFleet() {
    const auto& stations = MapDatabase::getStations();
    if (currentPath.size() < 2 || originIndex < 0 || originIndex >= (int)stations.size() ||
        destIndex < 0 || destIndex >= (int)stations.size()) {
        statusMsg = "Khong the luu: Khong co tuyen duong hop le hoac ga bi tac nghen!";
        return;
    }

    string prefix = (activeTrainType == TrainType::MRT) ? "MRT-" : ((activeTrainType == TrainType::LRT) ? "LRT-" : "DL-");
    string tId = prefix + to_string(selectedTrainNum);

    // Nếu số hiệu tàu đã tồn tại trong hàng đợi hoặc đang chạy thì tự động thêm hậu tố #2, #3...
    int suffix = 1;
    string finalId = tId;
    bool exists = true;
    while (exists) {
        exists = false;
        for (const auto& qd : pendingFleet) {
            if (qd.trainId == finalId) { exists = true; break; }
        }
        for (const auto& tv : trainViews) {
            if (tv->model->id == finalId && !tv->isFinished) { exists = true; break; }
        }
        if (exists) {
            finalId = tId + "#" + to_string(++suffix);
        }
    }

    QueuedDispatch qd;
    qd.trainId = finalId;
    qd.type = activeTrainType;
    qd.priority = (activeTrainType == TrainType::MRT) ? 1 : ((activeTrainType == TrainType::LRT) ? 2 : 3);
    qd.startStation = graph.getStation(stations[originIndex].id);
    qd.endStation = graph.getStation(stations[destIndex].id);
    qd.path = currentPath;
    qd.totalDistanceKm = currentTotalDistKm;
    qd.estimatedMinutes = currentTotalMin;

    pendingFleet.push_back(qd);
    statusMsg = ">> Da luu tau " + qd.trainId + " vao danh sach cho (" + to_string(pendingFleet.size()) + " tau). Nhan [SPACE] de xuat phat!";
}

void SimulationApp::removeSavedTrain(size_t idx) {
    if (idx < pendingFleet.size()) {
        string tid = pendingFleet[idx].trainId;
        pendingFleet.erase(pendingFleet.begin() + idx);
        statusMsg = "Da xoa tau " + tid + " khoi danh sach cho.";
    }
}

void SimulationApp::clearSavedFleet() {
    pendingFleet.clear();
    scrollSaved = 0;
    statusMsg = "Da xoa toan bo danh sach tau cho xuat phat.";
}

void SimulationApp::clearArrivedFleet() {
    arrivedFleet.clear();
    scrollArrived = 0;
    statusMsg = "Da xoa nhat ky thong bao tau ve dich.";
}

bool SimulationApp::isSegmentOccupied(Station* from, Station* to, TrainView* excludeTrain) const {
    return getSegmentOccupier(from, to, excludeTrain) != nullptr;
}

TrainView* SimulationApp::getSegmentOccupier(Station* from, Station* to, TrainView* excludeTrain) const {
    if (!from || !to) return nullptr;
    for (const auto& tv : trainViews) {
        if (tv.get() == excludeTrain || tv->isFinished || tv->isWaitingBlock) continue;
        if (tv->fromStation == from && tv->toStation == to) return tv.get();
    }
    return nullptr;
}

bool SimulationApp::spawnTrainOnPath(const vector<Station*>& path, TrainType t, const string& customId) {
    if (path.size() < 2) return false;

    string id = customId.empty()
        ? (((t == TrainType::MRT) ? "MRT-" : ((t == TrainType::LRT) ? "LRT-" : "DL-")) + to_string(++trainCounter))
        : customId;

    auto trainPtr = make_unique<Train>(id, t);
    Train* train = trainPtr.get();

    queue<Station*> q;
    for (size_t i = 1; i < path.size(); ++i) q.push(path[i]);
    train->setRoute(q, path.back());

    vector<double> segDists, segTimes;
    buildPathMetrics(path, t, segDists, segTimes);
    train->initSegmentTrees(segDists, segTimes);
    train->originStation = path[0];
    train->currentStation = path[0];
    trains.push_back(std::move(trainPtr));

    Station *stA = path[0], *stB = path[1];
    auto tvPtr = make_unique<TrainView>(train, stA, stB, stationPositions);
    TrainView* tv = tvPtr.get();

    // Kiểm tra an toàn trước khi xuất phát đoạn ray đầu tiên
    TrainView* occupier = getSegmentOccupier(stA, stB, tv);
    if (occupier || stB->isBlocked) {
        tv->isWaitingBlock = true;
        tv->waitingForTrainId = occupier ? occupier->model->id : ("GA NGHEN: " + stB->id);
        tv->moving = false;

        int order = 0;
        for (const auto& o : trainViews) {
            if (o->isWaitingBlock && o->fromStation == stA && o->toStation == stB) order++;
        }
        tv->waitingOrder = order;
    }

    trainViews.push_back(std::move(tvPtr));
    return true;
}

void SimulationApp::launchAllQueuedTrains() {
    if (pendingFleet.empty()) {
        if (currentPath.size() >= 2) {
            saveCurrentTrainToFleet();
        } else {
            statusMsg = "Danh sach trong! Vui long chon ga va bam [LUU CHUYEN TAU].";
            return;
        }
    }

    // Sắp xếp hạm đội theo thứ tự ưu tiên ổn định: MRT (UT1) > LRT (UT2) > LRT DL (UT3)
    stable_sort(pendingFleet.begin(), pendingFleet.end(), [](const QueuedDispatch& a, const QueuedDispatch& b) {
        return a.priority < b.priority;
    });

    int launched = 0, waiting = 0, blockedSkipped = 0;
    vector<QueuedDispatch> stillBlocked;

    for (const auto& item : pendingFleet) {
        if (item.path.size() < 2) {
            stillBlocked.push_back(item);
            blockedSkipped++;
            continue;
        }
        if (spawnTrainOnPath(item.path, item.type, item.trainId)) {
            if (trainViews.back()->isWaitingBlock) waiting++;
            else launched++;
        }
    }
    pendingFleet = std::move(stillBlocked);

    if (launched == 0 && waiting == 0 && blockedSkipped > 0) {
        statusMsg = "CANH BAO: " + to_string(blockedSkipped) + " tau cho dang bi chan tuyen, khong the xuat phat!";
    } else {
        statusMsg = (waiting > 0)
            ? (">> DIEU PHOI: " + to_string(launched) + " tau chay, " + to_string(waiting) + " tau cho thoat ray theo cap uu tien!")
            : (">> XUAT PHAT DONG LOAT: " + to_string(launched) + " tau da khoi hanh tren mang luoi!");
        if (blockedSkipped > 0) {
            statusMsg += " (Giu lai " + to_string(blockedSkipped) + " tau bi chan tuyen)";
        }
    }
}

void SimulationApp::run() {
    SetConfigFlags(FLAG_WINDOW_HIGHDPI | FLAG_MSAA_4X_HINT | FLAG_WINDOW_RESIZABLE);
    int monitor = GetCurrentMonitor();
    screenW = GetMonitorWidth(monitor);
    screenH = GetMonitorHeight(monitor);

    InitWindow(screenW, screenH, "He Thong Dieu Phoi Tau Hoa Dan Dung - Da Nang");
    SetTargetFPS(60);
    toggleFullscreenMode();
    InitRenderFonts();

    const char* paths[] = {
        "DaNang_Map_Clean.png",
        "../DaNang_Map_Clean.png",
        "Screenshot 2026-09-24 170712.png",
        "../Screenshot 2026-09-24 170712.png"
    };
    for (const char* p : paths) {
        if (FileExists(p)) {
            mapTexture = LoadTexture(p);
            if (mapTexture.id != 0) {
                SetTextureFilter(mapTexture, TEXTURE_FILTER_BILINEAR);
                mapTextureLoaded = true;
                break;
            }
        }
    }
    recalculateViewport();

    while (!WindowShouldClose()) {
        float dt = GetFrameTime();
        if (IsWindowResized() || screenW != GetScreenWidth() || screenH != GetScreenHeight()) recalculateViewport();

        processEvents(dt);
        update(dt);

        BeginDrawing();
        render();
        EndDrawing();
    }
    CloseWindow();
}

void SimulationApp::processEvents(float dt) {
    Vector2 mouse = GetMousePosition();
    bool mouseOverPanel = UIPanel::handleMouseInteraction(this);

    // Chỉ cập nhật hiệu ứng hover cho ga trên bản đồ khi chuột không nằm đè trên panel UI
    for (auto& [id, sv] : stationViews) {
        if (mouseOverPanel) sv->isHovered = false;
        else sv->update(mouse);
    }

    // Nếu người dùng click ra ngoài panel (lên bản đồ), bỏ focus ô tìm kiếm
    if (!mouseOverPanel && IsMouseButtonPressed(MOUSE_LEFT_BUTTON) && activeSearchField != SearchField::NONE) {
        activeSearchField = SearchField::NONE;
    }

    // Xử lý nhập liệu bàn phím cho 3 thanh tìm kiếm ga
    bool consumedBySearchKey = UIPanel::handleKeyboardInput(this, dt);

    // Bảo vệ phím ESC không đóng app khi người dùng đang gõ tìm kiếm
    if (activeSearchField != SearchField::NONE || consumedBySearchKey) {
        SetExitKey(KEY_NULL);
    } else if (!IsKeyDown(KEY_ESCAPE)) {
        SetExitKey(KEY_ESCAPE);
    }

    // Không kích hoạt phím tắt toàn cục khi đang nhập liệu tìm kiếm ga
    if (activeSearchField == SearchField::NONE && !consumedBySearchKey) {
        if (IsKeyPressed(KEY_ONE))   selectTrainType(TrainType::MRT);
        if (IsKeyPressed(KEY_TWO))   selectTrainType(TrainType::LRT);
        if (IsKeyPressed(KEY_THREE)) selectTrainType(TrainType::LRT_TOURIST);

        if (IsKeyPressed(KEY_ENTER) || IsKeyPressed(KEY_KP_ENTER) || IsKeyPressed(KEY_L)) saveCurrentTrainToFleet();
        if (IsKeyPressed(KEY_SPACE) || IsKeyPressed(KEY_X)) launchAllQueuedTrains();
        if (IsKeyPressed(KEY_C)) clearSavedFleet();
        if (IsKeyPressed(KEY_R)) {
            trainViews.clear();
            trains.clear();
            pendingFleet.clear();
            currentPath.clear();
            searchOrigin.clear();
            searchDest.clear();
            searchBlocked.clear();
            scrollOrigin = 0;
            scrollDest = 0;
            scrollBlocked = 0;
            scrollSaved = 0;
            activeSearchField = SearchField::NONE;
            for (auto& [id, sv] : stationViews) {
                sv->isSelected = false;
                sv->model->isBlocked = false;
            }
            runDijkstra();
            statusMsg = "He thong da duoc Reset toan bo trang thai ve ban dau.";
        }
        if (IsKeyPressed(KEY_M)) showSatelliteMap = !showSatelliteMap;
        if (IsKeyPressed(KEY_F11) || IsKeyPressed(KEY_F)) toggleFullscreenMode();
    }

    // Click trực tiếp lên trạm trên bản đồ (chỉ khi chuột ngoài panel)
    if (!mouseOverPanel && IsMouseButtonPressed(MOUSE_LEFT_BUTTON)) {
        StationView* clicked = getHoveredStation();
        if (clicked) {
            const auto& stations = MapDatabase::getStations();
            for (size_t i = 0; i < stations.size(); ++i) {
                if (stations[i].id == clicked->model->id) {
                    if (IsKeyDown(KEY_LEFT_SHIFT) || IsKeyDown(KEY_RIGHT_SHIFT)) {
                        setDestIndex((int)i);
                    } else {
                        setOriginIndex((int)i);
                    }
                    break;
                }
            }
        }
    }
}

StationView* SimulationApp::getHoveredStation() const {
    Vector2 m = GetMousePosition();
    for (const auto& [id, sv] : stationViews) {
        if (sv->contains(m)) return sv.get();
    }
    return nullptr;
}

void SimulationApp::update(float dt) {
    // 1. Cập nhật vị trí và trạng thái của các đoàn tàu
    for (auto it = trainViews.begin(); it != trainViews.end(); ) {
        TrainView* tv = it->get();
        tv->update(dt);

        // Ghi nhận bảng thông báo khi tàu về đến ga cuối an toàn
        if (tv->isFinished && !tv->hasAnnouncedArrival) {
            tv->hasAnnouncedArrival = true;
            ArrivedTrainInfo info;
            info.trainId    = tv->model->id;
            info.type       = tv->model->type;
            info.originId   = tv->model->originStation ? tv->model->originStation->id : "";
            info.originName = tv->model->originStation ? tv->model->originStation->name : "";
            info.destId     = tv->toStation ? tv->toStation->id : (tv->fromStation ? tv->fromStation->id : "DICH");
            info.destName   = tv->toStation ? tv->toStation->name : (tv->fromStation ? tv->fromStation->name : "Ga Den");
            info.arrivedTime = (float)GetTime();
            arrivedFleet.insert(arrivedFleet.begin(), info);
            statusMsg = ">> TAU " + info.trainId + " DA VE GA " + info.destId + " AN TOAN!";
        }

        if (tv->shouldRemove()) {
            Train* rawModel = tv->model;
            auto tIt = find_if(trains.begin(), trains.end(),
                               [rawModel](const unique_ptr<Train>& p) { return p.get() == rawModel; });
            if (tIt != trains.end()) trains.erase(tIt);
            it = trainViews.erase(it);
        } else {
            ++it;
        }
    }

    // 2. LOGIC ĐIỀU PHỐI GIỮA HÀNH TRÌNH (Mid-journey Block Signaling & Tránh ga nghẽn):
    for (auto& tvPtr : trainViews) {
        TrainView* tv = tvPtr.get();
        if (tv->isFinished || tv->moving || tv->dwellTimer > 0.0f || tv->isWaitingBlock) continue;

        if (tv->fromStation && tv->toStation) {
            // KIỂM TRA 1: Ga tiếp theo có bị tắc nghẽn / sự cố không?
            if (tv->toStation->isBlocked) {
                if (!reRouteTrain(tv)) {
                    // Không có đường vòng -> DỪNG LẠI TẠI GA, TUYỆT ĐỐI KHÔNG CHẠY VÀO GA NGHẼN!
                    tv->isWaitingBlock = true;
                    tv->waitingForTrainId = "GA NGHEN: " + tv->toStation->id;
                    tv->moving = false;
                    statusMsg = ">> DUNG TAU: Tau " + tv->model->id + " dung cho tai " + tv->fromStation->id +
                                " do ga " + tv->toStation->id + " bi tac nghen!";
                }
                continue;
            }

            // KIỂM TRA 2: Đoạn ray cùng chiều có đang bị tàu khác chiếm không?
            TrainView* occupier = getSegmentOccupier(tv->fromStation, tv->toStation, tv);
            if (occupier) {
                tv->isWaitingBlock = true;
                tv->waitingForTrainId = occupier->model->id;
                tv->moving = false;

                int ord = 0;
                for (const auto& o : trainViews) {
                    if (o.get() != tv && o->isWaitingBlock && o->fromStation == tv->fromStation && o->toStation == tv->toStation)
                        ord++;
                }
                tv->waitingOrder = ord;
                statusMsg = ">> TIN HIEU DO: Tau " + tv->model->id + " dung cho tai ga " + tv->fromStation->id +
                            " (ray " + tv->fromStation->id + " -> " + tv->toStation->id + " bi chiem boi " + occupier->model->id + ")!";
            } else {
                // Đoạn ray trống và ga không bị nghẽn -> Cấp phép đi tiếp
                tv->setSegment(tv->fromStation, tv->toStation, stationPositions);
                tv->moving = true;
                tv->isWaitingBlock = false;
                tv->waitingForTrainId.clear();
            }
        }
    }

    // 3. GIẢI PHÓNG ĐOẠN RAY VÀ CẤP PHÉP XUẤT PHÁT CHO TÀU CÓ MỨC ƯU TIÊN CAO NHẤT:
    for (auto& wPtr : trainViews) {
        TrainView* w = wPtr.get();
        if (!w->isWaitingBlock || w->isFinished || !w->fromStation || !w->toStation) continue;
        Station *sA = w->fromStation, *sB = w->toStation;

        // Nếu ga đích vẫn đang tắc -> tiếp tục chờ (sẽ tự reroute ngay khi trạng thái tắc thay đổi)
        if (sB->isBlocked) continue;

        if (!isSegmentOccupied(sA, sB, nullptr)) {
            TrainView* best = w;
            for (auto& oPtr : trainViews) {
                TrainView* o = oPtr.get();
                if (o->isWaitingBlock && o->fromStation == sA && o->toStation == sB) {
                    if (o->model->priority < best->model->priority ||
                       (o->model->priority == best->model->priority && o->waitingOrder < best->waitingOrder)) {
                        best = o;
                    }
                }
            }

            best->isWaitingBlock = false;
            best->waitingForTrainId.clear();
            best->waitingOrder = 0;
            best->setSegment(sA, sB, stationPositions);
            best->moving = true;
            best->dwellTimer = 0.2f;

            statusMsg = ">> TIN HIEU XANH: Giai phong ray " + sA->id + " -> " + sB->id +
                        " cho tau " + best->model->id + " (UT" + to_string(best->model->priority) + ")!";

            for (auto& oPtr : trainViews) {
                TrainView* o = oPtr.get();
                if (o != best && o->isWaitingBlock && o->fromStation == sA && o->toStation == sB) {
                    o->waitingForTrainId = best->model->id;
                    if (o->waitingOrder > 0) o->waitingOrder--;
                }
            }
        }
    }
}

void SimulationApp::render() {
    ClearBackground(UI_BG_DARK);

    // 1. Bản đồ vệ tinh Đà Nẵng
    if (mapTextureLoaded && showSatelliteMap) {
        Rectangle src = {0.0f, 0.0f, (float)mapTexture.width, (float)mapTexture.height};
        Rectangle dst = {mapOffsetX, mapOffsetY, mapTexture.width * mapScale, mapTexture.height * mapScale};
        DrawTexturePro(mapTexture, src, dst, {0, 0}, 0.0f, Color{230, 240, 255, 245});
        DrawRectangleLinesEx(dst, ScaleF(2.0f), Color{60, 110, 190, 180});
    }

    // 2. Vẽ toàn bộ mạng lưới đường ray 2 chiều (Double tracks + tà-vẹt + mũi tên)
    for (const auto& tv : trackViews) tv->draw();

    // 3. Vẽ vệt sáng lộ trình Dijkstra hiện tại (bám chuẩn làn ray bên phải)
    if (currentPath.size() >= 2) {
        float pulse = (sinf((float)GetTime() * 4.0f) + 1.0f) * 0.5f;
        for (size_t i = 0; i < currentPath.size() - 1; ++i) {
            Station* sA = currentPath[i];
            Station* sB = currentPath[i + 1];
            if (!stationPositions.count(sA->id) || !stationPositions.count(sB->id)) continue;

            Vector2 p1 = stationPositions.at(sA->id), p2 = stationPositions.at(sB->id);
            float dx = p2.x - p1.x, dy = p2.y - p1.y;
            float len = sqrtf(dx * dx + dy * dy);
            if (len > 0.001f) {
                float nx = -dy / len, ny = dx / len;
                float off = ScaleF(4.2f);
                Vector2 p1Off = {p1.x + nx * off, p1.y + ny * off};
                Vector2 p2Off = {p2.x + nx * off, p2.y + ny * off};
                DrawLineEx(p1Off, p2Off, ScaleF(8.0f), Color{0, 220, 255, (unsigned char)(60 + (int)(pulse * 90))});
                DrawLineEx(p1Off, p2Off, ScaleF(3.0f), Color{255, 255, 255, (unsigned char)(180 + (int)(pulse * 75))});
            }
        }
    }

    // 4. Vẽ các nhà ga và nhãn
    for (const auto& [id, sv] : stationViews) sv->draw();
    for (const auto& [id, sv] : stationViews) sv->drawLabel();

    // 5. Vẽ các đoàn tàu và nhãn tàu
    for (const auto& tv : trainViews) { tv->draw(); tv->drawLabel(); }

    // 6. Header bar
    int headerH = ScaleI(44.0f);
    DrawRectangle(0, 0, screenW, headerH, UI_PANEL_COLOR);
    DrawLine(0, headerH, screenW, headerH, UI_PANEL_BORDER);
    const char* title = "HE THONG DIEU PHOI TAU HOA DAN DUNG - TP. DA NANG";
    int tSize = ScaleI(17.0f);
    DrawTextBold(title, (int)((screenW - MeasureTextBold(title, tSize).x) * 0.5f), ScaleI(12.0f), tSize, UI_TEXT_PRIMARY);

    // 7. Bảng điều khiển Trái (Thiết lập & Lập lịch) và Phải (Giám sát & Sự cố)
    UIPanel::drawLeftPanel(this);
    UIPanel::drawRightPanel(this);
    UIPanel::drawStatusBar(this);
}
