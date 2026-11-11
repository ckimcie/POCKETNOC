#include "ui/screens/WiFiMonitorScreen.h"
#include "ui/TextUtil.h"
#include "ui/Theme.h"
#include <algorithm>
#include <cstdio>
#include <map>
#include <string>
#include <vector>

namespace rfui {

namespace {

const size_t MAX_SAMPLES = 20;
const size_t MAX_TRACKED_NETWORKS = 60;

struct Net {
    std::string ssid;
    std::string key;
    int16_t rssi;
    uint8_t channel;
    uint8_t auth;
};

const char* authName(uint8_t a) {
    switch (a) {
        case 0: return "OPEN";
        case 1: return "WEP";
        case 2: return "WPA";
        case 3: return "WPA2";
        case 4: return "WPA/2";
        case 5: return "WPA2-E";
        case 6: return "WPA3";
        case 7: return "WPA2/3";
        default: return "SECURED";
    }
}

// Row: [CHn] [name / auth] [dBm]. user_data holds a heap string (the key),
// freed on LV_EVENT_DELETE when refresh() cleans the list.
void addNetRow(lv_obj_t* parent, const Net& n, bool isNew, WiFiMonitorScreen* self,
               lv_event_cb_t clickCb, lv_event_cb_t deleteCb) {
    lv_color_t sc = theme::signalColor(n.rssi);

    lv_obj_t* row = theme::card(parent, theme::line(), 46);
    lv_obj_set_flex_flow(row, LV_FLEX_FLOW_ROW);
    lv_obj_set_flex_align(row, LV_FLEX_ALIGN_START, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);
    lv_obj_set_style_pad_column(row, 8, 0);
    lv_obj_set_style_pad_hor(row, 8, 0);
    lv_obj_set_style_pad_ver(row, 4, 0);
    lv_obj_add_flag(row, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_set_user_data(row, new std::string(n.key));
    lv_obj_add_event_cb(row, clickCb, LV_EVENT_CLICKED, self);
    lv_obj_add_event_cb(row, deleteCb, LV_EVENT_DELETE, nullptr);

    lv_obj_t* ch = lv_label_create(row);
    lv_obj_set_width(ch, 34);
    lv_obj_set_style_text_font(ch, &lv_font_montserrat_12, 0);
    lv_obj_set_style_text_color(ch, theme::textDim(), 0);
    lv_label_set_text_fmt(ch, "CH%u", (unsigned)n.channel);
    lv_obj_clear_flag(ch, LV_OBJ_FLAG_CLICKABLE);

    lv_obj_t* col = lv_obj_create(row);
    theme::plain(col);
    lv_obj_set_height(col, LV_SIZE_CONTENT);
    lv_obj_set_flex_grow(col, 1);
    lv_obj_set_flex_flow(col, LV_FLEX_FLOW_COLUMN);
    lv_obj_set_style_pad_row(col, 2, 0);
    lv_obj_clear_flag(col, LV_OBJ_FLAG_CLICKABLE);

    lv_obj_t* name = lv_label_create(col);
    lv_obj_set_width(name, lv_pct(100));
    lv_label_set_long_mode(name, LV_LABEL_LONG_DOT);
    lv_obj_set_height(name, lv_font_get_line_height(&lv_font_montserrat_16));
    lv_obj_set_style_text_font(name, &lv_font_montserrat_16, 0);
    lv_obj_set_style_text_color(name, theme::text(), 0);
    lv_label_set_text(name, sanitizeText(n.ssid).c_str());
    lv_obj_clear_flag(name, LV_OBJ_FLAG_CLICKABLE);

    lv_obj_t* sub = lv_label_create(col);
    lv_obj_set_style_text_font(sub, &lv_font_montserrat_12, 0);
    lv_label_set_text_fmt(sub, "%s%s", authName(n.auth), isNew ? "  NEW" : "");
    lv_obj_set_style_text_color(sub, (n.auth == 0 || isNew) ? theme::warn() : theme::textDim(), 0);
    lv_obj_clear_flag(sub, LV_OBJ_FLAG_CLICKABLE);

    lv_obj_t* dbm = lv_label_create(row);
    lv_obj_set_style_text_font(dbm, &lv_font_montserrat_16, 0);
    lv_obj_set_style_text_color(dbm, sc, 0);
    lv_label_set_text_fmt(dbm, "%d", (int)n.rssi);
    lv_obj_clear_flag(dbm, LV_OBJ_FLAG_CLICKABLE);
}

} // namespace

WiFiMonitorScreen::WiFiMonitorScreen(lv_obj_t* parent, rf::RFMonitor& monitor)
    : monitor_(monitor) {
    root_ = lv_obj_create(parent);
    theme::screenRoot(root_);

    theme::header(root_, LV_SYMBOL_WIFI, theme::accent(), "WIFI // --", &clock_);

    // Filter chips
    lv_obj_t* chipRow = lv_obj_create(root_);
    theme::plain(chipRow);
    lv_obj_set_size(chipRow, lv_pct(100), 28);
    lv_obj_set_flex_flow(chipRow, LV_FLEX_FLOW_ROW);
    lv_obj_set_flex_align(chipRow, LV_FLEX_ALIGN_START, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);
    lv_obj_set_style_pad_column(chipRow, 6, 0);
    static const char* chipNames[3] = { "ALL", "STRONG", "OPEN" };
    for (int i = 0; i < 3; i++) {
        lv_obj_t* b = lv_btn_create(chipRow);
        lv_obj_set_size(b, LV_SIZE_CONTENT, 26);
        lv_obj_set_style_radius(b, 0, 0);
        lv_obj_set_style_shadow_width(b, 0, 0);
        lv_obj_set_style_border_width(b, 1, 0);
        lv_obj_set_style_pad_hor(b, 10, 0);
        lv_obj_set_user_data(b, (void*)(intptr_t)i);
        lv_obj_t* l = lv_label_create(b);
        lv_obj_set_style_text_font(l, &lv_font_montserrat_12, 0);
        lv_obj_set_style_text_letter_space(l, 1, 0);
        lv_label_set_text(l, chipNames[i]);
        lv_obj_center(l);
        lv_obj_add_event_cb(b, &WiFiMonitorScreen::chipCb, LV_EVENT_CLICKED, this);
        chips_[i] = b;
    }
    paintChips();

    list_ = lv_obj_create(root_);
    theme::plain(list_);
    lv_obj_set_width(list_, lv_pct(100));
    lv_obj_set_flex_grow(list_, 1);
    lv_obj_set_flex_flow(list_, LV_FLEX_FLOW_COLUMN);
    lv_obj_set_style_pad_row(list_, 4, 0);
    lv_obj_add_flag(list_, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_scroll_dir(list_, LV_DIR_VER);

    // Channel load bars (ch 1..13)
    lv_obj_t* graph = theme::hudPanel(root_, theme::line());
    lv_obj_set_size(graph, lv_pct(100), 40);
    lv_obj_set_style_pad_all(graph, 4, 0);
    lv_obj_set_flex_flow(graph, LV_FLEX_FLOW_ROW);
    lv_obj_set_flex_align(graph, LV_FLEX_ALIGN_SPACE_EVENLY, LV_FLEX_ALIGN_END, LV_FLEX_ALIGN_END);
    for (int i = 0; i < 13; i++) {
        lv_obj_t* b = lv_obj_create(graph);
        theme::plain(b);
        lv_obj_set_size(b, 10, 4);
        lv_obj_set_style_bg_opa(b, LV_OPA_COVER, 0);
        lv_obj_set_style_bg_color(b, theme::surfaceHi(), 0);
        chanBars_[i] = b;
    }

    refreshTimer_ = lv_timer_create(&WiFiMonitorScreen::refreshTimerCb, 2000, this);
    refresh();
}

WiFiMonitorScreen::~WiFiMonitorScreen() {
    if (refreshTimer_) lv_timer_del(refreshTimer_);
}

void WiFiMonitorScreen::refreshTimerCb(lv_timer_t* timer) {
    static_cast<WiFiMonitorScreen*>(timer->user_data)->refresh();
}

void WiFiMonitorScreen::paintChips() {
    for (int i = 0; i < 3; i++) {
        bool on = (i == filter_);
        lv_obj_set_style_bg_color(chips_[i], theme::surfaceHi(), 0);
        lv_obj_set_style_bg_opa(chips_[i], on ? LV_OPA_COVER : LV_OPA_TRANSP, 0);
        lv_obj_set_style_border_color(chips_[i], on ? theme::accent() : theme::line(), 0);
        lv_obj_set_style_text_color(lv_obj_get_child(chips_[i], 0),
                                    on ? theme::accent() : theme::textDim(), 0);
    }
}

void WiFiMonitorScreen::chipCb(lv_event_t* e) {
    auto* self = static_cast<WiFiMonitorScreen*>(lv_event_get_user_data(e));
    self->filter_ = (int)(intptr_t)lv_obj_get_user_data(lv_event_get_target(e));
    self->paintChips();
    self->refresh();
}

void WiFiMonitorScreen::rowDeleteCb(lv_event_t* e) {
    lv_obj_t* row = lv_event_get_target(e);
    delete static_cast<std::string*>(lv_obj_get_user_data(row));
}

void WiFiMonitorScreen::closeOverlayCb(lv_event_t* e) {
    auto* self = static_cast<WiFiMonitorScreen*>(lv_event_get_user_data(e));
    if (self->overlay_) {
        lv_obj_del(self->overlay_);
        self->overlay_ = nullptr;
    }
}

void WiFiMonitorScreen::rowClickCb(lv_event_t* e) {
    auto* self = static_cast<WiFiMonitorScreen*>(lv_event_get_user_data(e));
    lv_obj_t* row = lv_event_get_target(e);
    auto* key = static_cast<std::string*>(lv_obj_get_user_data(row));
    if (!key) return;

    auto it = self->rssiHistory_.find(*key);
    if (it == self->rssiHistory_.end() || it->second.empty()) return;

    // row -> col (child 1) -> name label (child 0)
    lv_obj_t* col = lv_obj_get_child(row, 1);
    lv_obj_t* nameLbl = lv_obj_get_child(col, 0);
    std::string ssid = lv_label_get_text(nameLbl);

    self->showHistory(ssid, it->second);
}

void WiFiMonitorScreen::showHistory(const std::string& ssid, const std::vector<int16_t>& samples) {
    if (overlay_) { lv_obj_del(overlay_); overlay_ = nullptr; }

    overlay_ = lv_obj_create(lv_scr_act());
    lv_obj_set_size(overlay_, lv_pct(100), lv_pct(100));
    lv_obj_set_style_bg_color(overlay_, lv_color_black(), 0);
    lv_obj_set_style_bg_opa(overlay_, LV_OPA_70, 0);
    lv_obj_set_style_border_width(overlay_, 0, 0);
    lv_obj_set_style_radius(overlay_, 0, 0);
    lv_obj_set_style_pad_all(overlay_, 20, 0);
    lv_obj_clear_flag(overlay_, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_move_foreground(overlay_);

    lv_obj_t* panel = theme::hudPanel(overlay_, theme::accent());
    lv_obj_set_size(panel, lv_pct(100), LV_SIZE_CONTENT);
    lv_obj_center(panel);
    lv_obj_set_style_pad_all(panel, 10, 0);
    lv_obj_set_flex_flow(panel, LV_FLEX_FLOW_COLUMN);
    lv_obj_set_style_pad_row(panel, 6, 0);

    lv_obj_t* head = lv_obj_create(panel);
    theme::plain(head);
    lv_obj_set_size(head, lv_pct(100), 26);
    lv_obj_set_flex_flow(head, LV_FLEX_FLOW_ROW);
    lv_obj_set_flex_align(head, LV_FLEX_ALIGN_SPACE_BETWEEN, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);
    lv_obj_t* title = lv_label_create(head);
    lv_obj_set_style_text_font(title, &lv_font_montserrat_16, 0);
    lv_obj_set_style_text_color(title, theme::text(), 0);
    lv_obj_set_flex_grow(title, 1);
    lv_label_set_long_mode(title, LV_LABEL_LONG_DOT);
    lv_label_set_text(title, sanitizeText(ssid).c_str());
    lv_obj_t* closeBtn = lv_btn_create(head);
    lv_obj_set_size(closeBtn, 26, 26);
    lv_obj_set_style_radius(closeBtn, 0, 0);
    lv_obj_set_style_bg_color(closeBtn, theme::surfaceHi(), 0);
    lv_obj_t* xLbl = lv_label_create(closeBtn);
    lv_label_set_text(xLbl, LV_SYMBOL_CLOSE);
    lv_obj_center(xLbl);
    lv_obj_add_event_cb(closeBtn, &WiFiMonitorScreen::closeOverlayCb, LV_EVENT_CLICKED, this);
    lv_obj_add_event_cb(overlay_, &WiFiMonitorScreen::closeOverlayCb, LV_EVENT_CLICKED, this);
    lv_obj_add_flag(panel, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_add_event_cb(panel, [](lv_event_t* e){ lv_event_stop_bubbling(e); }, LV_EVENT_CLICKED, nullptr);

    lv_obj_t* chart = lv_chart_create(panel);
    lv_obj_set_size(chart, 200, 100);
    lv_chart_set_type(chart, LV_CHART_TYPE_LINE);
    lv_chart_set_point_count(chart, (uint16_t)samples.size());
    lv_chart_set_range(chart, LV_CHART_AXIS_PRIMARY_Y, -100, -30);
    lv_chart_set_div_line_count(chart, 3, 0);
    lv_obj_set_style_bg_color(chart, theme::surface(), 0);
    lv_obj_set_style_bg_opa(chart, LV_OPA_COVER, 0);
    lv_obj_set_style_radius(chart, 0, 0);
    lv_obj_set_style_border_width(chart, 0, 0);
    lv_obj_set_style_size(chart, 3, LV_PART_INDICATOR);
    lv_obj_set_style_line_width(chart, 2, LV_PART_ITEMS);
    lv_chart_series_t* series = lv_chart_add_series(chart, theme::signalColor((int)samples.back()),
                                                    LV_CHART_AXIS_PRIMARY_Y);
    for (size_t i = 0; i < samples.size(); i++)
        lv_chart_set_value_by_id(chart, series, (uint16_t)i, samples[i]);

    lv_obj_t* note = lv_label_create(panel);
    lv_obj_set_style_text_font(note, &lv_font_montserrat_12, 0);
    lv_obj_set_style_text_color(note, theme::textDim(), 0);
    lv_label_set_text_fmt(note, "LAST %u SCANS  -100..-30 DBM", (unsigned)samples.size());
}

void WiFiMonitorScreen::refresh() {
    if (lv_obj_has_flag(root_, LV_OBJ_FLAG_HIDDEN)) return;

    lv_obj_t* title = lv_obj_get_child(lv_obj_get_child(root_, 0), 1);

    lv_obj_clean(list_);

    auto snapshot = monitor_.events().getSnapshot();

    std::map<std::string, Net> latest;
    for (const auto& obs : snapshot) {
        if (obs.source != rf::RFSource::WIFI || !obs.valid) continue;
        std::string key = std::string(obs.identifier) + "#" + std::to_string(obs.channel);
        latest[key] = Net{obs.identifier, key, obs.rssi, obs.channel, obs.auth};
    }

    if (rssiHistory_.size() > MAX_TRACKED_NETWORKS) rssiHistory_.clear();
    for (const auto& kv : latest) {
        auto& hist = rssiHistory_[kv.first];
        hist.push_back(kv.second.rssi);
        if (hist.size() > MAX_SAMPLES) hist.erase(hist.begin());
    }

    std::vector<Net> nets;
    for (const auto& kv : latest) nets.push_back(kv.second);
    std::sort(nets.begin(), nets.end(),
              [](const Net& a, const Net& b) { return a.rssi > b.rssi; });

    if (monitor_.wifiPaused())        lv_label_set_text(title, "WIFI // PAUSED");
    else if (!monitor_.wifiOnline())  lv_label_set_text(title, "WIFI // OFFLINE");
    else                              lv_label_set_text_fmt(title, "WIFI // %u NETS", (unsigned)nets.size());

    int counts[14] = {0};
    for (const auto& n : nets)
        if (n.channel >= 1 && n.channel <= 13) counts[n.channel]++;
    for (int ch = 1; ch <= 13; ch++) {
        int c = counts[ch];
        lv_obj_t* b = chanBars_[ch - 1];
        lv_obj_set_height(b, 4 + (c > 5 ? 5 : c) * 5);
        lv_color_t col = c == 0 ? theme::surfaceHi()
                       : c <= 2 ? theme::accent()
                       : c <= 4 ? theme::warn()
                                : theme::bad();
        lv_obj_set_style_bg_color(b, col, 0);
    }

    int best = 1;
    const int pick[3] = {1, 6, 11};
    for (int i = 1; i < 3; i++)
        if (counts[pick[i]] < counts[best]) best = pick[i];
    if (nets.empty()) lv_label_set_text(clock_, "QUIET --");
    else              lv_label_set_text_fmt(clock_, "QUIET CH%d", best);

    std::set<std::string> currentKeys;
    for (const auto& n : nets) currentKeys.insert(n.key);

    int shown = 0;
    for (const auto& n : nets) {
        if (filter_ == 1 && n.rssi < -65) continue;
        if (filter_ == 2 && n.auth != 0) continue;
        bool isNew = !firstRun_ && previousKeys_.find(n.key) == previousKeys_.end();
        addNetRow(list_, n, isNew, this, &WiFiMonitorScreen::rowClickCb, &WiFiMonitorScreen::rowDeleteCb);
        shown++;
    }
    if (shown == 0) {
        lv_obj_t* empty = lv_label_create(list_);
        lv_obj_set_style_text_font(empty, &lv_font_montserrat_12, 0);
        lv_obj_set_style_text_color(empty, theme::textDim(), 0);
        lv_label_set_text(empty, nets.empty() ? "SCANNING..." : "NO MATCHES");
    }
    previousKeys_ = currentKeys;
    firstRun_ = false;
}

} // namespace rfui
