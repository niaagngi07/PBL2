#ifndef SIMULATION_APP_H
#define SIMULATION_APP_H

#include <memory>
#include <string>
#include <unordered_map>
#include <vector>
#include "raylib.h"
#include "Graph.h"
#include "Train.h"
#include "StationView.h"
#include "TrackView.h"
#include "TrainView.h"
#include "MapDatabase.h"
#include "SegmentTree.h"

class UIPanel;

enum class SearchField {
    NONE,
    ORIGIN,
    DEST,
    BLOCKED
};

struct QueuedDispatch {
    std::string           trainId;
    TrainType             type;
    int                   priority;
    Station*              startStation;
    Station*              endStation;
    std::vector<Station*> path;
    double                totalDistanceKm;
    double                estimatedMinutes;
};

struct ArrivedTrainInfo {
    std::string trainId;
    TrainType   type;
    std::string originId;
    std::string originName;
    std::string destId;
    std::string destName;
    float       arrivedTime;
};

class SimulationApp {
    friend class UIPanel;

private:
    int       screenW, screenH;
    bool      isFullscreen, mapTextureLoaded, showSatelliteMap;
    Texture2D mapTexture;
    float     mapScale, mapOffsetX, mapOffsetY;

    Graph                                                   graph;
    std::unordered_map<std::string, std::unique_ptr<StationView>> stationViews;
    std::vector<std::unique_ptr<TrackView>>                 trackViews;
    std::vector<std::unique_ptr<TrainView>>                 trainViews;
    std::vector<std::unique_ptr<Train>>                     trains;
    std::unordered_map<std::string, Vector2>                stationPositions;

    // Cấu hình chọn tàu ở bảng bên trái
    TrainType activeTrainType;
    int       selectedTrainNum;
    int       originIndex;
    int       destIndex;

    // Cuộn danh sách trên giao diện
    int       scrollOrigin;
    int       scrollDest;
    int       scrollBlocked;
    int       scrollSaved;
    int       scrollArrived;

    // Thanh tìm kiếm tên/mã ga
    SearchField activeSearchField;
    std::string searchOrigin;
    std::string searchDest;
    std::string searchBlocked;
    float       backspaceHoldTimer;
    float       backspaceRepeatTimer;

    // Hạm đội đã lưu & Nhật ký tàu đến nơi
    std::vector<QueuedDispatch>   pendingFleet;
    std::vector<ArrivedTrainInfo> arrivedFleet;
    std::vector<Station*>         currentPath;
    SegmentTree                   routeDistTree;
    SegmentTree                   routeTimeTree;
    double                        currentTotalDistKm;
    double                        currentTotalMin;
    std::string                   statusMsg;
    int                           trainCounter;

    void buildPathMetrics(const std::vector<Station*>& path, TrainType t,
                          std::vector<double>& outDists, std::vector<double>& outTimes) const;

    void buildMap();
    void buildViews();
    void recalculateViewport();
    void toggleFullscreenMode();
    void processEvents(float dt);
    void update(float dt);
    void render();

    bool spawnTrainOnPath(const std::vector<Station*>& path, TrainType t, const std::string& customId);

public:
    SimulationApp(int width = 1920, int height = 1080);
    ~SimulationApp();

    SimulationApp(const SimulationApp&) = delete;
    SimulationApp& operator=(const SimulationApp&) = delete;

    void run();

    void selectTrainType(TrainType t);
    void selectTrainNum(int num);
    void setOriginIndex(int idx);
    void setDestIndex(int idx);
    void toggleBlockedStation(const std::string& stId);
    void saveCurrentTrainToFleet();
    void removeSavedTrain(size_t idx);
    void clearSavedFleet();
    void launchAllQueuedTrains();
    void clearArrivedFleet();
    void runDijkstra();

    // Tự động tái định tuyến khi phát hiện ga tắc nghẽn
    bool reRouteTrain(TrainView* tv);

    bool isSegmentOccupied(Station* from, Station* to, TrainView* excludeTrain) const;
    TrainView* getSegmentOccupier(Station* from, Station* to, TrainView* excludeTrain) const;

    int getPanelWidth() const;
    Rectangle getLeftPanelRec() const;
    Rectangle getRightPanelRec() const;
    StationView* getHoveredStation() const;
};

#endif // SIMULATION_APP_H
