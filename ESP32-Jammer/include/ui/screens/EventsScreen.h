#pragma once
#include <lvgl.h>
#include "app/RFMonitor.h"

namespace rfui {

// Live log of recent observations from the shared event buffer,
// filterable by source. Read-only except for the Clear button.
class EventsScreen {
public:
    EventsScreen(lv_obj_t* parent, rf::RFMonitor& monitor);
    ~EventsScreen();

    lv_obj_t* root() { return root_; }

private:
    static void refreshTimerCb(lv_timer_t* timer);
    static void filterCb(lv_event_t* e);
    static void clearCb(lv_event_t* e);
    static void exportCb(lv_event_t* e);
    void refresh();

    rf::RFMonitor& monitor_;
    lv_obj_t* root_;
    lv_obj_t* list_;
    lv_obj_t* clock_ = nullptr;
    lv_obj_t* filterBtns_[3] = {nullptr, nullptr, nullptr};
    int filter_ = 0;  // 0 = all, 1 = Wi-Fi, 2 = BLE
    lv_timer_t* refreshTimer_;
};

} // namespace rfui
