#include "ui/screens/RFMonitorScreen.h"
#include "ui/Theme.h"
#include <Arduino.h>
#include <cstdio>
#include <set>
#include <string>

namespace rfui {

namespace {
const int RADAR_D = 150;
const int NBARS = 13;
theme::Radar radar;
lv_obj_t* bars[NBARS];
lv_obj_t* contactA = nullptr;
lv_obj_t* contactB = nullptr;

uint32_t hashStr(const std::string& s) {
    uint32_t h = 2166136261u;
    for (unsigned char ch : s) { h ^= ch; h *= 16777619u; }
    return h;
}
}

RFMonitorScreen::RFMonitorScreen(lv_obj_t* parent, rf::RFMonitor& monitor)
    : monitor_(monitor) {
    root_ = lv_obj_create(parent);
    theme::screenRoot(root_);
    lv_obj_set_flex_align(root_, LV_FLEX_ALIGN_START, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);
    lv_obj_add_flag(root_, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_scroll_dir(root_, LV_DIR_VER);

    lv_obj_t* clk = nullptr;
    theme::header(root_, LV_SYMBOL_HOME, theme::accent(), "SONAR // 2.4 GHZ", &clk);

    radar = theme::radarCreate(root_, RADAR_D);

    // Channel activity bars in the radar centre (ch 1..13)
    lv_obj_t* barBox = lv_obj_create(radar.root);
    theme::plain(barBox);
    lv_obj_set_size(barBox, NBARS * 5 + (NBARS - 1) * 2, 40);
    lv_obj_align(barBox, LV_ALIGN_CENTER, 0, -14);
    lv_obj_set_flex_flow(barBox, LV_FLEX_FLOW_ROW);
    lv_obj_set_flex_align(barBox, LV_FLEX_ALIGN_START, LV_FLEX_ALIGN_END, LV_FLEX_ALIGN_END);
    lv_obj_set_style_pad_column(barBox, 2, 0);
    for (int i = 0; i < NBARS; i++) {
        lv_obj_t* b = lv_obj_create(barBox);
        theme::plain(b);
        lv_obj_set_size(b, 5, 3);
        lv_obj_set_style_bg_opa(b, LV_OPA_COVER, 0);
        lv_obj_set_style_bg_color(b, theme::accent(), 0);
        bars[i] = b;
    }

    // Status text under the bars (e.g. "ONLINE 214 EVT")
    eventCountLabel_ = theme::hudLabel(radar.root, "OFFLINE", theme::bad(), &lv_font_montserrat_12);
    lv_obj_align(eventCountLabel_, LV_ALIGN_CENTER, 0, 16);

    lv_obj_t* strip = theme::statStrip(root_, theme::line(), 46);
    wifiStatusLabel_ = theme::statCell(strip, "WIFI");
    bleStatusLabel_  = theme::statCell(strip, "BLE");
    sdrStatusLabel_  = theme::statCell(strip, "DRONE");
    lastSeenLabel_   = theme::statCell(strip, "BUSIEST");

    lv_obj_t* list = lv_obj_create(root_);
    theme::plain(list);
    lv_obj_set_size(list, lv_pct(100), LV_SIZE_CONTENT);
    lv_obj_set_flex_flow(list, LV_FLEX_FLOW_COLUMN);
    lv_obj_set_style_pad_row(list, 4, 0);
    theme::hudLabel(list, "LATEST CONTACTS", theme::textDim(), &lv_font_montserrat_12);
    contactA = theme::hudLabel(list, "--", theme::text(), &lv_font_montserrat_12);
    contactB = theme::hudLabel(list, "--", theme::textDim(), &lv_font_montserrat_12);

    refreshTimer_ = lv_timer_create(&RFMonitorScreen::refreshTimerCb, 1000, this);
    refresh();
}

RFMonitorScreen::~RFMonitorScreen() {
    if (refreshTimer_) lv_timer_del(refreshTimer_);
}

void RFMonitorScreen::setOnOpenWifi(void (*cb)(void*), void* userData) {
    onOpenWifi_ = cb;
    wifiUserData_ = userData;
}

void RFMonitorScreen::setOnOpenBle(void (*cb)(void*), void* userData) {
    onOpenBle_ = cb;
    bleUserData_ = userData;
}

void RFMonitorScreen::setOnOpenDrone(void (*cb)(void*), void* userData) {
    onOpenDrone_ = cb;
    droneUserData_ = userData;
}

void RFMonitorScreen::refreshTimerCb(lv_timer_t* timer) {
    static_cast<RFMonitorScreen*>(timer->user_data)->refresh();
}

void RFMonitorScreen::refresh() {
    if (lv_obj_has_flag(root_, LV_OBJ_FLAG_HIDDEN)) return;
    // header = root_ child 0; its child 2 is the uptime label
    theme::setUptime(lv_obj_get_child(lv_obj_get_child(root_, 0), 2));

    bool wifiUp = monitor_.wifiOnline();
    bool bleUp = monitor_.bleOnline();
    bool wifiPaused = monitor_.wifiPaused();
    bool blePaused = monitor_.blePaused();

    auto snapshot = monitor_.events().getSnapshot();
    std::set<std::string> nets;
    int counts[14] = {0};
    unsigned ble = 0;
    int dotN = 0;
    std::string c0, c1;
    char line[40];

    for (const auto& obs : snapshot) {
        if (!obs.valid) continue;
        std::string id = std::string(obs.identifier);
        if (obs.source == rf::RFSource::WIFI) {
            std::string key = id + "#" + std::to_string(obs.channel);
            if (nets.insert(key).second) {
                if (obs.channel >= 1 && obs.channel <= 13) counts[obs.channel]++;
                if (dotN < theme::RADAR_DOTS)
                    theme::radarDot(radar, dotN++, hashStr(key), theme::accent());
            }
            snprintf(line, sizeof(line), "WIFI  %.14s  CH%d", id.c_str(), (int)obs.channel);
            c1 = c0; c0 = line;
        } else if (obs.source == rf::RFSource::BLE) {
            ble++;
            if (dotN < theme::RADAR_DOTS && (ble % 6) == 1)
                theme::radarDot(radar, dotN++, hashStr(id), theme::violet());
            snprintf(line, sizeof(line), "BLE   %.14s", id.c_str());
            c1 = c0; c0 = line;
        }
    }
    theme::radarHideFrom(radar, dotN);

    lv_label_set_text(contactA, c0.empty() ? "--" : c0.c_str());
    lv_label_set_text(contactB, c1.empty() ? "--" : c1.c_str());

    // channel bars
    int mx = 1;
    for (int ch = 1; ch <= 13; ch++) if (counts[ch] > mx) mx = counts[ch];
    for (int ch = 1; ch <= 13; ch++)
        lv_obj_set_height(bars[ch - 1], 3 + counts[ch] * 37 / mx);

    char buf[32];
    if (wifiPaused) {
        lv_label_set_text(wifiStatusLabel_, "PAUSED");
        lv_obj_set_style_text_color(wifiStatusLabel_, theme::textDim(), 0);
    } else {
        snprintf(buf, sizeof(buf), "%u", (unsigned)nets.size());
        lv_label_set_text(wifiStatusLabel_, buf);
        lv_obj_set_style_text_color(wifiStatusLabel_, theme::accent(), 0);
    }
    if (blePaused) {
        lv_label_set_text(bleStatusLabel_, "PAUSED");
        lv_obj_set_style_text_color(bleStatusLabel_, theme::textDim(), 0);
    } else {
        snprintf(buf, sizeof(buf), "%u", ble);
        lv_label_set_text(bleStatusLabel_, buf);
        lv_obj_set_style_text_color(bleStatusLabel_, theme::accent(), 0);
    }

    size_t drones = 0;
    if (blePaused) {
        lv_label_set_text(sdrStatusLabel_, "PAUSED");
        lv_obj_set_style_text_color(sdrStatusLabel_, theme::textDim(), 0);
    } else {
        drones = monitor_.drones().snapshot(millis(), 60000).size();
        snprintf(buf, sizeof(buf), "%u", (unsigned)drones);
        lv_label_set_text(sdrStatusLabel_, buf);
        lv_obj_set_style_text_color(sdrStatusLabel_, drones ? theme::bad() : theme::warn(), 0);
    }
    theme::radarAlert(radar, drones > 0);

    int best = 0;
    for (int ch = 1; ch <= 13; ch++) if (counts[ch] > counts[best]) best = ch;
    if (best == 0) snprintf(buf, sizeof(buf), "--");
    else           snprintf(buf, sizeof(buf), "CH%d", best);
    lv_label_set_text(lastSeenLabel_, buf);
    lv_obj_set_style_text_color(lastSeenLabel_, theme::accent(), 0);

    const char* st; lv_color_t sc;
    if (wifiPaused && blePaused)                         { st = "PAUSED";  sc = theme::textDim(); }
    else if (wifiUp && bleUp)                            { st = "ONLINE";  sc = theme::good(); }
    else if (wifiUp || bleUp || wifiPaused || blePaused) { st = "PARTIAL"; sc = theme::warn(); }
    else                                                 { st = "OFFLINE"; sc = theme::bad(); }
    char sb[40];
    snprintf(sb, sizeof(sb), "%s %u EVT", st, (unsigned)snapshot.size());
    lv_label_set_text(eventCountLabel_, sb);
    lv_obj_set_style_text_color(eventCountLabel_, sc, 0);
}

} // namespace rfui
