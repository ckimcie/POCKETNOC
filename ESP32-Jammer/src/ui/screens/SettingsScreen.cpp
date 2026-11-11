#include "ui/screens/SettingsScreen.h"
#include "ui/Theme.h"
#include <Arduino.h>
#include <Preferences.h>

namespace rfui {

namespace {

const uint32_t WIFI_STEPS[] = {5000, 10000, 20000, 30000, 60000};
const uint32_t BLE_STEPS[]  = {1000, 3000, 5000, 8000, 15000};
const int N_STEPS = 5;

uint32_t stepValue(const uint32_t* steps, uint32_t cur, bool up) {
    if (up) {
        for (int i = 0; i < N_STEPS; i++) if (steps[i] > cur) return steps[i];
        return steps[N_STEPS - 1];
    }
    for (int i = N_STEPS - 1; i >= 0; i--) if (steps[i] < cur) return steps[i];
    return steps[0];
}

uint32_t nearestStep(const uint32_t* steps, uint32_t v) {
    uint32_t best = steps[0];
    uint32_t bestD = v > best ? v - best : best - v;
    for (int i = 1; i < N_STEPS; i++) {
        uint32_t d = v > steps[i] ? v - steps[i] : steps[i] - v;
        if (d < bestD) { best = steps[i]; bestD = d; }
    }
    return best;
}

lv_obj_t* infoRow(lv_obj_t* parent, const char* key, const char* value) {
    lv_obj_t* row = lv_obj_create(parent);
    theme::plain(row);
    lv_obj_set_size(row, lv_pct(100), 20);
    lv_obj_set_flex_flow(row, LV_FLEX_FLOW_ROW);
    lv_obj_set_flex_align(row, LV_FLEX_ALIGN_SPACE_BETWEEN, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);

    lv_obj_t* k = lv_label_create(row);
    lv_obj_set_style_text_font(k, &lv_font_montserrat_12, 0);
    lv_obj_set_style_text_color(k, theme::textDim(), 0);
    lv_label_set_text(k, key);

    lv_obj_t* v = lv_label_create(row);
    lv_obj_set_style_text_font(v, &lv_font_montserrat_12, 0);
    lv_label_set_text(v, value);
    return v;
}

void stepButton(lv_obj_t* parent, const char* symbol, int code, lv_event_cb_t cb, void* self) {
    lv_obj_t* b = lv_btn_create(parent);
    lv_obj_set_size(b, 30, 28);
    lv_obj_set_style_radius(b, 8, 0);
    lv_obj_set_style_shadow_width(b, 0, 0);
    lv_obj_set_style_bg_color(b, theme::surfaceHi(), 0);
    lv_obj_set_style_bg_opa(b, LV_OPA_COVER, 0);
    lv_obj_t* l = lv_label_create(b);
    lv_label_set_text(l, symbol);
    lv_obj_center(l);
    lv_obj_set_user_data(b, (void*)(intptr_t)code);
    lv_obj_add_event_cb(b, cb, LV_EVENT_CLICKED, self);
}

// "title        [-]  value  [+]"; returns the value label
lv_obj_t* addStepper(lv_obj_t* parent, const char* title, int baseCode,
                     lv_event_cb_t cb, void* self) {
    lv_obj_t* box = theme::neonBox(parent, theme::accent());
    lv_obj_set_size(box, lv_pct(100), 42);
    lv_obj_set_style_pad_all(box, 5, 0);
    lv_obj_set_flex_flow(box, LV_FLEX_FLOW_ROW);
    lv_obj_set_flex_align(box, LV_FLEX_ALIGN_SPACE_BETWEEN, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);

    lv_obj_t* t = lv_label_create(box);
    lv_obj_set_flex_grow(t, 1);
    lv_obj_set_style_text_font(t, &lv_font_montserrat_12, 0);
    lv_obj_set_style_text_color(t, theme::textDim(), 0);
    lv_label_set_text(t, title);

    stepButton(box, LV_SYMBOL_MINUS, baseCode, cb, self);
    lv_obj_t* v = lv_label_create(box);
    lv_obj_set_width(v, 48);
    lv_obj_set_style_text_font(v, &lv_font_montserrat_16, 0);
    lv_obj_set_style_text_align(v, LV_TEXT_ALIGN_CENTER, 0);
    lv_label_set_text(v, "--");
    stepButton(box, LV_SYMBOL_PLUS, baseCode + 1, cb, self);
    return v;
}

// "title                 [switch]"; returns the switch
lv_obj_t* addToggleRow(lv_obj_t* parent, const char* title, lv_color_t accent,
                       lv_event_cb_t cb, void* self) {
    lv_obj_t* box = theme::neonBox(parent, accent);
    lv_obj_set_size(box, lv_pct(100), 38);
    lv_obj_set_style_pad_all(box, 5, 0);
    lv_obj_set_flex_flow(box, LV_FLEX_FLOW_ROW);
    lv_obj_set_flex_align(box, LV_FLEX_ALIGN_SPACE_BETWEEN, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);

    lv_obj_t* t = lv_label_create(box);
    lv_obj_set_style_text_font(t, &lv_font_montserrat_12, 0);
    lv_obj_set_style_text_color(t, theme::text(), 0);
    lv_label_set_text(t, title);

    lv_obj_t* sw = lv_switch_create(box);
    lv_obj_set_style_bg_color(sw, accent, LV_PART_INDICATOR | LV_STATE_CHECKED);
    lv_obj_add_event_cb(sw, cb, LV_EVENT_VALUE_CHANGED, self);
    return sw;
}

} // namespace

SettingsScreen::SettingsScreen(lv_obj_t* parent, rf::RFMonitor& monitor)
    : monitor_(monitor) {
    root_ = lv_obj_create(parent);
    theme::screenRoot(root_);
    lv_obj_add_flag(root_, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_scroll_dir(root_, LV_DIR_VER);

    // Saved intervals override the defaults. This runs before the
    // scanners start, so they use them from their first scan. Whether
    // each scanner is enabled at all is read and applied in main.cpp,
    // before this screen exists, since it decides whether begin() is
    // even called.
    {
        Preferences p;
        if (p.begin("rfmon", false)) {
            uint32_t w = p.getUInt("wifiMs", 0);
            uint32_t b = p.getUInt("bleMs", 0);
            p.end();
            auto& cfg = monitor_.mutableConfig();
            if (w) cfg.wifiScanIntervalMs = nearestStep(WIFI_STEPS, w);
            if (b) cfg.bleScanIntervalMs = nearestStep(BLE_STEPS, b);
        }
    }

    theme::header(root_, LV_SYMBOL_SETTINGS, theme::accent(), "Settings", &clock_);

    wifiSwitch_ = addToggleRow(root_, "Wi-Fi monitoring", theme::blue(),
                              &SettingsScreen::wifiSwitchCb, this);
    wifiVal_ = addStepper(root_, "Wi-Fi scan every", 0, &SettingsScreen::stepCb, this);

    bleSwitch_ = addToggleRow(root_, "BLE monitoring", theme::violet(),
                             &SettingsScreen::bleSwitchCb, this);
    bleVal_ = addStepper(root_, "BLE scan every", 2, &SettingsScreen::stepCb, this);

    lv_obj_t* note = lv_label_create(root_);
    lv_obj_set_style_text_font(note, &lv_font_montserrat_12, 0);
    lv_obj_set_style_text_color(note, theme::textDim(), 0);
    lv_label_set_long_mode(note, LV_LABEL_LONG_WRAP);
    lv_obj_set_width(note, lv_pct(100));
    lv_label_set_text(note,
        "Turning a radio off here only stops this board from listening. "
        "It never affects connections between other devices. BLE also "
        "drives Remote ID drone detection, so turning it off pauses that too.");

    lv_obj_t* dev = theme::neonBox(root_, theme::good());
    lv_obj_set_size(dev, lv_pct(100), LV_SIZE_CONTENT);
    lv_obj_set_flex_flow(dev, LV_FLEX_FLOW_COLUMN);
    lv_obj_set_style_pad_row(dev, 2, 0);

    char buf[48];
    snprintf(buf, sizeof(buf), "%s rev %u", ESP.getChipModel(), (unsigned)ESP.getChipRevision());
    infoRow(dev, "Chip", buf);
    snprintf(buf, sizeof(buf), "%u MB", (unsigned)(ESP.getFlashChipSize() / (1024 * 1024)));
    infoRow(dev, "Flash", buf);
    infoRow(dev, "Build", __DATE__);
    heapVal_ = infoRow(dev, "Free heap", "--");
    infoRow(dev, "Mode", "Receive only");

    showValues();
    refreshTimer_ = lv_timer_create(&SettingsScreen::refreshTimerCb, 1000, this);
    refresh();
}

SettingsScreen::~SettingsScreen() {
    if (refreshTimer_) lv_timer_del(refreshTimer_);
}

void SettingsScreen::setWifiControl(bool (*isOn)(void*), void (*toggle)(void*, bool), void* userData) {
    isWifiOn_ = isOn;
    toggleWifi_ = toggle;
    wifiUserData_ = userData;
    refresh();
}

void SettingsScreen::setBleControl(bool (*isOn)(void*), void (*toggle)(void*, bool), void* userData) {
    isBleOn_ = isOn;
    toggleBle_ = toggle;
    bleUserData_ = userData;
    refresh();
}

void SettingsScreen::refreshTimerCb(lv_timer_t* timer) {
    static_cast<SettingsScreen*>(timer->user_data)->refresh();
}

void SettingsScreen::wifiSwitchCb(lv_event_t* e) {
    auto* self = static_cast<SettingsScreen*>(lv_event_get_user_data(e));
    bool on = lv_obj_has_state(self->wifiSwitch_, LV_STATE_CHECKED);
    if (self->toggleWifi_) self->toggleWifi_(self->wifiUserData_, on);
}

void SettingsScreen::bleSwitchCb(lv_event_t* e) {
    auto* self = static_cast<SettingsScreen*>(lv_event_get_user_data(e));
    bool on = lv_obj_has_state(self->bleSwitch_, LV_STATE_CHECKED);
    if (self->toggleBle_) self->toggleBle_(self->bleUserData_, on);
}

void SettingsScreen::stepCb(lv_event_t* e) {
    auto* self = static_cast<SettingsScreen*>(lv_event_get_user_data(e));
    self->step((int)(intptr_t)lv_obj_get_user_data(lv_event_get_target(e)));
}

void SettingsScreen::step(int code) {
    auto& cfg = monitor_.mutableConfig();
    Preferences p;
    bool saved = p.begin("rfmon", false);
    switch (code) {
        case 0: case 1:
            cfg.wifiScanIntervalMs = stepValue(WIFI_STEPS, (uint32_t)cfg.wifiScanIntervalMs, code == 1);
            if (saved) p.putUInt("wifiMs", (uint32_t)cfg.wifiScanIntervalMs);
            break;
        case 2: case 3:
            cfg.bleScanIntervalMs = stepValue(BLE_STEPS, (uint32_t)cfg.bleScanIntervalMs, code == 3);
            if (saved) p.putUInt("bleMs", (uint32_t)cfg.bleScanIntervalMs);
            break;
    }
    if (saved) p.end();
    showValues();
}

void SettingsScreen::showValues() {
    const auto& cfg = monitor_.config();
    lv_label_set_text_fmt(wifiVal_, "%u s", (unsigned)(cfg.wifiScanIntervalMs / 1000));
    lv_label_set_text_fmt(bleVal_, "%u s", (unsigned)(cfg.bleScanIntervalMs / 1000));
}

void SettingsScreen::refresh() {
    if (lv_obj_has_flag(root_, LV_OBJ_FLAG_HIDDEN)) return;
    theme::setUptime(clock_);
    lv_label_set_text_fmt(heapVal_, "%u KB", (unsigned)(ESP.getFreeHeap() / 1024));

    if (isWifiOn_) {
        bool on = isWifiOn_(wifiUserData_);
        if (on) lv_obj_add_state(wifiSwitch_, LV_STATE_CHECKED);
        else    lv_obj_clear_state(wifiSwitch_, LV_STATE_CHECKED);
    }
    if (isBleOn_) {
        bool on = isBleOn_(bleUserData_);
        if (on) lv_obj_add_state(bleSwitch_, LV_STATE_CHECKED);
        else    lv_obj_clear_state(bleSwitch_, LV_STATE_CHECKED);
    }
}

} // namespace rfui
