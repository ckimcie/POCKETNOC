#pragma once
#include <lvgl.h>
#include <map>
#include <set>
#include <string>
#include <vector>
#include "app/RFMonitor.h"

namespace rfui {

// Recently discovered Wi-Fi networks from the shared RFEventManager snapshot,
// with a 2.4 GHz channel load graph. Tapping a network shows its recent
// signal-strength history. Read-only: no scanning happens here.
class WiFiMonitorScreen {
public:
    WiFiMonitorScreen(lv_obj_t* parent, rf::RFMonitor& monitor);
    ~WiFiMonitorScreen();

    lv_obj_t* root() { return root_; }

private:
    static void refreshTimerCb(lv_timer_t* timer);
    static void rowClickCb(lv_event_t* e);
    static void rowDeleteCb(lv_event_t* e);
    static void closeOverlayCb(lv_event_t* e);
    void refresh();
    void showHistory(const std::string& ssid, const std::vector<int16_t>& samples);

    rf::RFMonitor& monitor_;
    lv_obj_t* root_;
    lv_obj_t* list_;
    lv_obj_t* clock_ = nullptr;
    lv_obj_t* banner_ = nullptr;
    lv_obj_t* statQuiet_ = nullptr;
    lv_obj_t* statNets_ = nullptr;
    lv_obj_t* chanBars_[13] = {nullptr};
    lv_obj_t* overlay_ = nullptr;
    int filter_ = 0;
    lv_obj_t* chips_[3] = {nullptr};
    static void chipCb(lv_event_t* e);
    void paintChips();

    // Keyed by "ssid#channel"; capped per-network and in total count so
    // transient/hidden networks can't grow this without bound.
    std::map<std::string, std::vector<int16_t>> rssiHistory_;
    std::set<std::string> previousKeys_;
    bool firstRun_ = true;

    lv_timer_t* refreshTimer_;
};

} // namespace rfui
