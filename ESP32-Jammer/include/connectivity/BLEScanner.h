#pragma once
#include <freertos/FreeRTOS.h>
#include <freertos/task.h>
#include "app/RFMonitor.h"

namespace rf {

// Passive BLE advertisement discovery (requires h2zero/NimBLE-Arduino).
// Scanning is configured in passive mode: the radio only listens for
// advertising packets already being broadcast and never sends scan
// request packets or attempts to connect to anything.
//
// Privacy note: device MAC addresses are not stored. Only the
// advertised local name (if any) and RSSI are recorded, so this
// doesn't build a persistent per-device tracking log.
class BLEScanner {
public:
    explicit BLEScanner(RFMonitor& monitor);

    void begin();
    void stop();
    bool running() const { return taskHandle_ != nullptr; }

private:
    static void taskFn(void* arg);
    void scanLoop();
    void runOneScan();

    RFMonitor& monitor_;
    TaskHandle_t taskHandle_ = nullptr;
    volatile bool running_ = false;
    bool stackInitialized_ = false;  // NimBLEDevice::init() must run only once
};

} // namespace rf
