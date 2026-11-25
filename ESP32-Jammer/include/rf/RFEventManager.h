#pragma once
#include "app/RFTypes.h"
#include <vector>
#include <freertos/FreeRTOS.h>
#include <freertos/portmacro.h>

namespace rf {

// Keeps a bounded history of recent RF observations. Writes are expected
// to come from background scanner tasks (WiFiScanner, BLEScanner, ...);
// the UI thread reads via getSnapshot(), never the live buffer directly.
//
// BLE advertisements are far more frequent than Wi-Fi scan results, so they
// get their own buffer (half of `capacity`). Otherwise a BLE burst would
// evict every Wi-Fi sighting from a single shared history.
class RFEventManager {
public:
    explicit RFEventManager(size_t capacity);

    void record(const RFObservation& obs);

    // Copy of the current history: non-BLE sources first, then BLE.
    // Each group is oldest first.
    std::vector<RFObservation> getSnapshot() const;

    void clear();

private:
    std::vector<RFObservation> history_;     // Wi-Fi and everything else
    std::vector<RFObservation> bleHistory_;  // BLE only
    size_t capacity_;
    size_t bleCapacity_;
    mutable portMUX_TYPE mux_ = portMUX_INITIALIZER_UNLOCKED;
};

} // namespace rf
