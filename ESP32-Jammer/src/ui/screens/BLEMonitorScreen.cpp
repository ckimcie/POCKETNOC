#include "ui/screens/BLEMonitorScreen.h"
#include "ui/TextUtil.h"
#include "ui/Theme.h"
#include <algorithm>
#include <cstdio>
#include <string>
#include <vector>

namespace rfui {

namespace {

const char* VENDOR_NAMES[BLEMonitorScreen::N_VENDORS] =
    { "Apple", "Microsoft", "Samsung", "Google", "Garmin", "Other" };

int vendorIndex(const std::string& label) {
    if (label == "Apple") return 0;
    if (label == "Microsoft") return 1;
    if (label == "Samsung") return 2;
    if (label == "Google") return 3;
    if (label == "Garmin") return 4;
    return 5;
}

// The BLE scanner already resolves known manufacturer IDs to a name
// (Apple, Microsoft, ...); anything else keeps its raw label.
std::string displayLabel(const std::string& raw) {
    if (raw == "(no name)") return "Unnamed device";
    return sanitizeText(raw);
}

std::string fmtDwell(uint32_t ms) {
    uint32_t s = ms / 1000;
    char b[24];
    if (s < 60) snprintf(b, sizeof(b), "%us", (unsigned)s);
    else        snprintf(b, sizeof(b), "%um%02us", (unsigned)(s / 60), (unsigned)(s % 60));
    return b;
}

void addRow(lv_obj_t* parent, const rf::BleSighting& s, bool isNew, uint32_t now) {
    lv_color_t accent = theme::signalColor(s.rssi);
    lv_obj_t* row = theme::card(parent, accent, 46);
    lv_obj_set_style_pad_all(row, 4, 0);
    lv_obj_set_flex_flow(row, LV_FLEX_FLOW_COLUMN);
    lv_obj_set_style_pad_row(row, 1, 0);

    lv_obj_t* top = lv_obj_create(row);
    theme::plain(top);
    lv_obj_set_size(top, lv_pct(100), 20);
    lv_obj_set_flex_flow(top, LV_FLEX_FLOW_ROW);
    lv_obj_set_flex_align(top, LV_FLEX_ALIGN_START, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);
    lv_obj_set_style_pad_column(top, 6, 0);

    if (isNew) theme::pill(top, "NEW", theme::bg(), theme::warn());

    lv_obj_t* name = lv_label_create(top);
    lv_obj_set_flex_grow(name, 1);
    lv_label_set_long_mode(name, LV_LABEL_LONG_DOT);
    lv_obj_set_height(name, lv_font_get_line_height(&lv_font_montserrat_16));
    lv_obj_set_style_text_font(name, &lv_font_montserrat_16, 0);
    lv_obj_set_style_text_color(name, theme::text(), 0);
    lv_label_set_text(name, displayLabel(s.label).c_str());

    lv_obj_t* dbm = lv_label_create(top);
    lv_obj_set_style_text_font(dbm, &lv_font_montserrat_12, 0);
    lv_obj_set_style_text_color(dbm, accent, 0);
    lv_label_set_text_fmt(dbm, "%d", (int)s.rssi);

    lv_obj_t* sub = lv_label_create(row);
    lv_obj_set_style_text_font(sub, &lv_font_montserrat_12, 0);
    lv_obj_set_style_text_color(sub, theme::textDim(), 0);
    lv_label_set_text_fmt(sub, "seen %s  " LV_SYMBOL_BULLET "  %u sightings",
                          fmtDwell(now - s.firstSeenMs).c_str(), (unsigned)s.count);
}

} // namespace

BLEMonitorScreen::BLEMonitorScreen(lv_obj_t* parent, rf::RFMonitor& monitor)
    : monitor_(monitor) {
    root_ = lv_obj_create(parent);
    theme::screenRoot(root_);

    theme::header(root_, LV_SYMBOL_BLUETOOTH, theme::violet(), "Bluetooth", &clock_);
    banner_ = theme::banner(root_, theme::good(), "Scanning for BLE...");

    list_ = lv_obj_create(root_);
    theme::plain(list_);
    lv_obj_set_width(list_, lv_pct(100));
    lv_obj_set_flex_grow(list_, 1);
    lv_obj_set_flex_flow(list_, LV_FLEX_FLOW_COLUMN);
    lv_obj_set_style_pad_row(list_, 4, 0);
    lv_obj_add_flag(list_, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_scroll_dir(list_, LV_DIR_VER);

    lv_obj_t* strip = theme::statStrip(root_, theme::violet(), 36);
    statTotal_ = theme::statCell(strip, "Tracked");
    statBest_ = theme::statCell(strip, "Strongest");

    lv_obj_t* panel = theme::neonBox(root_, theme::violet());
    lv_obj_set_size(panel, lv_pct(100), 54);
    lv_obj_set_style_pad_all(panel, 4, 0);
    lv_obj_set_flex_flow(panel, LV_FLEX_FLOW_ROW);
    lv_obj_set_flex_align(panel, LV_FLEX_ALIGN_SPACE_EVENLY, LV_FLEX_ALIGN_END, LV_FLEX_ALIGN_END);
    for (int i = 0; i < N_VENDORS; i++) {
        lv_obj_t* col = lv_obj_create(panel);
        theme::plain(col);
        lv_obj_set_size(col, 28, lv_pct(100));
        lv_obj_set_flex_flow(col, LV_FLEX_FLOW_COLUMN);
        lv_obj_set_flex_align(col, LV_FLEX_ALIGN_END, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);
        lv_obj_set_style_pad_row(col, 1, 0);

        lv_obj_t* cnt = lv_label_create(col);
        lv_obj_set_style_text_font(cnt, &lv_font_montserrat_12, 0);
        lv_obj_set_style_text_color(cnt, theme::textDim(), 0);
        lv_label_set_text(cnt, "");
        vendorCounts_[i] = cnt;

        lv_obj_t* bar = lv_obj_create(col);
        theme::plain(bar);
        lv_obj_set_size(bar, 16, 2);
        lv_obj_set_style_radius(bar, 2, 0);
        lv_obj_set_style_bg_opa(bar, LV_OPA_COVER, 0);
        lv_obj_set_style_bg_color(bar, theme::surfaceHi(), 0);
        vendorBars_[i] = bar;

        lv_obj_t* lbl = lv_label_create(col);
        lv_obj_set_style_text_font(lbl, &lv_font_montserrat_12, 0);
        lv_obj_set_style_text_color(lbl, theme::textDim(), 0);
        lv_label_set_text(lbl, VENDOR_NAMES[i]);
    }

    refreshTimer_ = lv_timer_create(&BLEMonitorScreen::refreshTimerCb, 2000, this);
    refresh();
}

BLEMonitorScreen::~BLEMonitorScreen() {
    if (refreshTimer_) lv_timer_del(refreshTimer_);
}

void BLEMonitorScreen::refreshTimerCb(lv_timer_t* timer) {
    static_cast<BLEMonitorScreen*>(timer->user_data)->refresh();
}

void BLEMonitorScreen::refresh() {
    if (lv_obj_has_flag(root_, LV_OBJ_FLAG_HIDDEN)) return;
    theme::setUptime(clock_);
    if (monitor_.blePaused())      theme::setBanner(banner_, "BLE paused", theme::textDim());
    else if (monitor_.bleOnline()) theme::setBanner(banner_, "Scanning for BLE...", theme::good());
    else                            theme::setBanner(banner_, "BLE offline", theme::bad());

    lv_obj_clean(list_);

    uint32_t now = millis();
    auto sightings = monitor_.bleSightings().snapshot(now, 60000);

    lv_label_set_text_fmt(statTotal_, "%u", (unsigned)sightings.size());

    int vcounts[N_VENDORS] = {0};
    std::set<std::string> currentLabels;
    for (const auto& s : sightings) {
        vcounts[vendorIndex(s.label)]++;
        currentLabels.insert(s.label);
    }
    int vmax = 1;
    for (int i = 0; i < N_VENDORS; i++) if (vcounts[i] > vmax) vmax = vcounts[i];
    for (int i = 0; i < N_VENDORS; i++) {
        int c = vcounts[i];
        int h = c == 0 ? 2 : 6 + (c * 30) / vmax;
        lv_obj_set_height(vendorBars_[i], h);
        lv_obj_set_style_bg_color(vendorBars_[i], c == 0 ? theme::surfaceHi() : theme::violet(), 0);
        if (c > 0) lv_label_set_text_fmt(vendorCounts_[i], "%d", c);
        else       lv_label_set_text(vendorCounts_[i], "");
    }

    if (sightings.empty()) {
        lv_label_set_text(statBest_, "--");
        lv_obj_t* empty = lv_label_create(list_);
        lv_obj_set_style_text_color(empty, theme::textDim(), 0);
        lv_label_set_text(empty, "Listening for BLE advertisers...");
        previousLabels_.clear();
        firstRun_ = true;
        return;
    }

    lv_label_set_text_fmt(statBest_, "%d dBm", (int)sightings.front().rssi);

    for (const auto& s : sightings) {
        bool isNew = !firstRun_ && previousLabels_.find(s.label) == previousLabels_.end();
        addRow(list_, s, isNew, now);
    }

    previousLabels_ = currentLabels;
    firstRun_ = false;
}

} // namespace rfui
