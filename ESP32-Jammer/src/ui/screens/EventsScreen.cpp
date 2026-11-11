#include "ui/screens/EventsScreen.h"
#include "ui/TextUtil.h"
#include "ui/Theme.h"
#include <algorithm>
#include <string>
#include <vector>

namespace rfui {

namespace {

const size_t MAX_ROWS = 40;  // keeps the LVGL object count bounded

struct Entry {
    std::string label;
    int16_t rssi;
    bool wifi;
    uint8_t channel;
};

void addRow(lv_obj_t* parent, const Entry& e) {
    lv_color_t accent = theme::signalColor(e.rssi);
    lv_obj_t* row = theme::card(parent, accent, 30);
    lv_obj_set_style_pad_ver(row, 2, 0);
    lv_obj_set_style_pad_hor(row, 6, 0);
    lv_obj_set_style_pad_column(row, 6, 0);
    lv_obj_set_flex_flow(row, LV_FLEX_FLOW_ROW);
    lv_obj_set_flex_align(row, LV_FLEX_ALIGN_START, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);

    lv_obj_t* ic = lv_label_create(row);
    lv_obj_set_style_text_font(ic, &lv_font_montserrat_16, 0);
    lv_obj_set_style_text_color(ic, e.wifi ? theme::blue() : theme::violet(), 0);
    lv_label_set_text(ic, e.wifi ? LV_SYMBOL_WIFI : LV_SYMBOL_BLUETOOTH);

    lv_obj_t* name = lv_label_create(row);
    lv_obj_set_flex_grow(name, 1);
    lv_label_set_long_mode(name, LV_LABEL_LONG_DOT);
    lv_obj_set_height(name, lv_font_get_line_height(&lv_font_montserrat_16));
    lv_obj_set_style_text_font(name, &lv_font_montserrat_16, 0);
    lv_obj_set_style_text_color(name, theme::text(), 0);
    lv_label_set_text(name, e.label.c_str());

    if (e.wifi) {
        lv_obj_t* ch = lv_label_create(row);
        lv_obj_set_style_text_font(ch, &lv_font_montserrat_12, 0);
        lv_obj_set_style_text_color(ch, theme::textDim(), 0);
        lv_label_set_text_fmt(ch, "ch %u", (unsigned)e.channel);
    }

    lv_obj_t* dbm = lv_label_create(row);
    lv_obj_set_style_text_font(dbm, &lv_font_montserrat_12, 0);
    lv_obj_set_style_text_color(dbm, accent, 0);
    lv_label_set_text_fmt(dbm, "%d", (int)e.rssi);
}

} // namespace

EventsScreen::EventsScreen(lv_obj_t* parent, rf::RFMonitor& monitor)
    : monitor_(monitor) {
    root_ = lv_obj_create(parent);
    theme::screenRoot(root_);

    theme::header(root_, LV_SYMBOL_LIST, theme::accent(), "Events", &clock_);

    // Filter tabs
    lv_obj_t* bar = lv_obj_create(root_);
    theme::plain(bar);
    lv_obj_set_size(bar, lv_pct(100), 30);
    lv_obj_set_flex_flow(bar, LV_FLEX_FLOW_ROW);
    lv_obj_set_style_pad_column(bar, 6, 0);
    static const char* names[3] = { "All", "Wi-Fi", "BLE" };
    for (int i = 0; i < 3; i++) {
        lv_obj_t* b = lv_btn_create(bar);
        lv_obj_set_flex_grow(b, 1);
        lv_obj_set_height(b, lv_pct(100));
        lv_obj_set_style_radius(b, 8, 0);
        lv_obj_set_style_shadow_width(b, 0, 0);
        lv_obj_set_style_border_width(b, 1, 0);
        lv_obj_set_style_border_color(b, theme::accent(), 0);
        lv_obj_set_style_bg_color(b, theme::surface(), 0);
        lv_obj_set_style_bg_opa(b, LV_OPA_COVER, 0);
        lv_obj_t* l = lv_label_create(b);
        lv_obj_set_style_text_font(l, &lv_font_montserrat_12, 0);
        lv_label_set_text(l, names[i]);
        lv_obj_center(l);
        lv_obj_set_user_data(b, (void*)(intptr_t)i);
        lv_obj_add_event_cb(b, &EventsScreen::filterCb, LV_EVENT_CLICKED, this);
        filterBtns_[i] = b;
    }

    list_ = lv_obj_create(root_);
    theme::plain(list_);
    lv_obj_set_width(list_, lv_pct(100));
    lv_obj_set_flex_grow(list_, 1);
    lv_obj_set_flex_flow(list_, LV_FLEX_FLOW_COLUMN);
    lv_obj_set_style_pad_row(list_, 4, 0);
    lv_obj_add_flag(list_, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_scroll_dir(list_, LV_DIR_VER);

    lv_obj_t* exportRow = lv_obj_create(root_);
    theme::plain(exportRow);
    lv_obj_set_size(exportRow, lv_pct(100), 30);
    lv_obj_set_flex_flow(exportRow, LV_FLEX_FLOW_ROW);
    lv_obj_set_style_pad_column(exportRow, 6, 0);

    lv_obj_t* exp = lv_btn_create(exportRow);
    lv_obj_set_flex_grow(exp, 1);
    lv_obj_set_height(exp, lv_pct(100));
    lv_obj_set_style_radius(exp, 8, 0);
    lv_obj_set_style_shadow_width(exp, 0, 0);
    lv_obj_set_style_border_width(exp, 1, 0);
    lv_obj_set_style_border_color(exp, theme::accent(), 0);
    lv_obj_set_style_bg_color(exp, theme::surface(), 0);
    lv_obj_set_style_bg_opa(exp, LV_OPA_COVER, 0);
    lv_obj_t* el = lv_label_create(exp);
    lv_obj_set_style_text_color(el, theme::accent(), 0);
    lv_label_set_text(el, LV_SYMBOL_UPLOAD "  Export (Serial)");
    lv_obj_center(el);
    lv_obj_add_event_cb(exp, &EventsScreen::exportCb, LV_EVENT_CLICKED, this);

    lv_obj_t* clr = lv_btn_create(exportRow);
    lv_obj_set_flex_grow(clr, 1);
    lv_obj_set_style_radius(clr, 8, 0);
    lv_obj_set_style_shadow_width(clr, 0, 0);
    lv_obj_set_style_border_width(clr, 1, 0);
    lv_obj_set_style_border_color(clr, theme::bad(), 0);
    lv_obj_set_style_bg_color(clr, theme::surface(), 0);
    lv_obj_set_style_bg_opa(clr, LV_OPA_COVER, 0);
    lv_obj_t* cl = lv_label_create(clr);
    lv_obj_set_style_text_color(cl, theme::bad(), 0);
    lv_label_set_text(cl, LV_SYMBOL_TRASH "  Clear log");
    lv_obj_center(cl);
    lv_obj_add_event_cb(clr, &EventsScreen::clearCb, LV_EVENT_CLICKED, this);

    refreshTimer_ = lv_timer_create(&EventsScreen::refreshTimerCb, 2000, this);
    refresh();
}

EventsScreen::~EventsScreen() {
    if (refreshTimer_) lv_timer_del(refreshTimer_);
}

void EventsScreen::refreshTimerCb(lv_timer_t* timer) {
    static_cast<EventsScreen*>(timer->user_data)->refresh();
}

void EventsScreen::filterCb(lv_event_t* e) {
    auto* self = static_cast<EventsScreen*>(lv_event_get_user_data(e));
    lv_obj_t* btn = lv_event_get_target(e);
    self->filter_ = (int)(intptr_t)lv_obj_get_user_data(btn);
    self->refresh();
}

void EventsScreen::exportCb(lv_event_t* e) {
    auto* self = static_cast<EventsScreen*>(lv_event_get_user_data(e));
    auto snapshot = self->monitor_.events().getSnapshot();
    Serial.println("--- BEGIN RF EVENT EXPORT ---");
    Serial.println("source,identifier,channel,rssi,timestamp_ms");
    for (const auto& obs : snapshot) {
        if (!obs.valid) continue;
        const char* src = obs.source == rf::RFSource::WIFI ? "wifi"
                         : obs.source == rf::RFSource::BLE ? "ble" : "other";
        Serial.printf("%s,%s,%u,%d,%u\n", src, sanitizeText(obs.identifier).c_str(),
                     (unsigned)obs.channel, (int)obs.rssi, (unsigned)obs.timestamp);
    }
    Serial.println("--- END RF EVENT EXPORT ---");
}

void EventsScreen::clearCb(lv_event_t* e) {
    auto* self = static_cast<EventsScreen*>(lv_event_get_user_data(e));
    self->monitor_.events().clear();
    self->refresh();
}

void EventsScreen::refresh() {
    if (lv_obj_has_flag(root_, LV_OBJ_FLAG_HIDDEN)) return;
    theme::setUptime(clock_);

    for (int i = 0; i < 3; i++) {
        bool on = (i == filter_);
        lv_obj_set_style_bg_color(filterBtns_[i], on ? theme::accent() : theme::surface(), 0);
        lv_obj_set_style_text_color(lv_obj_get_child(filterBtns_[i], 0),
                                    on ? theme::bg() : theme::text(), 0);
    }

    lv_obj_clean(list_);

    // Wi-Fi and BLE live in separate buffers, so merge them newest-first
    // by capture time.
    auto snapshot = monitor_.events().getSnapshot();
    std::stable_sort(snapshot.begin(), snapshot.end(),
        [](const rf::RFObservation& a, const rf::RFObservation& b) {
            return a.timestamp > b.timestamp;
        });
    std::vector<Entry> rows;
    for (size_t i = 0; i < snapshot.size() && rows.size() < MAX_ROWS; i++) {
        const auto& obs = snapshot[i];
        if (!obs.valid) continue;
        bool wifi = (obs.source == rf::RFSource::WIFI);
        bool ble = (obs.source == rf::RFSource::BLE);
        if (!wifi && !ble) continue;
        if (filter_ == 1 && !wifi) continue;
        if (filter_ == 2 && !ble) continue;
        rows.push_back(Entry{ sanitizeText(obs.identifier), obs.rssi, wifi, obs.channel });
    }

    if (rows.empty()) {
        lv_obj_t* empty = lv_label_create(list_);
        lv_obj_set_style_text_color(empty, theme::textDim(), 0);
        lv_label_set_text(empty, "No events yet");
        return;
    }
    for (const auto& r : rows) addRow(list_, r);
}

} // namespace rfui
