#pragma once
#include <lvgl.h>
#include <map>
#include <vector>
#include "app/RFMonitor.h"

namespace rfui {

// Drones heard broadcasting Bluetooth Remote ID. Tapping a drone shows its
// recent signal history. Nothing is drawn unless it was really received.
class DroneMonitorScreen {
public:
    DroneMonitorScreen(lv_obj_t* parent, rf::RFMonitor& monitor);
    ~DroneMonitorScreen();

    lv_obj_t* root() { return root_; }

private:
    static void refreshTimerCb(lv_timer_t* timer);
    static void rowClickCb(lv_event_t* e);
    static void rowDeleteCb(lv_event_t* e);
    static void closeOverlayCb(lv_event_t* e);
    void refresh();
    void showHistory(const char* uasId, const std::vector<int16_t>& samples);

    rf::RFMonitor& monitor_;
    lv_obj_t* root_;
    lv_obj_t* sweep_ = nullptr;
    lv_obj_t* statusLabel_ = nullptr;
    lv_obj_t* list_ = nullptr;
    lv_obj_t* overlay_ = nullptr;

    std::map<uint32_t, std::vector<int16_t>> rssiHistory_;

    lv_timer_t* refreshTimer_;
};

} // namespace rfui
