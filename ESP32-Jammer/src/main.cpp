#include <Arduino.h>
#include <esp_display_panel.hpp>
using namespace esp_panel::board;

#include "lvgl_v8_port.h"

#include "app/RFMonitor.h"
#include "connectivity/WiFiScanner.h"
#include "connectivity/BLEScanner.h"
#include "ui/Theme.h"
#include "ui/screens/RFMonitorScreen.h"
#include "ui/screens/WiFiMonitorScreen.h"
#include "ui/screens/BLEMonitorScreen.h"
#include "ui/screens/DroneMonitorScreen.h"
#include "ui/screens/SpectrumScreen.h"
#include "ui/screens/EventsScreen.h"
#include "ui/screens/SettingsScreen.h"
#include <Preferences.h>

static rf::RFMonitor rfMonitor(rf::RFConfig{});
static rf::WiFiScanner wifiScanner(rfMonitor);
static rf::BLEScanner bleScanner(rfMonitor);

// Wired to the Settings screen's switches. Only this board's own scanner
// is started or stopped here -- nothing is transmitted either way, and
// other devices' connections are never touched.
static bool wifiIsOn(void*) { return wifiScanner.running(); }
static bool bleIsOn(void*) { return bleScanner.running(); }

static void wifiToggle(void*, bool on) {
    if (on) {
        rfMonitor.setWifiPaused(false);
        wifiScanner.begin();
    } else {
        wifiScanner.stop();
        rfMonitor.setWifiPaused(true);
    }
    Preferences p;
    if (p.begin("rfmon", false)) { p.putBool("wifiOn", on); p.end(); }
}

static void bleToggle(void*, bool on) {
    if (on) {
        rfMonitor.setBlePaused(false);
        bleScanner.begin();
    } else {
        bleScanner.stop();
        rfMonitor.setBlePaused(true);
    }
    Preferences p;
    if (p.begin("rfmon", false)) { p.putBool("bleOn", on); p.end(); }
}

static rfui::RFMonitorScreen* rfOverview = nullptr;
static rfui::WiFiMonitorScreen* rfWifiScreen = nullptr;
static rfui::BLEMonitorScreen* rfBleScreen = nullptr;
static rfui::DroneMonitorScreen* rfDroneScreen = nullptr;
static rfui::SpectrumScreen* rfSpectrumScreen = nullptr;
static rfui::EventsScreen* rfEventsScreen = nullptr;
static rfui::SettingsScreen* rfSettingsScreen = nullptr;

static Board* gBoard = nullptr;

static const int SCREEN_COUNT = 7;
static const int TAB_COUNT = 5;
// screen index -> tab it belongs to (Spectrum/Log/Setup live under MORE)
static const int screenTab[SCREEN_COUNT] = {0, 1, 2, 3, 4, 4, 4};
static lv_obj_t* tabBtns[TAB_COUNT] = {nullptr};
static lv_obj_t* tabLabels[TAB_COUNT] = {nullptr};
static lv_obj_t* morePanel = nullptr;
static int curTab = 0;
static bool moreOpen = false;

static lv_obj_t* screenRootAt(int i) {
    switch (i) {
        case 0: return rfOverview->root();
        case 1: return rfWifiScreen->root();
        case 2: return rfBleScreen->root();
        case 3: return rfDroneScreen->root();
        case 4: return rfSpectrumScreen->root();
        case 5: return rfEventsScreen->root();
        default: return rfSettingsScreen->root();
    }
}

static void paintTabs() {
    for (int t = 0; t < TAB_COUNT; t++) {
        if (!tabBtns[t]) continue;
        bool on = (t == curTab) || (t == 4 && moreOpen);
        if (on) lv_obj_add_state(tabBtns[t], LV_STATE_CHECKED);
        else    lv_obj_clear_state(tabBtns[t], LV_STATE_CHECKED);
        lv_obj_set_style_text_color(tabLabels[t],
            on ? rfui::theme::accent() : rfui::theme::textDim(), 0);
    }
}

static void setMoreOpen(bool open) {
    moreOpen = open;
    if (morePanel) {
        if (open) { lv_obj_clear_flag(morePanel, LV_OBJ_FLAG_HIDDEN); lv_obj_move_foreground(morePanel); }
        else      lv_obj_add_flag(morePanel, LV_OBJ_FLAG_HIDDEN);
    }
    paintTabs();
}

static void showOnly(lv_obj_t* toShow) {
    for (int i = 0; i < SCREEN_COUNT; i++) {
        lv_obj_t* r = screenRootAt(i);
        if (r == toShow) { lv_obj_clear_flag(r, LV_OBJ_FLAG_HIDDEN); curTab = screenTab[i]; }
        else             lv_obj_add_flag(r, LV_OBJ_FLAG_HIDDEN);
    }
    setMoreOpen(false);
}

static void build_ui() {
    lv_obj_t* screen = lv_scr_act();
    lv_obj_set_style_bg_color(screen, rfui::theme::bg(), 0);
    lv_obj_set_style_bg_opa(screen, LV_OPA_COVER, 0);

    rfOverview       = new rfui::RFMonitorScreen(screen, rfMonitor);
    rfWifiScreen     = new rfui::WiFiMonitorScreen(screen, rfMonitor);
    rfBleScreen      = new rfui::BLEMonitorScreen(screen, rfMonitor);
    rfDroneScreen    = new rfui::DroneMonitorScreen(screen, rfMonitor);
    rfSpectrumScreen = new rfui::SpectrumScreen(screen, rfMonitor);
    rfEventsScreen   = new rfui::EventsScreen(screen, rfMonitor);
    rfSettingsScreen = new rfui::SettingsScreen(screen, rfMonitor);
    rfSettingsScreen->setWifiControl(&wifiIsOn, &wifiToggle, nullptr);
    rfSettingsScreen->setBleControl(&bleIsOn, &bleToggle, nullptr);

    rfOverview->setOnOpenWifi([](void*) { showOnly(rfWifiScreen->root()); }, nullptr);
    rfOverview->setOnOpenBle([](void*) { showOnly(rfBleScreen->root()); }, nullptr);
    rfOverview->setOnOpenDrone([](void*) { showOnly(rfDroneScreen->root()); }, nullptr);

    // Bottom tab bar
    const int TAB_H = 40;
    const int resV = lv_disp_get_ver_res(nullptr);
    for (lv_obj_t* r : { rfOverview->root(), rfWifiScreen->root(),
                         rfBleScreen->root(), rfDroneScreen->root(),
                         rfSpectrumScreen->root(), rfEventsScreen->root(),
                         rfSettingsScreen->root() }) {
        lv_obj_set_height(r, resV - TAB_H);
        lv_obj_align(r, LV_ALIGN_TOP_MID, 0, 0);
    }

    lv_obj_t* bar = lv_obj_create(screen);
    lv_obj_set_size(bar, lv_pct(100), TAB_H);
    lv_obj_align(bar, LV_ALIGN_BOTTOM_MID, 0, 0);
    lv_obj_set_flex_flow(bar, LV_FLEX_FLOW_ROW);
    lv_obj_set_flex_align(bar, LV_FLEX_ALIGN_START, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);
    lv_obj_set_style_radius(bar, 0, 0);
    lv_obj_set_style_bg_color(bar, rfui::theme::bg(), 0);
    lv_obj_set_style_bg_opa(bar, LV_OPA_COVER, 0);
    lv_obj_set_style_border_width(bar, 1, 0);
    lv_obj_set_style_border_side(bar, LV_BORDER_SIDE_TOP, 0);
    lv_obj_set_style_border_color(bar, rfui::theme::line(), 0);
    lv_obj_set_style_pad_all(bar, 0, 0);
    lv_obj_set_style_pad_column(bar, 0, 0);
    lv_obj_clear_flag(bar, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_scrollbar_mode(bar, LV_SCROLLBAR_MODE_OFF);

    static const char* tabNames[TAB_COUNT] = { "RADAR", "WIFI", "BLE", "DRONE", "MORE" };
    for (int i = 0; i < TAB_COUNT; i++) {
        lv_obj_t* btn = lv_btn_create(bar);
        lv_obj_set_flex_grow(btn, 1);
        lv_obj_set_height(btn, lv_pct(100));
        lv_obj_set_style_radius(btn, 0, 0);
        lv_obj_set_style_bg_opa(btn, LV_OPA_TRANSP, 0);
        lv_obj_set_style_shadow_width(btn, 0, 0);
        lv_obj_set_style_pad_all(btn, 0, 0);
        lv_obj_set_style_border_width(btn, 2, 0);
        lv_obj_set_style_border_side(btn, LV_BORDER_SIDE_TOP, 0);
        lv_obj_set_style_border_color(btn, rfui::theme::bg(), 0);
        lv_obj_set_style_border_color(btn, rfui::theme::accent(), LV_STATE_CHECKED);
        lv_obj_set_style_bg_color(btn, rfui::theme::accent(), LV_STATE_PRESSED);
        lv_obj_set_style_bg_opa(btn, LV_OPA_20, LV_STATE_PRESSED);

        lv_obj_t* lbl = rfui::theme::hudLabel(btn, tabNames[i], rfui::theme::textDim(),
                                              &lv_font_montserrat_12);
        lv_obj_set_style_text_letter_space(lbl, 0, 0);
        lv_obj_center(lbl);

        lv_obj_add_event_cb(btn, [](lv_event_t* e) {
            int idx = (int)(intptr_t)lv_event_get_user_data(e);
            if (idx == 4) setMoreOpen(lv_obj_has_flag(morePanel, LV_OBJ_FLAG_HIDDEN));
            else          showOnly(screenRootAt(idx));
        }, LV_EVENT_CLICKED, (void*)(intptr_t)i);
        tabBtns[i] = btn;
        tabLabels[i] = lbl;
    }

    // MORE menu: Spectrum / Log / Setup, popped above the tab bar
    morePanel = rfui::theme::hudPanel(screen, rfui::theme::accent());
    lv_obj_set_size(morePanel, 110, LV_SIZE_CONTENT);
    lv_obj_align(morePanel, LV_ALIGN_BOTTOM_RIGHT, 0, -TAB_H);
    lv_obj_set_flex_flow(morePanel, LV_FLEX_FLOW_COLUMN);
    lv_obj_set_style_pad_all(morePanel, 4, 0);
    lv_obj_set_style_pad_row(morePanel, 4, 0);
    static const char* moreNames[3] = { "SPECTRUM", "LOG", "SETUP" };
    for (int j = 0; j < 3; j++) {
        lv_obj_t* mb = lv_btn_create(morePanel);
        lv_obj_set_size(mb, lv_pct(100), 34);
        lv_obj_set_style_radius(mb, 0, 0);
        lv_obj_set_style_shadow_width(mb, 0, 0);
        lv_obj_set_style_bg_color(mb, rfui::theme::surfaceHi(), 0);
        lv_obj_set_style_bg_color(mb, rfui::theme::accent(), LV_STATE_PRESSED);
        lv_obj_t* ml = rfui::theme::hudLabel(mb, moreNames[j], rfui::theme::text(),
                                             &lv_font_montserrat_12);
        lv_obj_center(ml);
        lv_obj_add_event_cb(mb, [](lv_event_t* e) {
            int idx = (int)(intptr_t)lv_event_get_user_data(e);
            showOnly(screenRootAt(idx));
        }, LV_EVENT_CLICKED, (void*)(intptr_t)(4 + j));
    }
    lv_obj_add_flag(morePanel, LV_OBJ_FLAG_HIDDEN);

    lv_obj_move_foreground(bar);
    lv_obj_move_foreground(morePanel);

    showOnly(rfOverview->root());
}

void setup() {
    Serial.begin(115200);
    delay(1500);

    Serial.println("Initializing board");
    Board* board = new Board();
    board->init();
#if LVGL_PORT_AVOID_TEARING_MODE
    auto lcd = board->getLCD();
    lcd->configFrameBufferNumber(LVGL_PORT_DISP_BUFFER_NUM);
#if ESP_PANEL_DRIVERS_BUS_ENABLE_RGB && CONFIG_IDF_TARGET_ESP32S3
    auto lcd_bus = lcd->getBus();
    if (lcd_bus->getBasicAttributes().type == ESP_PANEL_BUS_TYPE_RGB) {
        static_cast<BusRGB*>(lcd_bus)->configRGB_BounceBufferSize(lcd->getFrameWidth() * 10);
    }
#endif
#endif
    assert(board->begin());
    gBoard = board;

    Serial.println("Initializing LVGL");
    lvgl_port_init(board->getLCD(), board->getTouch());

    // No WiFi.begin() / credentials here on purpose: this device never
    // joins a network. WiFiScanner puts the radio in scan-only STA mode
    // on its own, and BLE scanning needs no network at all.

    lvgl_port_lock(-1);
    build_ui();
    lvgl_port_unlock();

    rfMonitor.begin();

    // Respect a saved pause from a previous session; default is on.
    Preferences p;
    bool wifiOn = true, bleOn = true;
    if (p.begin("rfmon", true)) {
        wifiOn = p.getBool("wifiOn", true);
        bleOn = p.getBool("bleOn", true);
        p.end();
    }
    if (wifiOn) wifiScanner.begin();
    else        rfMonitor.setWifiPaused(true);
    if (bleOn) bleScanner.begin();
    else       rfMonitor.setBlePaused(true);

    Serial.println("RF Monitor ready");
}

void loop() {
    delay(1000);
}
