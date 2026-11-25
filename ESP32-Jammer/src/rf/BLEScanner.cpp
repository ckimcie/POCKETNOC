#include "connectivity/BLEScanner.h"
#include <NimBLEDevice.h>
#include <cstring>
#include <cstdio>

namespace rf {

namespace {

// Called for every advertisement. Picks out Remote ID frames (service data,
// UUID 0xFFFA). The address is used only as an in-RAM hash to link one
// drone's messages; it is never shown, logged or stored.
class RidCallbacks : public NimBLEAdvertisedDeviceCallbacks {
public:
    explicit RidCallbacks(RFMonitor& m) : mon_(m) {}
    void onResult(NimBLEAdvertisedDevice* dev) override {
        uint8_t n = dev->getServiceDataCount();
        for (uint8_t j = 0; j < n; j++) {
            if (!dev->getServiceDataUUID(j).equals(NimBLEUUID((uint16_t)0xFFFA))) continue;
            std::string sd = dev->getServiceData(j);
            NimBLEAddress addr = dev->getAddress();
            const uint8_t* a = addr.getNative();
            uint32_t key = 2166136261u;
            for (int k = 0; k < 6; k++) key = (key ^ a[k]) * 16777619u;
            mon_.drones().ingestBle(key, (const uint8_t*)sd.data(), sd.size(),
                                    dev->getRSSI(), millis());
        }
    }
private:
    RFMonitor& mon_;
};

} // namespace

BLEScanner::BLEScanner(RFMonitor& monitor) : monitor_(monitor) {}

void BLEScanner::begin() {
    if (taskHandle_ != nullptr) return;

    NimBLEDevice::init("");
    NimBLEScan* scan = NimBLEDevice::getScan();
    scan->setActiveScan(false);   // passive: listen only, never scan-request
    scan->setAdvertisedDeviceCallbacks(new RidCallbacks(monitor_), true);
    scan->setDuplicateFilter(false);  // a drone alternates message types
    scan->setInterval(100);
    scan->setWindow(80);

    running_ = true;
    xTaskCreatePinnedToCore(
        &BLEScanner::taskFn, "ble_scan_task",
        4096, this, 1, &taskHandle_, 0);
}

void BLEScanner::stop() {
    running_ = false;
    monitor_.setBleOnline(false);
    if (taskHandle_ != nullptr) {
        vTaskDelete(taskHandle_);
        taskHandle_ = nullptr;
    }
}

void BLEScanner::taskFn(void* arg) {
    static_cast<BLEScanner*>(arg)->scanLoop();
}

void BLEScanner::scanLoop() {
    monitor_.setBleOnline(true);

    while (running_) {
        runOneScan();
        vTaskDelay(pdMS_TO_TICKS(monitor_.config().bleScanIntervalMs));
    }

    vTaskDelete(nullptr);
}

void BLEScanner::runOneScan() {
    NimBLEScan* scan = NimBLEDevice::getScan();
    // duration is in seconds on this NimBLE-Arduino version (classic-BLE
    // convention) — if real scan time looks wrong, check this unit first.
    NimBLEScanResults results = scan->start(3, false);

    uint32_t now = millis();
    int count = results.getCount();
    Serial.printf("[ble] scan done, %d results, free heap %u\n", count, (unsigned)ESP.getFreeHeap());
    for (int i = 0; i < count; i++) {
        NimBLEAdvertisedDevice dev = results.getDevice(i);

        RFObservation obs;
        obs.source = RFSource::BLE;
        obs.eventClass = RFEventClass::DEVICE_DISCOVERED;
        obs.rssi = dev.getRSSI();
        obs.timestamp = now;

        // Record the advertised name only, never the MAC — keeps this
        // from becoming a per-device tracking log.
        std::string name;
        if (dev.haveName()) {
            name = dev.getName();
        } else if (dev.haveManufacturerData() && dev.getManufacturerData().size() >= 2) {
            std::string md = dev.getManufacturerData();
            uint16_t id = (uint8_t)md[0] | ((uint8_t)md[1] << 8);
            char b[16];
            snprintf(b, sizeof(b), "mfr 0x%04X", id);
            name = b;
        } else {
            name = "(no name)";
        }
        strncpy(obs.identifier, name.c_str(), sizeof(obs.identifier) - 1);
        obs.identifier[sizeof(obs.identifier) - 1] = '\0';

        obs.valid = true;
        monitor_.events().record(obs);
        monitor_.bleSightings().touch(obs.identifier, obs.rssi, now);
    }
    monitor_.noteObservation(now);

    scan->clearResults();
}

} // namespace rf
