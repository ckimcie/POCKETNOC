#pragma once
#include <lvgl.h>
#include <set>
#include <string>
#include "app/RFMonitor.h"

namespace rfui {

// BLE advertisements tracked by the shared BleSightingStore: dwell time
// since first seen, a vendor breakdown, and a "new" badge for labels not
// present in the previous refresh. Read-only.
class BLEMonitorScreen {
public:
    BLEMonitorScreen(lv_obj_t* parent, rf::RFMonitor& monitor);
    ~BLEMonitorScreen();

    lv_obj_t* root() { return root_; }

    static const int N_VENDORS = 6;

private:
    static void refreshTimerCb(lv_timer_t* timer);
    void refresh();

    rf::RFMonitor& monitor_;
    lv_obj_t* root_;
    lv_obj_t* list_;
    lv_obj_t* clock_ = nullptr;
    lv_obj_t* banner_ = nullptr;
    lv_obj_t* statTotal_ = nullptr;
    lv_obj_t* statBest_ = nullptr;
    lv_obj_t* vendorBars_[N_VENDORS] = {nullptr};
    lv_obj_t* vendorCounts_[N_VENDORS] = {nullptr};

    std::set<std::string> previousLabels_;
    bool firstRun_ = true;

    lv_timer_t* refreshTimer_;
};

} // namespace rfui
