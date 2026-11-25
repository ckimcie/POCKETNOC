#pragma once
#include <freertos/FreeRTOS.h>
#include <freertos/task.h>
#include "app/RFMonitor.h"

namespace rf {

// Passive Wi-Fi AP discovery. Runs WiFi.scanNetworks() on its own
// FreeRTOS task on an interval. This never associates to a network and
// never transmits anything beyond the standard 802.11 scan probes the
// radio issues on its own — it only records what's already in the air.
class WiFiScanner {
public:
    explicit WiFiScanner(RFMonitor& monitor);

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
};

} // namespace rf
