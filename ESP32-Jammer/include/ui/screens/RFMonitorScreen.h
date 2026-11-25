#pragma once
#include <lvgl.h>
#include "app/RFMonitor.h"

namespace rfui {

// Overview screen: Wi-Fi / BLE / SDR status tiles, last-observation
// time, total event count, and buttons into the detail screens.
// Only reads monitor_.events().getSnapshot() on a timer — never touches
// radios directly, so this stays safe to call from the LVGL task.
class RFMonitorScreen {
public:
    RFMonitorScreen(lv_obj_t* parent, rf::RFMonitor& monitor);
    ~RFMonitorScreen();

    lv_obj_t* root() { return root_; }

    // Wire these to navigate into the detail screens from your screen manager.
    void setOnOpenWifi(void (*cb)(void*), void* userData);
    void setOnOpenBle(void (*cb)(void*), void* userData);
    void setOnOpenDrone(void (*cb)(void*), void* userData);

private:
    static void refreshTimerCb(lv_timer_t* timer);
    void refresh();

    rf::RFMonitor& monitor_;
    lv_obj_t* root_;
    lv_obj_t* wifiStatusLabel_;
    lv_obj_t* bleStatusLabel_;
    lv_obj_t* sdrStatusLabel_;
    lv_obj_t* lastSeenLabel_;
    lv_obj_t* eventCountLabel_;
    lv_timer_t* refreshTimer_;

    void (*onOpenWifi_)(void*) = nullptr;
    void (*onOpenBle_)(void*) = nullptr;
    void (*onOpenDrone_)(void*) = nullptr;
    void* wifiUserData_ = nullptr;
    void* bleUserData_ = nullptr;
    void* droneUserData_ = nullptr;
};

} // namespace rfui
