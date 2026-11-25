#include "connectivity/WiFiScanner.h"
#include <WiFi.h>
#include <cstring>

namespace rf {

WiFiScanner::WiFiScanner(RFMonitor& monitor) : monitor_(monitor) {}

void WiFiScanner::begin() {
    if (taskHandle_ != nullptr) return;
    running_ = true;
    xTaskCreatePinnedToCore(
        &WiFiScanner::taskFn, "wifi_scan_task",
        4096, this, 1, &taskHandle_, 0);
}

void WiFiScanner::stop() {
    running_ = false;
    monitor_.setWifiOnline(false);
    if (taskHandle_ != nullptr) {
        vTaskDelete(taskHandle_);
        taskHandle_ = nullptr;
    }
}

void WiFiScanner::taskFn(void* arg) {
    static_cast<WiFiScanner*>(arg)->scanLoop();
}

void WiFiScanner::scanLoop() {
    // Scan mode only — never WiFi.begin()/connect from here.
    WiFi.mode(WIFI_STA);
    monitor_.setWifiOnline(true);

    while (running_) {
        runOneScan();
        vTaskDelay(pdMS_TO_TICKS(monitor_.config().wifiScanIntervalMs));
    }

    vTaskDelete(nullptr);
}

void WiFiScanner::runOneScan() {
    int count = WiFi.scanNetworks(/*async=*/false, /*show_hidden=*/true);
    if (count < 0) {
        monitor_.setWifiOnline(false);
        return;
    }
    monitor_.setWifiOnline(true);

    uint32_t now = millis();
    for (int i = 0; i < count; i++) {
        RFObservation obs;
        obs.source = RFSource::WIFI;
        obs.eventClass = RFEventClass::DEVICE_DISCOVERED;
        obs.rssi = WiFi.RSSI(i);
        obs.channel = (uint8_t)WiFi.channel(i);
        obs.auth = (uint8_t)WiFi.encryptionType(i);
        obs.timestamp = now;

        String ssid = WiFi.SSID(i);
        if (ssid.length() == 0) ssid = "(hidden)";
        strncpy(obs.identifier, ssid.c_str(), sizeof(obs.identifier) - 1);
        obs.identifier[sizeof(obs.identifier) - 1] = '\0';

        obs.valid = true;
        monitor_.events().record(obs);
    }
    monitor_.noteObservation(now);

    WiFi.scanDelete();
}

} // namespace rf
