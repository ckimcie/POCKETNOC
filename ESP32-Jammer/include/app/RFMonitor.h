#pragma once
#include <cstdint>
#include "app/RFTypes.h"
#include "app/RFConfig.h"
#include "rf/RFEventManager.h"
#include "rf/RemoteId.h"
#include "rf/BleTracker.h"

namespace rf {

// Coordinates RF monitoring subsystems. This is a receive-only service:
// it observes and records wireless activity and never transmits anything
// intended to interfere with, jam, or spoof other devices or aircraft.
//
// Phase 1 scope: data model + event storage + lifecycle only. WiFiScanner
// and BLEScanner (Phase 2/3) plug in by calling events().record(...) from
// their own background tasks — no scanning code lives in this class.
class RFMonitor {
public:
    explicit RFMonitor(RFConfig config);

    void begin();
    void stop();

    RFEventManager& events() { return events_; }
    const RFConfig& config() const { return config_; }
    RFConfig& mutableConfig() { return config_; }  // Settings screen
    RemoteIdStore& drones() { return drones_; }
    BleSightingStore& bleSightings() { return bleSightings_; }

    bool wifiOnline() const { return wifiOnline_; }
    bool bleOnline() const { return bleOnline_; }
    bool sdrOnline() const { return sdrOnline_; }
    bool wifiPaused() const { return wifiPaused_; }
    bool blePaused() const { return blePaused_; }
    uint32_t lastObservationMs() const { return lastObservationMs_; }

    // Called by scanner subsystems once they come online (Phase 2+).
    void setWifiOnline(bool on) { wifiOnline_ = on; }
    void setBleOnline(bool on) { bleOnline_ = on; }
    void setSdrOnline(bool on) { sdrOnline_ = on; }
    // Set by the UI when the person deliberately stops a scanner, so
    // screens can show "Paused" instead of treating it as a fault.
    void setWifiPaused(bool p) { wifiPaused_ = p; }
    void setBlePaused(bool p) { blePaused_ = p; }
    void noteObservation(uint32_t nowMs) { lastObservationMs_ = nowMs; }

private:
    RFConfig config_;
    RFEventManager events_;
    RemoteIdStore drones_;
    BleSightingStore bleSightings_;

    bool wifiOnline_ = false;
    bool bleOnline_ = false;
    bool sdrOnline_ = false;
    bool wifiPaused_ = false;
    bool blePaused_ = false;
    uint32_t lastObservationMs_ = 0;
};

} // namespace rf
