#pragma once
#include <cstdint>
#include <cstddef>

namespace rf {

// Toggle individual monitoring subsystems independently so each phase
// (Wi-Fi, BLE, SDR) can be enabled only once its scanner exists.
struct RFConfig {
    bool wifiEnabled = true;
    bool bleEnabled = true;
    bool sdrEnabled = false;   // requires external receive-only module (Phase 4)

    uint32_t wifiScanIntervalMs = 10000;
    uint32_t bleScanIntervalMs = 8000;

    size_t eventHistoryCapacity = 256;
};

} // namespace rf
