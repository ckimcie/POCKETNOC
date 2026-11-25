#pragma once
#include <lvgl.h>
#include "app/RFMonitor.h"

namespace rfui {

// 2.4 GHz channel occupancy inferred from Wi-Fi scan results. This is not
// a true RF power sweep -- the ESP32 has no SDR front end -- it only
// counts networks announcing each channel.
class SpectrumScreen {
public:
    SpectrumScreen(lv_obj_t* parent, rf::RFMonitor& monitor);
    ~SpectrumScreen();

    lv_obj_t* root() { return root_; }

private:
    static void refreshTimerCb(lv_timer_t* timer);
    void refresh();

    rf::RFMonitor& monitor_;
    lv_obj_t* root_;
    lv_obj_t* clock_ = nullptr;
    lv_obj_t* statQuiet_ = nullptr;
    lv_obj_t* statBusiest_ = nullptr;
    lv_obj_t* statNets_ = nullptr;
    lv_obj_t* chanBars_[13] = {nullptr};
    lv_obj_t* chanCounts_[13] = {nullptr};
    lv_timer_t* refreshTimer_;
};

} // namespace rfui
