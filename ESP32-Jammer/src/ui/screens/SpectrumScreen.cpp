#include "ui/screens/SpectrumScreen.h"
#include "ui/Theme.h"
#include <cstdio>
#include <map>
#include <string>

namespace rfui {

namespace {
const int BAR_AREA_H = 140;
const int BAR_MAX_H = 100;
}

SpectrumScreen::SpectrumScreen(lv_obj_t* parent, rf::RFMonitor& monitor)
    : monitor_(monitor) {
    root_ = lv_obj_create(parent);
    theme::screenRoot(root_);
    lv_obj_add_flag(root_, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_scroll_dir(root_, LV_DIR_VER);

    theme::header(root_, LV_SYMBOL_BARS, theme::good(), "Spectrum", &clock_);

    lv_obj_t* strip = theme::statStrip(root_, theme::good(), 40);
    statNets_ = theme::statCell(strip, "Networks");
    statQuiet_ = theme::statCell(strip, "Quietest");
    statBusiest_ = theme::statCell(strip, "Busiest");

    lv_obj_t* panel = theme::neonBox(root_, theme::good());
    lv_obj_set_size(panel, lv_pct(100), BAR_AREA_H);
    lv_obj_set_style_pad_all(panel, 6, 0);
    lv_obj_set_flex_flow(panel, LV_FLEX_FLOW_ROW);
    lv_obj_set_flex_align(panel, LV_FLEX_ALIGN_SPACE_EVENLY, LV_FLEX_ALIGN_END, LV_FLEX_ALIGN_END);

    for (int i = 0; i < 13; i++) {
        lv_obj_t* col = lv_obj_create(panel);
        theme::plain(col);
        lv_obj_set_size(col, 14, lv_pct(100));
        lv_obj_set_flex_flow(col, LV_FLEX_FLOW_COLUMN);
        lv_obj_set_flex_align(col, LV_FLEX_ALIGN_END, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);
        lv_obj_set_style_pad_row(col, 2, 0);

        lv_obj_t* cnt = lv_label_create(col);
        lv_obj_set_style_text_font(cnt, &lv_font_montserrat_12, 0);
        lv_obj_set_style_text_color(cnt, theme::textDim(), 0);
        lv_label_set_text(cnt, "");
        chanCounts_[i] = cnt;

        lv_obj_t* bar = lv_obj_create(col);
        theme::plain(bar);
        lv_obj_set_size(bar, 12, 2);
        lv_obj_set_style_radius(bar, 2, 0);
        lv_obj_set_style_bg_opa(bar, LV_OPA_COVER, 0);
        lv_obj_set_style_bg_color(bar, theme::surfaceHi(), 0);
        chanBars_[i] = bar;

        lv_obj_t* num = lv_label_create(col);
        lv_obj_set_style_text_font(num, &lv_font_montserrat_12, 0);
        lv_obj_set_style_text_color(num, theme::textDim(), 0);
        lv_label_set_text_fmt(num, "%d", i + 1);
    }

    lv_obj_t* note = lv_label_create(root_);
    lv_obj_set_style_text_font(note, &lv_font_montserrat_12, 0);
    lv_obj_set_style_text_color(note, theme::textDim(), 0);
    lv_label_set_long_mode(note, LV_LABEL_LONG_WRAP);
    lv_obj_set_width(note, lv_pct(100));
    lv_label_set_text(note,
        "Channel load from Wi-Fi scan results, not a live RF power sweep. "
        "Channels 1, 6 and 11 don't overlap.");

    refreshTimer_ = lv_timer_create(&SpectrumScreen::refreshTimerCb, 2000, this);
    refresh();
}

SpectrumScreen::~SpectrumScreen() {
    if (refreshTimer_) lv_timer_del(refreshTimer_);
}

void SpectrumScreen::refreshTimerCb(lv_timer_t* timer) {
    static_cast<SpectrumScreen*>(timer->user_data)->refresh();
}

void SpectrumScreen::refresh() {
    if (lv_obj_has_flag(root_, LV_OBJ_FLAG_HIDDEN)) return;
    theme::setUptime(clock_);

    auto snapshot = monitor_.events().getSnapshot();
    std::map<std::string, uint8_t> latest;  // "ssid#channel" -> channel, dedup
    for (const auto& obs : snapshot) {
        if (obs.source != rf::RFSource::WIFI || !obs.valid) continue;
        std::string key = std::string(obs.identifier) + "#" + std::to_string(obs.channel);
        latest[key] = obs.channel;
    }

    int counts[14] = {0};
    for (const auto& kv : latest)
        if (kv.second >= 1 && kv.second <= 13) counts[kv.second]++;

    lv_label_set_text_fmt(statNets_, "%u", (unsigned)latest.size());

    if (latest.empty()) {
        lv_label_set_text(statQuiet_, "--");
        lv_label_set_text(statBusiest_, "--");
        for (int i = 0; i < 13; i++) {
            lv_obj_set_height(chanBars_[i], 2);
            lv_obj_set_style_bg_color(chanBars_[i], theme::surfaceHi(), 0);
            lv_label_set_text(chanCounts_[i], "");
        }
        return;
    }

    int busiest = 1;
    for (int ch = 2; ch <= 13; ch++) if (counts[ch] > counts[busiest]) busiest = ch;
    int quiet = 1;
    const int pick[3] = {1, 6, 11};
    for (int i = 1; i < 3; i++) if (counts[pick[i]] < counts[quiet]) quiet = pick[i];

    lv_label_set_text_fmt(statQuiet_, "ch %d", quiet);
    lv_label_set_text_fmt(statBusiest_, "ch %d", busiest);

    for (int ch = 1; ch <= 13; ch++) {
        int c = counts[ch];
        int h = c == 0 ? 2 : 10 + (c > 9 ? 9 : c) * ((BAR_MAX_H - 10) / 9);
        lv_obj_set_height(chanBars_[ch - 1], h);
        lv_color_t col = c == 0 ? theme::surfaceHi()
                       : c == 1 ? theme::good()
                       : c <= 3 ? theme::warn()
                                : theme::bad();
        lv_obj_set_style_bg_color(chanBars_[ch - 1], col, 0);
        if (c > 0) lv_label_set_text_fmt(chanCounts_[ch - 1], "%d", c);
        else       lv_label_set_text(chanCounts_[ch - 1], "");
    }
}

} // namespace rfui
