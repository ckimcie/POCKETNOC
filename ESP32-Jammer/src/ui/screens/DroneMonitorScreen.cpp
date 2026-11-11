#include "ui/screens/DroneMonitorScreen.h"
#include "ui/Theme.h"
#include <Arduino.h>
#include <cstdio>

namespace rfui {

namespace {

const size_t MAX_SAMPLES = 20;
const size_t MAX_TRACKED = 8;  // matches RemoteIdStore::kSlots

void sweepCb(void* o, int32_t v) {
    lv_arc_set_rotation((lv_obj_t*)o, (uint16_t)v);
}

lv_obj_t* ring(lv_obj_t* parent, int d) {
    lv_obj_t* r = lv_obj_create(parent);
    theme::plain(r);
    lv_obj_set_size(r, d, d);
    lv_obj_set_style_radius(r, LV_RADIUS_CIRCLE, 0);
    lv_obj_set_style_border_width(r, 1, 0);
    lv_obj_set_style_border_color(r, theme::surfaceHi(), 0);
    lv_obj_center(r);
    return r;
}

const char* uaTypeName(uint8_t t) {
    switch (t) {
        case 0: return "Unspecified";
        case 1: return "Plane";
        case 2: return "Multirotor";
        default: return "Aircraft";
    }
}

void addDroneRow(lv_obj_t* parent, const rf::RemoteIdDrone& d, uint32_t now,
                 DroneMonitorScreen* self, lv_event_cb_t clickCb, lv_event_cb_t deleteCb) {
    lv_color_t c = theme::signalColor(d.rssi);
    lv_obj_t* row = theme::card(parent, c, 46);
    lv_obj_set_style_pad_all(row, 4, 0);
    lv_obj_set_flex_flow(row, LV_FLEX_FLOW_COLUMN);
    lv_obj_set_style_pad_row(row, 1, 0);
    lv_obj_add_flag(row, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_set_user_data(row, new uint32_t(d.key));
    lv_obj_add_event_cb(row, clickCb, LV_EVENT_CLICKED, self);
    lv_obj_add_event_cb(row, deleteCb, LV_EVENT_DELETE, nullptr);

    lv_obj_t* top = lv_obj_create(row);
    theme::plain(top);
    lv_obj_set_size(top, lv_pct(100), 20);
    lv_obj_set_flex_flow(top, LV_FLEX_FLOW_ROW);
    lv_obj_set_flex_align(top, LV_FLEX_ALIGN_START, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);
    lv_obj_clear_flag(top, LV_OBJ_FLAG_CLICKABLE);

    lv_obj_t* id = lv_label_create(top);
    lv_obj_set_flex_grow(id, 1);
    lv_label_set_long_mode(id, LV_LABEL_LONG_DOT);
    lv_obj_set_height(id, lv_font_get_line_height(&lv_font_montserrat_16));
    lv_obj_set_style_text_font(id, &lv_font_montserrat_16, 0);
    lv_obj_set_style_text_color(id, theme::text(), 0);
    lv_label_set_text(id, d.uasId[0] ? d.uasId : "Drone (ID pending)");
    lv_obj_clear_flag(id, LV_OBJ_FLAG_CLICKABLE);

    lv_obj_t* dbm = lv_label_create(top);
    lv_obj_set_style_text_font(dbm, &lv_font_montserrat_12, 0);
    lv_obj_set_style_text_color(dbm, c, 0);
    lv_label_set_text_fmt(dbm, "%d", (int)d.rssi);
    lv_obj_clear_flag(dbm, LV_OBJ_FLAG_CLICKABLE);

    int32_t age = (int32_t)(now - d.lastSeenMs);
    if (age < 0) age = 0;
    char det[64];
    if (d.hasLocation)
        snprintf(det, sizeof(det), "%s %us  %.4f, %.4f  " LV_SYMBOL_RIGHT, uaTypeName(d.uaType),
                 (unsigned)(age / 1000), d.lat, d.lon);
    else
        snprintf(det, sizeof(det), "%s %us  no position  " LV_SYMBOL_RIGHT, uaTypeName(d.uaType),
                 (unsigned)(age / 1000));

    lv_obj_t* sub = lv_label_create(row);
    lv_obj_set_width(sub, lv_pct(100));
    lv_label_set_long_mode(sub, LV_LABEL_LONG_DOT);
    lv_obj_set_height(sub, lv_font_get_line_height(&lv_font_montserrat_12));
    lv_obj_set_style_text_font(sub, &lv_font_montserrat_12, 0);
    lv_obj_set_style_text_color(sub, theme::textDim(), 0);
    lv_label_set_text(sub, det);
    lv_obj_clear_flag(sub, LV_OBJ_FLAG_CLICKABLE);
}

} // namespace

DroneMonitorScreen::DroneMonitorScreen(lv_obj_t* parent, rf::RFMonitor& monitor)
    : monitor_(monitor) {
    root_ = lv_obj_create(parent);
    theme::screenRoot(root_);
    lv_obj_set_flex_align(root_, LV_FLEX_ALIGN_START, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);

    theme::header(root_, LV_SYMBOL_EYE_OPEN, theme::bad(), "Drone RF", nullptr);

    lv_obj_t* radar = lv_obj_create(root_);
    theme::plain(radar);
    lv_obj_set_size(radar, 80, 80);
    ring(radar, 80);
    ring(radar, 54);
    ring(radar, 27);

    sweep_ = lv_arc_create(radar);
    lv_obj_set_size(sweep_, 80, 80);
    lv_obj_center(sweep_);
    lv_obj_remove_style(sweep_, nullptr, LV_PART_KNOB);
    lv_obj_clear_flag(sweep_, LV_OBJ_FLAG_CLICKABLE);
    lv_arc_set_bg_angles(sweep_, 0, 360);
    lv_arc_set_angles(sweep_, 0, 40);
    lv_obj_set_style_arc_opa(sweep_, LV_OPA_TRANSP, LV_PART_MAIN);
    lv_obj_set_style_arc_width(sweep_, 40, LV_PART_INDICATOR);
    lv_obj_set_style_arc_color(sweep_, theme::accent(), LV_PART_INDICATOR);
    lv_obj_set_style_arc_opa(sweep_, LV_OPA_40, LV_PART_INDICATOR);
    lv_obj_set_style_arc_rounded(sweep_, false, LV_PART_INDICATOR);

    lv_anim_t a;
    lv_anim_init(&a);
    lv_anim_set_var(&a, sweep_);
    lv_anim_set_exec_cb(&a, sweepCb);
    lv_anim_set_values(&a, 0, 360);
    lv_anim_set_time(&a, 3200);
    lv_anim_set_repeat_count(&a, LV_ANIM_REPEAT_INFINITE);
    lv_anim_start(&a);

    lv_obj_t* me = lv_obj_create(radar);
    theme::plain(me);
    lv_obj_set_size(me, 6, 6);
    lv_obj_set_style_radius(me, LV_RADIUS_CIRCLE, 0);
    lv_obj_set_style_bg_color(me, theme::accent(), 0);
    lv_obj_set_style_bg_opa(me, LV_OPA_COVER, 0);
    lv_obj_center(me);

    statusLabel_ = lv_label_create(root_);
    lv_obj_set_style_text_font(statusLabel_, &lv_font_montserrat_12, 0);
    lv_obj_set_style_text_color(statusLabel_, theme::textDim(), 0);
    lv_obj_set_style_text_align(statusLabel_, LV_TEXT_ALIGN_CENTER, 0);
    lv_label_set_long_mode(statusLabel_, LV_LABEL_LONG_WRAP);
    lv_obj_set_width(statusLabel_, lv_pct(100));

    list_ = lv_obj_create(root_);
    theme::plain(list_);
    lv_obj_set_width(list_, lv_pct(100));
    lv_obj_set_flex_grow(list_, 1);
    lv_obj_set_flex_flow(list_, LV_FLEX_FLOW_COLUMN);
    lv_obj_set_style_pad_row(list_, 4, 0);
    lv_obj_add_flag(list_, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_scroll_dir(list_, LV_DIR_VER);

    refreshTimer_ = lv_timer_create(&DroneMonitorScreen::refreshTimerCb, 1000, this);
    refresh();
}

DroneMonitorScreen::~DroneMonitorScreen() {
    if (refreshTimer_) lv_timer_del(refreshTimer_);
}

void DroneMonitorScreen::refreshTimerCb(lv_timer_t* timer) {
    static_cast<DroneMonitorScreen*>(timer->user_data)->refresh();
}

void DroneMonitorScreen::rowDeleteCb(lv_event_t* e) {
    lv_obj_t* row = lv_event_get_target(e);
    delete static_cast<uint32_t*>(lv_obj_get_user_data(row));
}

void DroneMonitorScreen::closeOverlayCb(lv_event_t* e) {
    auto* self = static_cast<DroneMonitorScreen*>(lv_event_get_user_data(e));
    if (self->overlay_) { lv_obj_del(self->overlay_); self->overlay_ = nullptr; }
}

void DroneMonitorScreen::rowClickCb(lv_event_t* e) {
    auto* self = static_cast<DroneMonitorScreen*>(lv_event_get_user_data(e));
    lv_obj_t* row = lv_event_get_target(e);
    auto* key = static_cast<uint32_t*>(lv_obj_get_user_data(row));
    if (!key) return;
    auto it = self->rssiHistory_.find(*key);
    if (it == self->rssiHistory_.end() || it->second.empty()) return;

    lv_obj_t* top = lv_obj_get_child(row, 0);
    lv_obj_t* idLbl = lv_obj_get_child(top, 0);
    self->showHistory(lv_label_get_text(idLbl), it->second);
}

void DroneMonitorScreen::showHistory(const char* uasId, const std::vector<int16_t>& samples) {
    if (overlay_) { lv_obj_del(overlay_); overlay_ = nullptr; }

    overlay_ = lv_obj_create(lv_scr_act());
    lv_obj_set_size(overlay_, lv_pct(100), lv_pct(100));
    lv_obj_set_style_bg_color(overlay_, lv_color_black(), 0);
    lv_obj_set_style_bg_opa(overlay_, LV_OPA_70, 0);
    lv_obj_set_style_border_width(overlay_, 0, 0);
    lv_obj_set_style_radius(overlay_, 0, 0);
    lv_obj_clear_flag(overlay_, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_move_foreground(overlay_);
    lv_obj_add_event_cb(overlay_, &DroneMonitorScreen::closeOverlayCb, LV_EVENT_CLICKED, this);

    lv_obj_t* panel = theme::neonBox(overlay_, theme::bad());
    lv_obj_set_size(panel, lv_pct(90), LV_SIZE_CONTENT);
    lv_obj_center(panel);
    lv_obj_set_style_pad_all(panel, 10, 0);
    lv_obj_set_flex_flow(panel, LV_FLEX_FLOW_COLUMN);
    lv_obj_set_style_pad_row(panel, 6, 0);
    lv_obj_add_flag(panel, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_add_event_cb(panel, [](lv_event_t* e){ lv_event_stop_bubbling(e); }, LV_EVENT_CLICKED, nullptr);

    lv_obj_t* head = lv_obj_create(panel);
    theme::plain(head);
    lv_obj_set_size(head, lv_pct(100), 24);
    lv_obj_set_flex_flow(head, LV_FLEX_FLOW_ROW);
    lv_obj_set_flex_align(head, LV_FLEX_ALIGN_SPACE_BETWEEN, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);
    lv_obj_t* title = lv_label_create(head);
    lv_obj_set_style_text_font(title, &lv_font_montserrat_16, 0);
    lv_obj_set_flex_grow(title, 1);
    lv_label_set_text(title, uasId);
    lv_obj_t* closeBtn = lv_btn_create(head);
    lv_obj_set_size(closeBtn, 26, 26);
    lv_obj_set_style_radius(closeBtn, 6, 0);
    lv_obj_set_style_bg_color(closeBtn, theme::surfaceHi(), 0);
    lv_obj_t* xLbl = lv_label_create(closeBtn);
    lv_label_set_text(xLbl, LV_SYMBOL_CLOSE);
    lv_obj_center(xLbl);
    lv_obj_add_event_cb(closeBtn, &DroneMonitorScreen::closeOverlayCb, LV_EVENT_CLICKED, this);

    lv_obj_t* chart = lv_chart_create(panel);
    lv_obj_set_size(chart, 180, 90);
    lv_chart_set_type(chart, LV_CHART_TYPE_LINE);
    lv_chart_set_point_count(chart, (uint16_t)samples.size());
    lv_chart_set_range(chart, LV_CHART_AXIS_PRIMARY_Y, -100, -30);
    lv_chart_set_div_line_count(chart, 3, 0);
    lv_obj_set_style_bg_color(chart, theme::surface(), 0);
    lv_obj_set_style_bg_opa(chart, LV_OPA_COVER, 0);
    lv_obj_set_style_border_width(chart, 0, 0);
    lv_obj_set_style_size(chart, 3, LV_PART_INDICATOR);
    lv_obj_set_style_line_width(chart, 2, LV_PART_ITEMS);
    lv_chart_series_t* series = lv_chart_add_series(chart, theme::bad(), LV_CHART_AXIS_PRIMARY_Y);
    for (size_t i = 0; i < samples.size(); i++)
        lv_chart_set_value_by_id(chart, series, (uint16_t)i, samples[i]);

    lv_obj_t* note = lv_label_create(panel);
    lv_obj_set_style_text_font(note, &lv_font_montserrat_12, 0);
    lv_obj_set_style_text_color(note, theme::textDim(), 0);
    lv_label_set_text_fmt(note, "Last %u readings", (unsigned)samples.size());
}

void DroneMonitorScreen::refresh() {
    if (lv_obj_has_flag(root_, LV_OBJ_FLAG_HIDDEN)) return;
    uint32_t now = millis();
    auto drones = monitor_.drones().snapshot(now, 60000);

    if (rssiHistory_.size() > MAX_TRACKED * 2) rssiHistory_.clear();
    for (const auto& d : drones) {
        auto& hist = rssiHistory_[d.key];
        hist.push_back(d.rssi);
        if (hist.size() > MAX_SAMPLES) hist.erase(hist.begin());
    }

    lv_obj_set_style_arc_color(sweep_, drones.empty() ? theme::accent() : theme::bad(),
                               LV_PART_INDICATOR);
    lv_obj_clean(list_);

    if (monitor_.blePaused()) {
        lv_label_set_text(statusLabel_, "BLE paused - Remote ID detection is off.");
        return;
    }
    if (!monitor_.bleOnline()) {
        lv_label_set_text(statusLabel_, "Bluetooth offline");
        return;
    }
    if (drones.empty()) {
        lv_label_set_text(statusLabel_, "Listening for Bluetooth Remote ID.\nNone received.");
        return;
    }
    lv_label_set_text_fmt(statusLabel_, "%u drone%s broadcasting - tap for signal history",
                          (unsigned)drones.size(), drones.size() == 1 ? "" : "s");
    for (const auto& d : drones)
        addDroneRow(list_, d, now, this, &DroneMonitorScreen::rowClickCb, &DroneMonitorScreen::rowDeleteCb);
}

} // namespace rfui
