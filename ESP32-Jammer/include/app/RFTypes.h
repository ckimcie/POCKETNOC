#pragma once
#include <cstdint>

namespace rf {

// Where an observation came from.
enum class RFSource : uint8_t {
    WIFI,
    BLE,
    SDR,
    UNKNOWN
};

// What kind of event this is. Kept separate from "confirmed drone" so the
// UI never has to guess — raw activity, a discovered device, and a
// supported Remote ID broadcast are three different confidence levels.
enum class RFEventClass : uint8_t {
    ACTIVITY_OBSERVED,   // raw signal activity on a monitored band
    DEVICE_DISCOVERED,   // a Wi-Fi AP or BLE advertiser
    DRONE_RID_OBSERVED   // a supported Remote ID broadcast, not inferred
};

struct RFObservation {
    RFSource source = RFSource::UNKNOWN;
    RFEventClass eventClass = RFEventClass::ACTIVITY_OBSERVED;
    int16_t rssi = 0;
    uint32_t timestamp = 0;      // millis() at capture
    char identifier[32] = {0};   // e.g. SSID or short BLE name/UUID
    uint8_t channel = 0;         // Wi-Fi channel (0 = unknown)
    uint8_t auth = 0;            // wifi_auth_mode_t value (Wi-Fi only)
    bool valid = false;
};

} // namespace rf
