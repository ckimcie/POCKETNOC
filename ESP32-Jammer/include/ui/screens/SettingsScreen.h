#pragma once
#include <lvgl.h>
#include "app/RFMonitor.h"

namespace rfui {

// Scan-interval settings and monitoring on/off toggles (both applied live
// and saved across reboots), plus device and firmware info.
class SettingsScreen {
public:
    SettingsScreen(lv_obj_t* parent, rf::RFMonitor& monitor);
    ~SettingsScreen();

    lv_obj_t* root() { return root_; }

    // Wired from main.cpp to the actual scanner objects. isOn reports
    // whether the scanner task is currently running; toggle starts or
    // stops it.
    void setWifiControl(bool (*isOn)(void*), void (*toggle)(void*, bool), void* userData);
    void setBleControl(bool (*isOn)(void*), void (*toggle)(void*, bool), void* userData);

private:
    static void refreshTimerCb(lv_timer_t* timer);
    static void stepCb(lv_event_t* e);
    static void wifiSwitchCb(lv_event_t* e);
    static void bleSwitchCb(lv_event_t* e);
    void step(int code);
    void showValues();
    void refresh();

    rf::RFMonitor& monitor_;
    lv_obj_t* root_;
    lv_obj_t* clock_ = nullptr;
    lv_obj_t* wifiSwitch_ = nullptr;
    lv_obj_t* bleSwitch_ = nullptr;
    lv_obj_t* wifiVal_ = nullptr;
    lv_obj_t* bleVal_ = nullptr;
    lv_obj_t* heapVal_ = nullptr;
    lv_timer_t* refreshTimer_;

    bool (*isWifiOn_)(void*) = nullptr;
    void (*toggleWifi_)(void*, bool) = nullptr;
    void* wifiUserData_ = nullptr;
    bool (*isBleOn_)(void*) = nullptr;
    void (*toggleBle_)(void*, bool) = nullptr;
    void* bleUserData_ = nullptr;
};

} // namespace rfui
