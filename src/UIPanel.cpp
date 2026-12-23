#include "UIPanel.h"
#include "SimulationApp.h"
#include "RenderUtils.h"
#include "MapDatabase.h"
#include <algorithm>
#include <cctype>
#include <cmath>
#include <cstdio>
#include <sstream>

using namespace std;

namespace {

string toLowerAscii(const string& s) {
    string res = s;
    for (char& c : res) {
        c = (char)tolower((unsigned char)c);
    }
    return res;
}

vector<int> filterStationIndices(const vector<StationData>& stations, const string& query) {
    vector<int> result;
    string qLower = toLowerAscii(query);

    vector<string> tokens;
    istringstream iss(qLower);
    string tok;
    while (iss >> tok) {
        tokens.push_back(tok);
    }

    result.reserve(stations.size());
    if (tokens.empty()) {
        for (int i = 0; i < (int)stations.size(); ++i) {
            result.push_back(i);
        }
        return result;
    }

    for (int i = 0; i < (int)stations.size(); ++i) {
        string haystack = toLowerAscii(stations[i].id + " " + stations[i].name);
        bool matchedAll = true;
        for (const string& t : tokens) {
            if (haystack.find(t) == string::npos) {
                matchedAll = false;
                break;
            }
        }
        if (matchedAll) {
            result.push_back(i);
        }
    }
    return result;
}

Rectangle getSearchClearBtnRec(Rectangle box) {
    float btnSize = box.height - ScaleF(8.0f);
    return {
        box.x + box.width - btnSize - ScaleF(5.0f),
        box.y + (box.height - btnSize) * 0.5f,
        btnSize,
        btnSize
    };
}

// Cắt gọn chuỗi bằng "..." theo chiều rộng tối đa (không dùng ScissorMode để tránh lỗi High-DPI)
string fitTextEllipsis(const string& text, int fontSize, float maxWidth, bool bold) {
    if (maxWidth <= 4.0f || text.empty()) return "";
    auto measure = [fontSize, bold](const string& s) -> float {
        return bold ? MeasureTextBold(s.c_str(), fontSize).x : MeasureTextF(s.c_str(), fontSize).x;
    };
    if (measure(text) <= maxWidth) return text;

    const string dots = "...";
    float dotsW = measure(dots);
    if (dotsW >= maxWidth) return "";

    size_t lo = 0, hi = text.size();
    while (lo < hi) {
        size_t mid = lo + (hi - lo + 1) / 2;
        if (measure(text.substr(0, mid)) + dotsW <= maxWidth) lo = mid;
        else hi = mid - 1;
    }
    return text.substr(0, lo) + dots;
}

// Giữ phần đuôi chuỗi cho ô nhập tìm kiếm khi người dùng gõ dài hơn chiều rộng ô
string fitTextTail(const string& text, int fontSize, float maxWidth, bool bold) {
    if (maxWidth <= 4.0f || text.empty()) return "";
    auto measure = [fontSize, bold](const string& s) -> float {
        return bold ? MeasureTextBold(s.c_str(), fontSize).x : MeasureTextF(s.c_str(), fontSize).x;
    };
    if (measure(text) <= maxWidth) return text;

    size_t start = 0;
    while (start < text.size() && measure(text.substr(start)) > maxWidth) {
        start++;
    }
    return text.substr(start);
}

void drawSearchBox(Rectangle box, const string& query, const char* placeholder,
                   bool isFocused, int matchCount, int totalCount, Vector2 mouse) {
    bool hov = CheckCollisionPointRec(mouse, box);

    Color bg = isFocused ? Color{16, 28, 52, 250}
                         : (hov ? Color{14, 23, 42, 240} : Color{9, 14, 26, 235});
    Color border = isFocused ? UI_TEXT_ACCENT
                             : (hov ? Color{75, 130, 195, 220} : UI_PANEL_BORDER);

    DrawRectangleRec(box, bg);
    DrawRectangleLinesEx(box, isFocused ? 1.5f : 1.0f, border);

    // Biểu tượng kính lúp bên trái
    float iconCx = box.x + ScaleF(13.0f);
    float iconCy = box.y + box.height * 0.5f - ScaleF(1.0f);
    float iconR  = ScaleF(4.5f);
    Color iconCol = isFocused ? UI_TEXT_ACCENT : UI_TEXT_SECONDARY;
    DrawCircleLines((int)iconCx, (int)iconCy, iconR, iconCol);
    DrawLineEx(
        {iconCx + iconR * 0.72f, iconCy + iconR * 0.72f},
        {iconCx + iconR + ScaleF(3.5f), iconCy + iconR + ScaleF(3.5f)},
        ScaleF(1.6f), iconCol
    );

    int fontSize = ScaleI(12.0f);
    float rightReserved = ScaleF(8.0f);

    // Nút xóa nhanh [x] khi đã nhập từ khóa
    if (!query.empty()) {
        Rectangle clearRec = getSearchClearBtnRec(box);
        bool hovClear = CheckCollisionPointRec(mouse, clearRec);
        DrawRectangleRec(clearRec, hovClear ? Color{165, 45, 45, 245} : Color{75, 30, 38, 220});
        DrawRectangleLinesEx(clearRec, 1.0f, hovClear ? Color{255, 130, 130, 255} : Color{180, 75, 85, 210});
        Vector2 xSz = MeasureTextBold("x", ScaleI(11.0f));
        DrawTextBold("x",
                     (int)(clearRec.x + (clearRec.width - xSz.x) * 0.5f),
                     (int)(clearRec.y + (clearRec.height - xSz.y) * 0.5f - ScaleF(1.0f)),
                     ScaleI(11.0f), Color{255, 220, 220, 255});
        rightReserved += clearRec.width + ScaleF(6.0f);
    }

    // Nhãn hiển thị số ga khớp (ví dụ: 3/32 hoặc 32 ga)
    string badge = query.empty()
        ? (to_string(totalCount) + " ga")
        : (to_string(matchCount) + "/" + to_string(totalCount));
    int badgeFont = ScaleI(11.0f);
    Vector2 badgeSz = MeasureTextF(badge.c_str(), badgeFont);
    Color badgeCol = (!query.empty() && matchCount == 0) ? Color{255, 110, 110, 255}
                                                         : (isFocused ? UI_TEXT_ACCENT : UI_TEXT_SECONDARY);
    float badgeX = box.x + box.width - rightReserved - badgeSz.x;
    float badgeY = box.y + (box.height - badgeSz.y) * 0.5f;
    DrawTextF(badge.c_str(), (int)badgeX, (int)badgeY, badgeFont, badgeCol);
    rightReserved += badgeSz.x + ScaleF(8.0f);

    // Vùng văn bản tự cắt gọn theo chiều rộng (an toàn tuyệt đối với High-DPI)
    float textLeft = box.x + ScaleF(26.0f);
    float textW = max(10.0f, box.width - ScaleF(26.0f) - rightReserved);
    float textY = box.y + (box.height - (float)fontSize) * 0.5f;

    if (query.empty()) {
        string phText = fitTextEllipsis(placeholder, fontSize, textW, false);
        Color phCol = isFocused ? Color{110, 135, 170, 190} : UI_TEXT_SECONDARY;
        DrawTextF(phText.c_str(), (int)textLeft, (int)textY, fontSize, phCol);
        if (isFocused && fmod(GetTime(), 1.0) < 0.55) {
            DrawLineEx(
                {textLeft, box.y + ScaleF(5.0f)},
                {textLeft, box.y + box.height - ScaleF(5.0f)},
                ScaleF(1.6f), UI_TEXT_ACCENT
            );
        }
    } else {
        float caretSpace = ScaleF(5.0f);
        string visibleQ = fitTextTail(query, fontSize, max(10.0f, textW - caretSpace), true);
        DrawTextBold(visibleQ.c_str(), (int)textLeft, (int)textY, fontSize, UI_TEXT_PRIMARY);
        if (isFocused && fmod(GetTime(), 1.0) < 0.55) {
            float caretX = textLeft + MeasureTextBold(visibleQ.c_str(), fontSize).x + ScaleF(2.0f);
            DrawLineEx(
                {caretX, box.y + ScaleF(5.0f)},
                {caretX, box.y + box.height - ScaleF(5.0f)},
                ScaleF(1.6f), UI_TEXT_ACCENT
            );
        }
    }
}

struct LeftPanelLayout {
    Rectangle panelRec;
    int px, py, pw, ph;
    int tx, tw;

    int sec1TitleY;
    Rectangle typeBtnRecs[3];
    int pillSubtitleY;
    int maxNum;
    vector<Rectangle> pillRecs;
    int sep1Y;

    int origTitleY;
    Rectangle origBannerRec;
    Rectangle origSearchRec;
    Rectangle origListRec;
    Rectangle origBtnUp;
    Rectangle origBtnDown;
    int sep2Y;

    int destTitleY;
    Rectangle destBannerRec;
    Rectangle destSearchRec;
    Rectangle destListRec;
    Rectangle destBtnUp;
    Rectangle destBtnDown;

    int rowH;
    int visibleRows;

    Rectangle routeBannerRec;
    Rectangle btnSaveRec;
    Rectangle btnLaunchRec;
};

struct RightPanelLayout {
    Rectangle panelRec;
    int px, py, pw, ph;
    int tx, tw;

    int blkTitleY;
    int blkHintY;
    Rectangle blkSearchRec;
    Rectangle blkListRec;
    Rectangle blkBtnUp;
    Rectangle blkBtnDown;
    int blkRowH;
    int blkVisibleRows;
    int sep1Y;

    int fleetTitleY;
    Rectangle fleetClearBtnRec;
    Rectangle fleetListRec;
    Rectangle fleetBtnUp;
    Rectangle fleetBtnDown;
    int fleetRowH;
    int fleetVisibleRows;
    int sep2Y;

    int arrTitleY;
    Rectangle arrClearBtnRec;
    Rectangle arrListRec;
    Rectangle arrBtnUp;
    Rectangle arrBtnDown;
    int arrRowH;
    int arrVisibleRows;
};

LeftPanelLayout computeLeftLayout(const SimulationApp* app, TrainType activeType, int screenH) {
    LeftPanelLayout L{};
    L.pw = app->getPanelWidth();
    L.px = ScaleI(14.0f);
    L.py = ScaleI(52.0f);
    L.ph = screenH - L.py - ScaleI(54.0f);
    L.panelRec = {(float)L.px, (float)L.py, (float)L.pw, (float)L.ph};

    L.tx = L.px + ScaleI(14.0f);
    L.tw = L.pw - ScaleI(28.0f);

    int curY = L.py + ScaleI(44.0f);

    // Section 1: Loại tàu & số hiệu
    L.sec1TitleY = curY;
    curY += ScaleI(22.0f);

    float btnGap = ScaleF(8.0f);
    float btnW = ((float)L.tw - btnGap * 2.0f) / 3.0f;
    float btnH = ScaleF(36.0f);
    for (int i = 0; i < 3; ++i) {
        L.typeBtnRecs[i] = {(float)L.tx + i * (btnW + btnGap), (float)curY, btnW, btnH};
    }
    curY += (int)btnH + ScaleI(8.0f);

    L.pillSubtitleY = curY;
    curY += ScaleI(16.0f);

    L.maxNum = (activeType == TrainType::MRT) ? 4 : ((activeType == TrainType::LRT) ? 11 : 4);
    int pillsPerRow = (activeType == TrainType::LRT) ? 6 : 4;
    float pillGap = ScaleF(5.0f);
    float pillH = ScaleF(26.0f);

    L.pillRecs.reserve(L.maxNum);
    for (int n = 1; n <= L.maxNum; ++n) {
        int row = (n - 1) / pillsPerRow;
        int col = (n - 1) % pillsPerRow;
        int itemsInThisRow = (row == 0 && activeType == TrainType::LRT) ? 6 : (activeType == TrainType::LRT ? 5 : 4);
        float pW = ((float)L.tw - pillGap * (float)(itemsInThisRow - 1)) / (float)itemsInThisRow;
        float pX = (float)L.tx + col * (pW + pillGap);
        float pY = (float)curY + row * (pillH + ScaleF(5.0f));
        L.pillRecs.push_back({pX, pY, pW, pillH});
    }
    curY += (activeType == TrainType::LRT ? ScaleI(60.0f) : ScaleI(30.0f)) + ScaleI(8.0f);

    L.sep1Y = curY;
    curY += ScaleI(8.0f);

    // Tính toán chiều cao linh hoạt cho 2 danh sách ga để vừa đẹp từ 760p đến 4K
    int bannerH = ScaleI(28.0f);
    int searchH = ScaleI(28.0f);
    int routeH  = ScaleI(28.0f);
    int saveH   = ScaleI(38.0f);
    int launchH = ScaleI(40.0f);

    int fixedBelowSep1 =
        (ScaleI(19.0f) + bannerH + ScaleI(5.0f) + searchH + ScaleI(5.0f)) + // Tiêu đề + banner + search ga đầu
        (ScaleI(8.0f) + ScaleI(8.0f)) +                                      // Khoảng cách + đường kẻ giữa 2 mục
        (ScaleI(19.0f) + bannerH + ScaleI(5.0f) + searchH + ScaleI(5.0f)) + // Tiêu đề + banner + search ga cuối
        (ScaleI(8.0f) + routeH + ScaleI(6.0f) + saveH + ScaleI(6.0f) + launchH + ScaleI(10.0f));

    int remainingForLists = (L.py + L.ph) - curY - fixedBelowSep1;
    int listH = clamp(remainingForLists / 2, ScaleI(56.0f), ScaleI(142.0f));

    L.rowH = ScaleI(28.0f);
    L.visibleRows = max(1, listH / L.rowH);

    // Section 2: Ga đầu
    L.origTitleY = curY;
    curY += ScaleI(19.0f);

    L.origBannerRec = {(float)L.tx, (float)curY, (float)L.tw, (float)bannerH};
    curY += bannerH + ScaleI(5.0f);

    L.origSearchRec = {(float)L.tx, (float)curY, (float)L.tw, (float)searchH};
    curY += searchH + ScaleI(5.0f);

    L.origListRec = {(float)L.tx, (float)curY, (float)L.tw, (float)listH};
    L.origBtnUp   = {(float)(L.tx + L.tw - ScaleI(24.0f)), (float)curY + ScaleF(2.0f), ScaleF(22.0f), (float)(listH / 2 - ScaleI(3.0f))};
    L.origBtnDown = {(float)(L.tx + L.tw - ScaleI(24.0f)), (float)(curY + listH / 2 + ScaleI(1.0f)), ScaleF(22.0f), (float)(listH / 2 - ScaleI(3.0f))};
    curY += listH + ScaleI(8.0f);

    L.sep2Y = curY;
    curY += ScaleI(8.0f);

    // Section 3: Ga cuối
    L.destTitleY = curY;
    curY += ScaleI(19.0f);

    L.destBannerRec = {(float)L.tx, (float)curY, (float)L.tw, (float)bannerH};
    curY += bannerH + ScaleI(5.0f);

    L.destSearchRec = {(float)L.tx, (float)curY, (float)L.tw, (float)searchH};
    curY += searchH + ScaleI(5.0f);

    L.destListRec = {(float)L.tx, (float)curY, (float)L.tw, (float)listH};
    L.destBtnUp   = {(float)(L.tx + L.tw - ScaleI(24.0f)), (float)curY + ScaleF(2.0f), ScaleF(22.0f), (float)(listH / 2 - ScaleI(3.0f))};
    L.destBtnDown = {(float)(L.tx + L.tw - ScaleI(24.0f)), (float)(curY + listH / 2 + ScaleI(1.0f)), ScaleF(22.0f), (float)(listH / 2 - ScaleI(3.0f))};
    curY += listH + ScaleI(8.0f);

    // Thông tin lộ trình + Nút Save + Nút Launch
    L.routeBannerRec = {(float)L.tx, (float)curY, (float)L.tw, (float)routeH};
    curY += routeH + ScaleI(6.0f);

    L.btnSaveRec = {(float)L.tx, (float)curY, (float)L.tw, (float)saveH};
    curY += saveH + ScaleI(6.0f);

    L.btnLaunchRec = {(float)L.tx, (float)curY, (float)L.tw, (float)launchH};

    return L;
}

RightPanelLayout computeRightLayout(const SimulationApp* app, int screenW, int screenH) {
    RightPanelLayout R{};
    R.pw = app->getPanelWidth();
    R.px = screenW - R.pw - ScaleI(14.0f);
    R.py = ScaleI(52.0f);
    R.ph = screenH - R.py - ScaleI(54.0f);
    R.panelRec = {(float)R.px, (float)R.py, (float)R.pw, (float)R.ph};

    R.tx = R.px + ScaleI(14.0f);
    R.tw = R.pw - ScaleI(28.0f);

    int curY = R.py + ScaleI(44.0f);

    // Section 1: Ga bị tắc nghẽn / sự cố
    R.blkTitleY = curY;
    curY += ScaleI(19.0f);

    R.blkHintY = curY;
    curY += ScaleI(16.0f);

    int searchH = ScaleI(28.0f);
    R.blkSearchRec = {(float)R.tx, (float)curY, (float)R.tw, (float)searchH};
    curY += searchH + ScaleI(5.0f);

    int blockListH = clamp((R.ph - ScaleI(220.0f)) / 3, ScaleI(92.0f), ScaleI(152.0f));
    R.blkRowH = ScaleI(30.0f);
    R.blkVisibleRows = max(1, blockListH / R.blkRowH);
    R.blkListRec  = {(float)R.tx, (float)curY, (float)R.tw, (float)blockListH};
    R.blkBtnUp    = {(float)(R.tx + R.tw - ScaleI(24.0f)), (float)curY + ScaleF(2.0f), ScaleF(22.0f), (float)(blockListH / 2 - ScaleI(3.0f))};
    R.blkBtnDown  = {(float)(R.tx + R.tw - ScaleI(24.0f)), (float)(curY + blockListH / 2 + ScaleI(1.0f)), ScaleF(22.0f), (float)(blockListH / 2 - ScaleI(3.0f))};
    curY += blockListH + ScaleI(8.0f);

    R.sep1Y = curY;
    curY += ScaleI(8.0f);

    // Section 2: Danh sách tàu đã lưu
    R.fleetTitleY = curY;
    R.fleetClearBtnRec = {(float)(R.tx + R.tw - ScaleI(62.0f)), (float)(curY - ScaleI(2.0f)), ScaleF(62.0f), ScaleF(19.0f)};
    curY += ScaleI(20.0f);

    int fleetListH = clamp((R.ph - ScaleI(220.0f)) / 3, ScaleI(92.0f), ScaleI(124.0f));
    R.fleetRowH = ScaleI(30.0f);
    R.fleetVisibleRows = max(1, fleetListH / R.fleetRowH);
    R.fleetListRec = {(float)R.tx, (float)curY, (float)R.tw, (float)fleetListH};
    R.fleetBtnUp   = {(float)(R.tx + R.tw - ScaleI(24.0f)), (float)curY + ScaleF(2.0f), ScaleF(22.0f), (float)(fleetListH / 2 - ScaleI(3.0f))};
    R.fleetBtnDown = {(float)(R.tx + R.tw - ScaleI(24.0f)), (float)(curY + fleetListH / 2 + ScaleI(1.0f)), ScaleF(22.0f), (float)(fleetListH / 2 - ScaleI(3.0f))};
    curY += fleetListH + ScaleI(8.0f);

    R.sep2Y = curY;
    curY += ScaleI(8.0f);

    // Section 3: Thông báo tàu đã đến nơi
    R.arrTitleY = curY;
    R.arrClearBtnRec = {(float)(R.tx + R.tw - ScaleI(62.0f)), (float)(curY - ScaleI(2.0f)), ScaleF(62.0f), ScaleF(19.0f)};
    curY += ScaleI(20.0f);

    int arrListH = max(ScaleI(68.0f), R.ph - (curY - R.py) - ScaleI(12.0f));
    R.arrRowH = ScaleI(32.0f);
    R.arrVisibleRows = max(1, arrListH / R.arrRowH);
    R.arrListRec = {(float)R.tx, (float)curY, (float)R.tw, (float)arrListH};
    R.arrBtnUp   = {(float)(R.tx + R.tw - ScaleI(24.0f)), (float)curY + ScaleF(2.0f), ScaleF(22.0f), (float)(arrListH / 2 - ScaleI(3.0f))};
    R.arrBtnDown = {(float)(R.tx + R.tw - ScaleI(24.0f)), (float)(curY + arrListH / 2 + ScaleI(1.0f)), ScaleF(22.0f), (float)(arrListH / 2 - ScaleI(3.0f))};

    return R;
}

void drawScrollButtons(Rectangle btnUp, Rectangle btnDown, Vector2 mouse) {
    bool hovUp = CheckCollisionPointRec(mouse, btnUp);
    bool hovDn = CheckCollisionPointRec(mouse, btnDown);
    DrawRectangleRec(btnUp, hovUp ? Color{40, 66, 110, 245} : Color{25, 42, 72, 230});
    DrawRectangleLinesEx(btnUp, 1.0f, hovUp ? UI_TEXT_ACCENT : UI_PANEL_BORDER);
    Vector2 uSz = MeasureTextBold("^", ScaleI(13.0f));
    DrawTextBold("^", (int)(btnUp.x + (btnUp.width - uSz.x) * 0.5f), (int)(btnUp.y + (btnUp.height - uSz.y) * 0.5f), ScaleI(13.0f), UI_TEXT_PRIMARY);

    DrawRectangleRec(btnDown, hovDn ? Color{40, 66, 110, 245} : Color{25, 42, 72, 230});
    DrawRectangleLinesEx(btnDown, 1.0f, hovDn ? UI_TEXT_ACCENT : UI_PANEL_BORDER);
    Vector2 dSz = MeasureTextBold("v", ScaleI(13.0f));
    DrawTextBold("v", (int)(btnDown.x + (btnDown.width - dSz.x) * 0.5f), (int)(btnDown.y + (btnDown.height - dSz.y) * 0.5f), ScaleI(13.0f), UI_TEXT_PRIMARY);
}

} // namespace

void UIPanel::drawModernPanel(int x, int y, int w, int h, const char* title) {
    DrawRectangle(x, y, w, h, UI_PANEL_COLOR);
    DrawRectangleLines(x, y, w, h, UI_PANEL_BORDER);
    int headH = ScaleI(38.0f);
    DrawRectangle(x, y, w, headH, UI_PANEL_HEADER);
    DrawLine(x, y + headH, x + w, y + headH, UI_PANEL_BORDER);
    DrawTextBold(title, x + ScaleI(16.0f), y + ScaleI(9.0f), ScaleI(16.0f), UI_TEXT_ACCENT);
}

void UIPanel::drawLeftPanel(SimulationApp* app) {
    LeftPanelLayout L = computeLeftLayout(app, app->activeTrainType, app->screenH);
    drawModernPanel(L.px, L.py, L.pw, L.ph, "THIET LAP & LAP LICH TAU");

    const auto& stations = MapDatabase::getStations();
    Vector2 mouse = GetMousePosition();

    // ── ĐỀ MỤC 1: CHỌN LOẠI TÀU (3 MÀU) & SỐ HIỆU ───────────────────────────
    DrawTextBold("1. CHON LOAI TAU & SO HIEU:", L.tx, L.sec1TitleY, ScaleI(15.0f), UI_TEXT_GOLD);

    struct TypeBtn { TrainType type; const char* name; Color col; };
    TypeBtn typeBtns[] = {
        {TrainType::MRT,         "MRT",    Color{255,  75,  75, 255}},
        {TrainType::LRT,         "LRT",    Color{255, 195,  40, 255}},
        {TrainType::LRT_TOURIST, "LRT DL", Color{ 70, 225, 110, 255}}
    };

    for (int i = 0; i < 3; ++i) {
        bool act = (app->activeTrainType == typeBtns[i].type);
        Rectangle r = L.typeBtnRecs[i];
        bool hov = CheckCollisionPointRec(mouse, r);

        Color bg = act ? Color{35, 75, 130, 245} : (hov ? Color{28, 40, 68, 220} : Color{18, 26, 45, 190});
        DrawRectangleRec(r, bg);
        DrawRectangleLinesEx(r, act ? 2.0f : 1.0f, act ? UI_TEXT_GOLD : (hov ? UI_TEXT_ACCENT : Color{60, 90, 140, 180}));

        DrawCircle((int)(r.x + ScaleF(14.0f)), (int)(r.y + r.height * 0.5f), ScaleF(6.0f), typeBtns[i].col);
        DrawTextBold(typeBtns[i].name, (int)(r.x + ScaleF(26.0f)), (int)(r.y + ScaleF(9.0f)), ScaleI(14.0f), act ? UI_TEXT_GOLD : UI_TEXT_PRIMARY);
    }

    // Hàng chọn số hiệu tàu
    DrawTextF("Chon so hieu tau (Click de doi so):", L.tx, L.pillSubtitleY, ScaleI(12.0f), UI_TEXT_SECONDARY);
    string prefix = (app->activeTrainType == TrainType::MRT) ? "MRT-" : ((app->activeTrainType == TrainType::LRT) ? "LRT-" : "DL-");

    for (int n = 1; n <= L.maxNum; ++n) {
        Rectangle pr = L.pillRecs[n - 1];
        bool act = (app->selectedTrainNum == n);
        bool hov = CheckCollisionPointRec(mouse, pr);

        Color pBg = act ? Color{45, 105, 175, 245} : (hov ? Color{30, 48, 80, 210} : Color{18, 25, 45, 180});
        DrawRectangleRec(pr, pBg);
        DrawRectangleLinesEx(pr, act ? 1.8f : 1.0f, act ? UI_TEXT_GOLD : (hov ? UI_TEXT_ACCENT : Color{60, 85, 125, 160}));

        string lbl = (app->activeTrainType == TrainType::MRT ? "M" : (app->activeTrainType == TrainType::LRT ? "L" : "D")) + to_string(n);
        Vector2 mSz = MeasureTextBold(lbl.c_str(), ScaleI(12.0f));
        DrawTextBold(lbl.c_str(), (int)(pr.x + (pr.width - mSz.x) * 0.5f), (int)(pr.y + (pr.height - mSz.y) * 0.5f), ScaleI(12.0f), act ? UI_TEXT_GOLD : UI_TEXT_PRIMARY);
    }

    DrawLine(L.px + ScaleI(8.0f), L.sep1Y, L.px + L.pw - ScaleI(8.0f), L.sep1Y, UI_PANEL_BORDER);

    // ── ĐỀ MỤC 2: CHỌN GA ĐẦU (XUẤT PHÁT) ────────────────────────────────────
    DrawTextBold("2. CHON GA DAU (XUAT PHAT):", L.tx, L.origTitleY, ScaleI(15.0f), UI_TEXT_GOLD);

    string origName = (app->originIndex >= 0 && app->originIndex < (int)stations.size())
                      ? (stations[app->originIndex].id + " - " + stations[app->originIndex].name) : "Chua chon ga dau";
    DrawRectangleRec(L.origBannerRec, Color{15, 40, 75, 230});
    DrawRectangleLinesEx(L.origBannerRec, 1.2f, Color{0, 200, 255, 220});
    string origBannerTxt = fitTextEllipsis(origName, ScaleI(13.0f), L.origBannerRec.width - ScaleF(20.0f), true);
    DrawTextBold(origBannerTxt.c_str(), (int)L.origBannerRec.x + ScaleI(10.0f), (int)L.origBannerRec.y + ScaleI(6.0f), ScaleI(13.0f), Color{140, 235, 255, 255});

    vector<int> filteredOrig = filterStationIndices(stations, app->searchOrigin);
    drawSearchBox(L.origSearchRec, app->searchOrigin, "Tim ga dau (ten hoac ma ga)...",
                  app->activeSearchField == SearchField::ORIGIN,
                  (int)filteredOrig.size(), (int)stations.size(), mouse);

    DrawRectangleRec(L.origListRec, Color{12, 18, 32, 220});
    DrawRectangleLinesEx(L.origListRec, 1.0f, UI_PANEL_BORDER);

    int maxScrollOrig = max(0, (int)filteredOrig.size() - L.visibleRows);
    int scrollOrig = clamp(app->scrollOrigin, 0, maxScrollOrig);
    app->scrollOrigin = scrollOrig;

    if (filteredOrig.empty()) {
        DrawTextF("Khong tim thay ga phu hop!", (int)L.origListRec.x + ScaleI(10.0f), (int)L.origListRec.y + ScaleI(10.0f), ScaleI(12.0f), Color{255, 150, 130, 230});
    } else {
        float rowW = L.origListRec.width - ScaleF(28.0f);
        for (int i = 0; i < L.visibleRows && (scrollOrig + i) < (int)filteredOrig.size(); ++i) {
            int idx = filteredOrig[scrollOrig + i];
            bool isSel = (app->originIndex == idx);
            Rectangle rRow = {L.origListRec.x + 2.0f, L.origListRec.y + i * L.rowH + 1.0f, rowW, (float)L.rowH - 2.0f};
            bool hov = CheckCollisionPointRec(mouse, rRow);

            Station* st = app->graph.getStation(stations[idx].id);
            bool isBlk = st ? st->isBlocked : false;

            if (isSel) {
                DrawRectangleRec(rRow, Color{25, 75, 135, 240});
                DrawRectangleLinesEx(rRow, 1.2f, UI_TEXT_GOLD);
            } else if (hov) {
                DrawRectangleRec(rRow, Color{25, 40, 65, 200});
            }

            string itemText = fitTextEllipsis(stations[idx].id + ": " + stations[idx].name, ScaleI(12.0f), rowW - ScaleF(12.0f), true);
            Color txtCol = isSel ? UI_TEXT_GOLD : (isBlk ? Color{255, 95, 95, 255} : (hov ? UI_TEXT_ACCENT : UI_TEXT_PRIMARY));
            DrawTextBold(itemText.c_str(), (int)L.origListRec.x + ScaleI(8.0f), (int)L.origListRec.y + i * L.rowH + ScaleI(6.0f), ScaleI(12.0f), txtCol);
        }
    }
    drawScrollButtons(L.origBtnUp, L.origBtnDown, mouse);

    DrawLine(L.px + ScaleI(8.0f), L.sep2Y, L.px + L.pw - ScaleI(8.0f), L.sep2Y, UI_PANEL_BORDER);

    // ── ĐỀ MỤC 3: CHỌN GA CUỐI (ĐÍCH ĐẾN) ────────────────────────────────────
    DrawTextBold("3. CHON GA CUOI (DICH DEN):", L.tx, L.destTitleY, ScaleI(15.0f), UI_TEXT_GOLD);

    string destName = (app->destIndex >= 0 && app->destIndex < (int)stations.size())
                      ? (stations[app->destIndex].id + " - " + stations[app->destIndex].name) : "Chua chon ga dich";
    DrawRectangleRec(L.destBannerRec, Color{50, 40, 15, 230});
    DrawRectangleLinesEx(L.destBannerRec, 1.2f, Color{255, 190, 40, 220});
    string destBannerTxt = fitTextEllipsis(destName, ScaleI(13.0f), L.destBannerRec.width - ScaleF(20.0f), true);
    DrawTextBold(destBannerTxt.c_str(), (int)L.destBannerRec.x + ScaleI(10.0f), (int)L.destBannerRec.y + ScaleI(6.0f), ScaleI(13.0f), Color{255, 225, 140, 255});

    vector<int> filteredDest = filterStationIndices(stations, app->searchDest);
    drawSearchBox(L.destSearchRec, app->searchDest, "Tim ga dich (ten hoac ma ga)...",
                  app->activeSearchField == SearchField::DEST,
                  (int)filteredDest.size(), (int)stations.size(), mouse);

    DrawRectangleRec(L.destListRec, Color{12, 18, 32, 220});
    DrawRectangleLinesEx(L.destListRec, 1.0f, UI_PANEL_BORDER);

    int maxScrollDest = max(0, (int)filteredDest.size() - L.visibleRows);
    int scrollDest = clamp(app->scrollDest, 0, maxScrollDest);
    app->scrollDest = scrollDest;

    if (filteredDest.empty()) {
        DrawTextF("Khong tim thay ga phu hop!", (int)L.destListRec.x + ScaleI(10.0f), (int)L.destListRec.y + ScaleI(10.0f), ScaleI(12.0f), Color{255, 150, 130, 230});
    } else {
        float rowW = L.destListRec.width - ScaleF(28.0f);
        for (int i = 0; i < L.visibleRows && (scrollDest + i) < (int)filteredDest.size(); ++i) {
            int idx = filteredDest[scrollDest + i];
            bool isSel = (app->destIndex == idx);
            Rectangle rRow = {L.destListRec.x + 2.0f, L.destListRec.y + i * L.rowH + 1.0f, rowW, (float)L.rowH - 2.0f};
            bool hov = CheckCollisionPointRec(mouse, rRow);

            Station* st = app->graph.getStation(stations[idx].id);
            bool isBlk = st ? st->isBlocked : false;

            if (isSel) {
                DrawRectangleRec(rRow, Color{45, 90, 60, 240});
                DrawRectangleLinesEx(rRow, 1.2f, UI_TEXT_GOLD);
            } else if (hov) {
                DrawRectangleRec(rRow, Color{25, 40, 65, 200});
            }

            string itemText = fitTextEllipsis(stations[idx].id + ": " + stations[idx].name, ScaleI(12.0f), rowW - ScaleF(12.0f), true);
            Color txtCol = isSel ? UI_TEXT_GOLD : (isBlk ? Color{255, 95, 95, 255} : (hov ? UI_TEXT_ACCENT : UI_TEXT_PRIMARY));
            DrawTextBold(itemText.c_str(), (int)L.destListRec.x + ScaleI(8.0f), (int)L.destListRec.y + i * L.rowH + ScaleI(6.0f), ScaleI(12.0f), txtCol);
        }
    }
    drawScrollButtons(L.destBtnUp, L.destBtnDown, mouse);

    // Thông tin lộ trình Dijkstra tính toán
    if (!app->currentPath.empty()) {
        DrawRectangleRec(L.routeBannerRec, Color{15, 50, 40, 220});
        DrawRectangleLinesEx(L.routeBannerRec, 1.0f, Color{60, 200, 130, 200});
        char distBuf[24], minBuf[24];
        snprintf(distBuf, sizeof(distBuf), "%.1f", app->currentTotalDistKm);
        snprintf(minBuf, sizeof(minBuf), "%.1f", app->currentTotalMin);
        string rInfo = "Lo trinh: " + to_string(app->currentPath.size()) + " ga | " + distBuf + " km (~" + minBuf + " ph) | " + prefix + to_string(app->selectedTrainNum);
        DrawTextBold(rInfo.c_str(), (int)L.routeBannerRec.x + ScaleI(8.0f), (int)L.routeBannerRec.y + ScaleI(6.0f), ScaleI(12.0f), Color{120, 255, 180, 255});
    } else {
        DrawRectangleRec(L.routeBannerRec, Color{60, 20, 20, 220});
        DrawRectangleLinesEx(L.routeBannerRec, 1.0f, Color{255, 70, 70, 200});
        DrawTextBold("CANH BAO: Khong co duong di (Ga bi tac nghen)!", (int)L.routeBannerRec.x + ScaleI(8.0f), (int)L.routeBannerRec.y + ScaleI(6.0f), ScaleI(13.0f), Color{255, 140, 140, 255});
    }

    // ── NÚT LƯU CHUYẾN TÀU (SAVE) ─────────────────────────────────────────────
    bool hovSave = CheckCollisionPointRec(mouse, L.btnSaveRec);
    DrawRectangleRec(L.btnSaveRec, hovSave ? Color{35, 120, 70, 255} : Color{25, 95, 55, 240});
    DrawRectangleLinesEx(L.btnSaveRec, 1.5f, Color{80, 240, 140, 255});
    const char* saveTxt = "+ LUU CHUYEN TAU NAY (ENTER)";
    Vector2 saveSz = MeasureTextBold(saveTxt, ScaleI(15.0f));
    DrawTextBold(saveTxt,
                 (int)(L.btnSaveRec.x + (L.btnSaveRec.width - saveSz.x) * 0.5f),
                 (int)(L.btnSaveRec.y + (L.btnSaveRec.height - saveSz.y) * 0.5f),
                 ScaleI(15.0f), Color{200, 255, 220, 255});

    // ── NÚT XUẤT PHÁT TẤT CẢ (RUN) ───────────────────────────────────────────
    bool hovLaunch = CheckCollisionPointRec(mouse, L.btnLaunchRec);
    DrawRectangleRec(L.btnLaunchRec, hovLaunch ? Color{180, 115, 25, 255} : Color{150, 95, 20, 240});
    DrawRectangleLinesEx(L.btnLaunchRec, 1.8f, UI_TEXT_GOLD);
    string lTxt = ">> XUAT PHAT (" + to_string(app->pendingFleet.size()) + " TAU CHO) [SPACE]";
    Vector2 lSz = MeasureTextBold(lTxt.c_str(), ScaleI(15.0f));
    DrawTextBold(lTxt.c_str(),
                 (int)(L.btnLaunchRec.x + (L.btnLaunchRec.width - lSz.x) * 0.5f),
                 (int)(L.btnLaunchRec.y + (L.btnLaunchRec.height - lSz.y) * 0.5f),
                 ScaleI(15.0f), Color{255, 245, 180, 255});
}

void UIPanel::drawRightPanel(SimulationApp* app) {
    RightPanelLayout R = computeRightLayout(app, app->screenW, app->screenH);
    drawModernPanel(R.px, R.py, R.pw, R.ph, "GIAM SAT & DIEU HANH MANG LUOI");

    const auto& stations = MapDatabase::getStations();
    Vector2 mouse = GetMousePosition();

    // ── ĐỀ MỤC 1: CHỌN GA BỊ TẮC NGHẼN / SỰ CỐ ──────────────────────────────
    DrawTextBold("1. GA BI TAC NGHEN / SU CO:", R.tx, R.blkTitleY, ScaleI(15.0f), UI_TEXT_GOLD);
    DrawTextF("Click dong de Bat/Tat su co (tranh ga):", R.tx, R.blkHintY, ScaleI(12.0f), UI_TEXT_SECONDARY);

    vector<int> filteredBlk = filterStationIndices(stations, app->searchBlocked);
    drawSearchBox(R.blkSearchRec, app->searchBlocked, "Tim ga tac nghen (ten hoac ma ga)...",
                  app->activeSearchField == SearchField::BLOCKED,
                  (int)filteredBlk.size(), (int)stations.size(), mouse);

    DrawRectangleRec(R.blkListRec, Color{12, 18, 32, 220});
    DrawRectangleLinesEx(R.blkListRec, 1.0f, UI_PANEL_BORDER);

    int maxScrollBlk = max(0, (int)filteredBlk.size() - R.blkVisibleRows);
    int scrollBlk = clamp(app->scrollBlocked, 0, maxScrollBlk);
    app->scrollBlocked = scrollBlk;

    if (filteredBlk.empty()) {
        DrawTextF("Khong tim thay ga phu hop!", (int)R.blkListRec.x + ScaleI(10.0f), (int)R.blkListRec.y + ScaleI(10.0f), ScaleI(12.0f), Color{255, 150, 130, 230});
    } else {
        for (int i = 0; i < R.blkVisibleRows && (scrollBlk + i) < (int)filteredBlk.size(); ++i) {
            int idx = filteredBlk[scrollBlk + i];
            Station* st = app->graph.getStation(stations[idx].id);
            bool blk = st ? st->isBlocked : false;

            Rectangle rRow = {R.blkListRec.x + 2.0f, R.blkListRec.y + i * R.blkRowH + 1.0f, R.blkListRec.width - ScaleF(28.0f), (float)R.blkRowH - 2.0f};
            bool hov = CheckCollisionPointRec(mouse, rRow);

            if (blk) {
                DrawRectangleRec(rRow, Color{60, 20, 20, 220});
                DrawRectangleLinesEx(rRow, 1.0f, Color{255, 60, 60, 180});
            } else if (hov) {
                DrawRectangleRec(rRow, Color{25, 40, 65, 200});
            }

            Rectangle rTgl = {(float)(R.tx + R.tw - ScaleI(138.0f)), R.blkListRec.y + i * R.blkRowH + ScaleF(3.0f), ScaleF(108.0f), ScaleF(23.0f)};

            // Cắt gọn tên ga bằng "..." để không đè lên nút trạng thái
            float labelMaxW = max(10.0f, rTgl.x - (R.blkListRec.x + ScaleF(8.0f)) - ScaleF(6.0f));
            string sLabel = fitTextEllipsis(stations[idx].id + ": " + stations[idx].name, ScaleI(12.0f), labelMaxW, true);
            DrawTextBold(sLabel.c_str(), (int)R.blkListRec.x + ScaleI(8.0f), (int)R.blkListRec.y + i * R.blkRowH + ScaleI(7.0f), ScaleI(12.0f), blk ? Color{255, 120, 120, 255} : (hov ? UI_TEXT_ACCENT : UI_TEXT_PRIMARY));

            // Nút toggle trạng thái to, rõ
            DrawRectangleRec(rTgl, blk ? Color{200, 40, 40, 245} : Color{35, 52, 78, 220});
            DrawRectangleLinesEx(rTgl, 1.2f, blk ? Color{255, 120, 120, 255} : Color{70, 105, 150, 190});
            const char* tTxt = blk ? "TAC NGHEN" : "BINH THUONG";
            Vector2 tSz = MeasureTextBold(tTxt, ScaleI(11.0f));
            DrawTextBold(tTxt,
                         (int)(rTgl.x + (rTgl.width - tSz.x) * 0.5f),
                         (int)(rTgl.y + (rTgl.height - tSz.y) * 0.5f),
                         ScaleI(11.0f), blk ? Color{255, 255, 255, 255} : UI_TEXT_SECONDARY);
        }
    }
    drawScrollButtons(R.blkBtnUp, R.blkBtnDown, mouse);

    DrawLine(R.px + ScaleI(8.0f), R.sep1Y, R.px + R.pw - ScaleI(8.0f), R.sep1Y, UI_PANEL_BORDER);

    // ── ĐỀ MỤC 2: DANH SÁCH TÀU ĐÃ SAVE KHI ADD ──────────────────────────────
    string fleetHeader = "2. DANH SACH TAU DA LUU (" + to_string(app->pendingFleet.size()) + "):";
    DrawTextBold(fleetHeader.c_str(), R.tx, R.fleetTitleY, ScaleI(15.0f), UI_TEXT_GOLD);
    if (!app->pendingFleet.empty()) {
        bool hovClr = CheckCollisionPointRec(mouse, R.fleetClearBtnRec);
        DrawRectangleRec(R.fleetClearBtnRec, hovClr ? Color{140, 38, 38, 240} : Color{55, 28, 36, 220});
        DrawRectangleLinesEx(R.fleetClearBtnRec, 1.0f, hovClr ? Color{255, 110, 110, 255} : Color{160, 70, 80, 200});
        Vector2 cSz = MeasureTextBold("Xoa het", ScaleI(11.0f));
        DrawTextBold("Xoa het",
                     (int)(R.fleetClearBtnRec.x + (R.fleetClearBtnRec.width - cSz.x) * 0.5f),
                     (int)(R.fleetClearBtnRec.y + (R.fleetClearBtnRec.height - cSz.y) * 0.5f),
                     ScaleI(11.0f), Color{255, 210, 210, 255});
    }

    DrawRectangleRec(R.fleetListRec, Color{12, 18, 32, 220});
    DrawRectangleLinesEx(R.fleetListRec, 1.0f, UI_PANEL_BORDER);

    if (app->pendingFleet.empty()) {
        DrawTextF("Chua co tau nao duoc luu.", (int)R.fleetListRec.x + ScaleI(10.0f), (int)R.fleetListRec.y + ScaleI(14.0f), ScaleI(13.0f), UI_TEXT_SECONDARY);
        DrawTextF("Chon ga & bam [LUU CHUYEN TAU] de them.", (int)R.fleetListRec.x + ScaleI(10.0f), (int)R.fleetListRec.y + ScaleI(36.0f), ScaleI(13.0f), UI_TEXT_PRIMARY);
    } else {
        int maxScrollSaved = max(0, (int)app->pendingFleet.size() - R.fleetVisibleRows);
        int scrollSaved = clamp(app->scrollSaved, 0, maxScrollSaved);
        app->scrollSaved = scrollSaved;

        for (int i = 0; i < R.fleetVisibleRows && (scrollSaved + i) < (int)app->pendingFleet.size(); ++i) {
            int idx = scrollSaved + i;
            const auto& qd = app->pendingFleet[idx];
            bool isBlockedRoute = (qd.path.size() < 2);
            Color tc = isBlockedRoute ? Color{255, 95, 95, 255}
                                      : ((qd.type == TrainType::MRT) ? Color{255, 80, 80, 255}
                                                                     : (qd.type == TrainType::LRT ? Color{255, 195, 40, 255} : Color{80, 225, 110, 255}));

            float rowY = R.fleetListRec.y + i * R.fleetRowH;
            Rectangle btnDel = {(float)(R.tx + R.tw - ScaleI(50.0f)), rowY + ScaleF(4.0f), ScaleF(22.0f), ScaleF(22.0f)};

            float textMaxW = max(10.0f, btnDel.x - (R.fleetListRec.x + ScaleF(24.0f)) - ScaleF(6.0f));
            DrawCircle((int)R.fleetListRec.x + ScaleI(12.0f), (int)rowY + ScaleI(15.0f), ScaleF(5.0f), tc);
            string rowTxt;
            if (isBlockedRoute) {
                rowTxt = qd.trainId + ": " + qd.startStation->id + "->" + qd.endStation->id + " [BI CHAN]";
            } else {
                char qdBuf[24];
                snprintf(qdBuf, sizeof(qdBuf), "%.1f", qd.totalDistanceKm);
                rowTxt = qd.trainId + ": " + qd.startStation->id + "->" + qd.endStation->id + " (" + qdBuf + "km)";
            }
            string fittedRowTxt = fitTextEllipsis(rowTxt, ScaleI(12.0f), textMaxW, true);
            DrawTextBold(fittedRowTxt.c_str(), (int)R.fleetListRec.x + ScaleI(24.0f), (int)rowY + ScaleI(7.0f), ScaleI(12.0f), tc);

            // Nút xóa riêng lẻ [x]
            bool hovDel = CheckCollisionPointRec(mouse, btnDel);
            DrawRectangleRec(btnDel, hovDel ? Color{140, 30, 30, 240} : Color{80, 25, 25, 220});
            DrawRectangleLinesEx(btnDel, 1.0f, Color{240, 70, 70, 220});
            DrawTextBold("x", (int)btnDel.x + ScaleI(6.0f), (int)btnDel.y + ScaleI(3.0f), ScaleI(12.0f), Color{255, 200, 200, 255});
        }
        drawScrollButtons(R.fleetBtnUp, R.fleetBtnDown, mouse);
    }

    DrawLine(R.px + ScaleI(8.0f), R.sep2Y, R.px + R.pw - ScaleI(8.0f), R.sep2Y, UI_PANEL_BORDER);

    // ── ĐỀ MỤC 3: BẢNG THÔNG BÁO TÀU NÀO ĐÃ ĐẾN NƠI ─────────────────────────
    string arrHeader = "3. THONG BAO TAU DA DEN NOI (" + to_string(app->arrivedFleet.size()) + "):";
    DrawTextBold(arrHeader.c_str(), R.tx, R.arrTitleY, ScaleI(15.0f), UI_TEXT_GOLD);
    if (!app->arrivedFleet.empty()) {
        bool hovClr = CheckCollisionPointRec(mouse, R.arrClearBtnRec);
        DrawRectangleRec(R.arrClearBtnRec, hovClr ? Color{140, 38, 38, 240} : Color{55, 28, 36, 220});
        DrawRectangleLinesEx(R.arrClearBtnRec, 1.0f, hovClr ? Color{255, 110, 110, 255} : Color{160, 70, 80, 200});
        Vector2 cSz = MeasureTextBold("Xoa het", ScaleI(11.0f));
        DrawTextBold("Xoa het",
                     (int)(R.arrClearBtnRec.x + (R.arrClearBtnRec.width - cSz.x) * 0.5f),
                     (int)(R.arrClearBtnRec.y + (R.arrClearBtnRec.height - cSz.y) * 0.5f),
                     ScaleI(11.0f), Color{255, 210, 210, 255});
    }

    DrawRectangleRec(R.arrListRec, Color{12, 18, 32, 220});
    DrawRectangleLinesEx(R.arrListRec, 1.0f, UI_PANEL_BORDER);

    if (app->arrivedFleet.empty()) {
        DrawTextF("Chua co tau nao hoan thanh hanh trinh.", (int)R.arrListRec.x + ScaleI(10.0f), (int)R.arrListRec.y + ScaleI(16.0f), ScaleI(13.0f), UI_TEXT_SECONDARY);
    } else {
        int maxScrollArr = max(0, (int)app->arrivedFleet.size() - R.arrVisibleRows);
        int scrollArr = clamp(app->scrollArrived, 0, maxScrollArr);
        app->scrollArrived = scrollArr;

        float rowW = R.arrListRec.width - ScaleF(28.0f);
        for (int i = 0; i < R.arrVisibleRows && (scrollArr + i) < (int)app->arrivedFleet.size(); ++i) {
            int idx = scrollArr + i;
            const auto& arr = app->arrivedFleet[idx];

            Rectangle rRow = {R.arrListRec.x + 2.0f, R.arrListRec.y + i * R.arrRowH + 1.0f, rowW, (float)R.arrRowH - 2.0f};
            DrawRectangleRec(rRow, Color{18, 55, 35, 230});
            DrawRectangleLinesEx(rRow, 1.0f, Color{60, 200, 110, 180});

            DrawTextBold("[v]", (int)R.arrListRec.x + ScaleI(8.0f), (int)R.arrListRec.y + i * R.arrRowH + ScaleI(7.0f), ScaleI(14.0f), Color{100, 255, 160, 255});
            string rawLine = arr.trainId + (arr.originId.empty() ? " -> " : (" (" + arr.originId + " -> ")) + arr.destName + (arr.originId.empty() ? "" : ")");
            string line = fitTextEllipsis(rawLine, ScaleI(12.0f), rowW - ScaleF(38.0f), true);
            DrawTextBold(line.c_str(), (int)R.arrListRec.x + ScaleI(32.0f), (int)R.arrListRec.y + i * R.arrRowH + ScaleI(7.0f), ScaleI(12.0f), Color{220, 255, 230, 255});
        }
        drawScrollButtons(R.arrBtnUp, R.arrBtnDown, mouse);
    }
}

void UIPanel::drawStatusBar(SimulationApp* app) {
    int bh = ScaleI(46.0f), by = app->screenH - bh;
    DrawRectangle(0, by, app->screenW, bh, UI_PANEL_COLOR);
    DrawLine(0, by, app->screenW, by, UI_PANEL_BORDER);
    DrawCircle(ScaleI(20.0f), by + bh / 2, ScaleF(6.0f), Color{0, 240, 160, 255});
    DrawTextBold(app->statusMsg.c_str(), ScaleI(36.0f), by + ScaleI(13.0f), ScaleI(14.0f), UI_TEXT_PRIMARY);

    string stat = "FPS: " + to_string(GetFPS()) + " | [R] Reset | [SPACE] Xuat phat | [ENTER] Luu";
    DrawTextBold(stat.c_str(), (int)(app->screenW - MeasureTextBold(stat.c_str(), ScaleI(13.0f)).x - ScaleI(20.0f)), by + ScaleI(14.0f), ScaleI(13.0f), UI_TEXT_SECONDARY);
}

bool UIPanel::handleKeyboardInput(SimulationApp* app, float dt) {
    if (app->activeSearchField == SearchField::NONE) {
        // Xả bộ đệm ký tự tồn đọng từ các phím tắt để không bị lọt vào ô tìm kiếm khi vừa click
        while (GetCharPressed() > 0) {}
        app->backspaceHoldTimer = 0.0f;
        app->backspaceRepeatTimer = 0.0f;
        return false;
    }

    string* queryPtr = nullptr;
    int* scrollPtr = nullptr;
    if (app->activeSearchField == SearchField::ORIGIN) {
        queryPtr = &app->searchOrigin;
        scrollPtr = &app->scrollOrigin;
    } else if (app->activeSearchField == SearchField::DEST) {
        queryPtr = &app->searchDest;
        scrollPtr = &app->scrollDest;
    } else if (app->activeSearchField == SearchField::BLOCKED) {
        queryPtr = &app->searchBlocked;
        scrollPtr = &app->scrollBlocked;
    }

    if (!queryPtr) return false;

    // ESC hoặc ENTER để thoát khỏi ô tìm kiếm
    if (IsKeyPressed(KEY_ESCAPE) || IsKeyPressed(KEY_ENTER) || IsKeyPressed(KEY_KP_ENTER)) {
        app->activeSearchField = SearchField::NONE;
        app->backspaceHoldTimer = 0.0f;
        app->backspaceRepeatTimer = 0.0f;
        while (GetCharPressed() > 0) {}
        return true;
    }

    // TAB để chuyển nhanh giữa 3 ô tìm kiếm
    if (IsKeyPressed(KEY_TAB)) {
        if (app->activeSearchField == SearchField::ORIGIN)       app->activeSearchField = SearchField::DEST;
        else if (app->activeSearchField == SearchField::DEST)    app->activeSearchField = SearchField::BLOCKED;
        else if (app->activeSearchField == SearchField::BLOCKED) app->activeSearchField = SearchField::ORIGIN;
        app->backspaceHoldTimer = 0.0f;
        app->backspaceRepeatTimer = 0.0f;
        while (GetCharPressed() > 0) {}
        return true;
    }

    // Ctrl + Backspace để xóa nhanh toàn bộ từ khóa
    bool ctrlDown = IsKeyDown(KEY_LEFT_CONTROL) || IsKeyDown(KEY_RIGHT_CONTROL);
    if (ctrlDown && IsKeyPressed(KEY_BACKSPACE)) {
        if (!queryPtr->empty()) {
            queryPtr->clear();
            *scrollPtr = 0;
        }
        return true;
    }

    // Nhận các ký tự gõ từ bàn phím
    int ch = GetCharPressed();
    while (ch > 0) {
        if (ch >= 32 && ch <= 126 && queryPtr->size() < 40) {
            queryPtr->push_back((char)ch);
            *scrollPtr = 0;
        }
        ch = GetCharPressed();
    }

    // Xóa ký tự bằng Backspace (hỗ trợ nhấn giữ để xóa liên tục)
    if (IsKeyPressed(KEY_BACKSPACE)) {
        if (!queryPtr->empty()) {
            queryPtr->pop_back();
            *scrollPtr = 0;
        }
        app->backspaceHoldTimer = 0.0f;
        app->backspaceRepeatTimer = 0.0f;
    } else if (IsKeyDown(KEY_BACKSPACE)) {
        app->backspaceHoldTimer += dt;
        if (app->backspaceHoldTimer >= 0.35f) {
            app->backspaceRepeatTimer += dt;
            while (app->backspaceRepeatTimer >= 0.045f) {
                app->backspaceRepeatTimer -= 0.045f;
                if (!queryPtr->empty()) {
                    queryPtr->pop_back();
                    *scrollPtr = 0;
                }
            }
        }
    } else {
        app->backspaceHoldTimer = 0.0f;
        app->backspaceRepeatTimer = 0.0f;
    }

    return true;
}

bool UIPanel::handleMouseInteraction(SimulationApp* app) {
    Vector2 m = GetMousePosition();
    float wheel = GetMouseWheelMove();
    bool leftClicked = IsMouseButtonPressed(MOUSE_LEFT_BUTTON);

    LeftPanelLayout L = computeLeftLayout(app, app->activeTrainType, app->screenH);
    RightPanelLayout R = computeRightLayout(app, app->screenW, app->screenH);

    const auto& stations = MapDatabase::getStations();

    // ── XỬ LÝ TRÊN BẢNG BÊN TRÁI ─────────────────────────────────────────────
    if (CheckCollisionPointRec(m, L.panelRec)) {
        // Kiểm tra click vào 2 ô tìm kiếm ga đầu / ga cuối trước
        if (leftClicked) {
            if (CheckCollisionPointRec(m, L.origSearchRec)) {
                if (!app->searchOrigin.empty() && CheckCollisionPointRec(m, getSearchClearBtnRec(L.origSearchRec))) {
                    app->searchOrigin.clear();
                    app->scrollOrigin = 0;
                }
                app->activeSearchField = SearchField::ORIGIN;
                while (GetCharPressed() > 0) {}
                return true;
            }
            if (CheckCollisionPointRec(m, L.destSearchRec)) {
                if (!app->searchDest.empty() && CheckCollisionPointRec(m, getSearchClearBtnRec(L.destSearchRec))) {
                    app->searchDest.clear();
                    app->scrollDest = 0;
                }
                app->activeSearchField = SearchField::DEST;
                while (GetCharPressed() > 0) {}
                return true;
            }
            // Click vào khu vực khác trên panel -> bỏ focus ô tìm kiếm
            app->activeSearchField = SearchField::NONE;
        }

        // Loại tàu
        if (leftClicked) {
            TrainType types[] = {TrainType::MRT, TrainType::LRT, TrainType::LRT_TOURIST};
            for (int i = 0; i < 3; ++i) {
                if (CheckCollisionPointRec(m, L.typeBtnRecs[i])) {
                    app->selectTrainType(types[i]);
                    return true;
                }
            }
            // Số hiệu tàu
            for (int n = 1; n <= L.maxNum; ++n) {
                if (CheckCollisionPointRec(m, L.pillRecs[n - 1])) {
                    app->selectTrainNum(n);
                    return true;
                }
            }
        }

        // Danh sách ga đầu (đã lọc)
        vector<int> filteredOrig = filterStationIndices(stations, app->searchOrigin);
        int maxScrollOrig = max(0, (int)filteredOrig.size() - L.visibleRows);

        if (wheel != 0 && CheckCollisionPointRec(m, L.origListRec)) {
            app->scrollOrigin = clamp(app->scrollOrigin - (int)wheel, 0, maxScrollOrig);
            return true;
        }

        int scrollOrig = clamp(app->scrollOrigin, 0, maxScrollOrig);
        if (leftClicked) {
            if (CheckCollisionPointRec(m, L.origBtnUp)) {
                app->scrollOrigin = max(0, scrollOrig - 1);
                return true;
            }
            if (CheckCollisionPointRec(m, L.origBtnDown)) {
                app->scrollOrigin = min(maxScrollOrig, scrollOrig + 1);
                return true;
            }
            float rowW = L.origListRec.width - ScaleF(28.0f);
            for (int i = 0; i < L.visibleRows && (scrollOrig + i) < (int)filteredOrig.size(); ++i) {
                Rectangle rRow = {L.origListRec.x + 2.0f, L.origListRec.y + i * L.rowH + 1.0f, rowW, (float)L.rowH - 2.0f};
                if (CheckCollisionPointRec(m, rRow)) {
                    app->setOriginIndex(filteredOrig[scrollOrig + i]);
                    return true;
                }
            }
        }

        // Danh sách ga cuối (đã lọc)
        vector<int> filteredDest = filterStationIndices(stations, app->searchDest);
        int maxScrollDest = max(0, (int)filteredDest.size() - L.visibleRows);

        if (wheel != 0 && CheckCollisionPointRec(m, L.destListRec)) {
            app->scrollDest = clamp(app->scrollDest - (int)wheel, 0, maxScrollDest);
            return true;
        }

        int scrollDest = clamp(app->scrollDest, 0, maxScrollDest);
        if (leftClicked) {
            if (CheckCollisionPointRec(m, L.destBtnUp)) {
                app->scrollDest = max(0, scrollDest - 1);
                return true;
            }
            if (CheckCollisionPointRec(m, L.destBtnDown)) {
                app->scrollDest = min(maxScrollDest, scrollDest + 1);
                return true;
            }
            float rowW = L.destListRec.width - ScaleF(28.0f);
            for (int i = 0; i < L.visibleRows && (scrollDest + i) < (int)filteredDest.size(); ++i) {
                Rectangle rRow = {L.destListRec.x + 2.0f, L.destListRec.y + i * L.rowH + 1.0f, rowW, (float)L.rowH - 2.0f};
                if (CheckCollisionPointRec(m, rRow)) {
                    app->setDestIndex(filteredDest[scrollDest + i]);
                    return true;
                }
            }
        }

        // Nút Save & Launch
        if (leftClicked && CheckCollisionPointRec(m, L.btnSaveRec)) {
            app->saveCurrentTrainToFleet();
            return true;
        }
        if (leftClicked && CheckCollisionPointRec(m, L.btnLaunchRec)) {
            app->launchAllQueuedTrains();
            return true;
        }

        return true;
    }

    // ── XỬ LÝ TRÊN BẢNG BÊN PHẢI ────────────────────────────────────────────
    if (CheckCollisionPointRec(m, R.panelRec)) {
        // Kiểm tra click vào ô tìm kiếm ga tắc nghẽn trước
        if (leftClicked) {
            if (CheckCollisionPointRec(m, R.blkSearchRec)) {
                if (!app->searchBlocked.empty() && CheckCollisionPointRec(m, getSearchClearBtnRec(R.blkSearchRec))) {
                    app->searchBlocked.clear();
                    app->scrollBlocked = 0;
                }
                app->activeSearchField = SearchField::BLOCKED;
                while (GetCharPressed() > 0) {}
                return true;
            }
            app->activeSearchField = SearchField::NONE;
        }

        // Danh sách ga tắc nghẽn (đã lọc)
        vector<int> filteredBlk = filterStationIndices(stations, app->searchBlocked);
        int maxScrollBlk = max(0, (int)filteredBlk.size() - R.blkVisibleRows);

        if (wheel != 0 && CheckCollisionPointRec(m, R.blkListRec)) {
            app->scrollBlocked = clamp(app->scrollBlocked - (int)wheel, 0, maxScrollBlk);
            return true;
        }

        int scrollBlk = clamp(app->scrollBlocked, 0, maxScrollBlk);
        if (leftClicked) {
            if (CheckCollisionPointRec(m, R.blkBtnUp)) {
                app->scrollBlocked = max(0, scrollBlk - 1);
                return true;
            }
            if (CheckCollisionPointRec(m, R.blkBtnDown)) {
                app->scrollBlocked = min(maxScrollBlk, scrollBlk + 1);
                return true;
            }
            for (int i = 0; i < R.blkVisibleRows && (scrollBlk + i) < (int)filteredBlk.size(); ++i) {
                int idx = filteredBlk[scrollBlk + i];
                Rectangle rRow = {R.blkListRec.x + 2.0f, R.blkListRec.y + i * R.blkRowH + 1.0f, R.blkListRec.width - ScaleF(28.0f), (float)R.blkRowH - 2.0f};
                if (CheckCollisionPointRec(m, rRow)) {
                    app->toggleBlockedStation(stations[idx].id);
                    return true;
                }
            }
        }

        // Nút xóa nhanh danh sách tàu đã lưu / đã về đích
        if (leftClicked) {
            if (!app->pendingFleet.empty() && CheckCollisionPointRec(m, R.fleetClearBtnRec)) {
                app->clearSavedFleet();
                return true;
            }
            if (!app->arrivedFleet.empty() && CheckCollisionPointRec(m, R.arrClearBtnRec)) {
                app->clearArrivedFleet();
                return true;
            }
        }

        // Danh sách tàu đã lưu
        int maxScrollSaved = max(0, (int)app->pendingFleet.size() - R.fleetVisibleRows);
        if (wheel != 0 && CheckCollisionPointRec(m, R.fleetListRec)) {
            app->scrollSaved = clamp(app->scrollSaved - (int)wheel, 0, maxScrollSaved);
            return true;
        }

        int scrollSaved = clamp(app->scrollSaved, 0, maxScrollSaved);
        if (leftClicked) {
            if (CheckCollisionPointRec(m, R.fleetBtnUp)) {
                app->scrollSaved = max(0, scrollSaved - 1);
                return true;
            }
            if (CheckCollisionPointRec(m, R.fleetBtnDown)) {
                app->scrollSaved = min(maxScrollSaved, scrollSaved + 1);
                return true;
            }
            for (int i = 0; i < R.fleetVisibleRows && (scrollSaved + i) < (int)app->pendingFleet.size(); ++i) {
                int idx = scrollSaved + i;
                float rowY = R.fleetListRec.y + i * R.fleetRowH;
                Rectangle btnDel = {(float)(R.tx + R.tw - ScaleI(50.0f)), rowY + ScaleF(4.0f), ScaleF(22.0f), ScaleF(22.0f)};
                if (CheckCollisionPointRec(m, btnDel)) {
                    app->removeSavedTrain(idx);
                    return true;
                }
            }
        }

        // Danh sách tàu đã về đích
        int maxScrollArr = max(0, (int)app->arrivedFleet.size() - R.arrVisibleRows);
        if (wheel != 0 && CheckCollisionPointRec(m, R.arrListRec)) {
            app->scrollArrived = clamp(app->scrollArrived - (int)wheel, 0, maxScrollArr);
            return true;
        }

        int scrollArr = clamp(app->scrollArrived, 0, maxScrollArr);
        if (leftClicked) {
            if (CheckCollisionPointRec(m, R.arrBtnUp)) {
                app->scrollArrived = max(0, scrollArr - 1);
                return true;
            }
            if (CheckCollisionPointRec(m, R.arrBtnDown)) {
                app->scrollArrived = min(maxScrollArr, scrollArr + 1);
                return true;
            }
        }

        return true;
    }

    return false;
}
