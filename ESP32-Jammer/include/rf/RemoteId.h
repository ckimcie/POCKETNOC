#pragma once
#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <vector>
#include <freertos/FreeRTOS.h>
#include <freertos/portmacro.h>

namespace rf {

// One drone heard broadcasting Remote ID. Receive-only: nothing here transmits.
struct RemoteIdDrone {
    uint32_t key = 0;          // in-RAM hash linking one transmitter's messages
    char uasId[21] = {0};      // empty until a Basic ID message is heard
    uint8_t uaType = 0;
    int16_t rssi = 0;
    uint32_t lastSeenMs = 0;
    bool hasLocation = false;
    double lat = 0.0;
    double lon = 0.0;
    bool used = false;
};

class RemoteIdStore {
public:
    static const size_t kSlots = 8;

    // `d` is the Bluetooth service data for UUID 0xFFFA (UUID already
    // stripped): [0]=0x0D app code, [1]=counter, [2..26]=25-byte message.
    // Returns true if it was a Basic ID or Location message.
    bool ingestBle(uint32_t key, const uint8_t* d, size_t len, int16_t rssi, uint32_t nowMs) {
        if (len < 27 || d[0] != 0x0D) return false;
        const uint8_t* m = d + 2;
        uint8_t type = m[0] >> 4;

        char id[21] = {0};
        uint8_t uaType = 0;
        bool hasLoc = false;
        double lat = 0.0, lon = 0.0;

        if (type == 0x0) {                       // Basic ID
            uaType = m[1] & 0x0F;
            for (int i = 0; i < 20; i++) {
                uint8_t c = m[2 + i];
                if (c == 0) break;
                id[i] = (c >= 32 && c <= 126) ? (char)c : '?';
            }
        } else if (type == 0x1) {                // Location
            int32_t latRaw = (int32_t)((uint32_t)m[5] | ((uint32_t)m[6] << 8) |
                                       ((uint32_t)m[7] << 16) | ((uint32_t)m[8] << 24));
            int32_t lonRaw = (int32_t)((uint32_t)m[9] | ((uint32_t)m[10] << 8) |
                                       ((uint32_t)m[11] << 16) | ((uint32_t)m[12] << 24));
            if (!(latRaw == 0 && lonRaw == 0)) {  // 0,0 means "unknown"
                lat = latRaw * 1e-7;
                lon = lonRaw * 1e-7;
                hasLoc = (lat >= -90.0 && lat <= 90.0 && lon >= -180.0 && lon <= 180.0);
            }
        } else {
            return false;
        }

        portENTER_CRITICAL(&mux_);
        RemoteIdDrone* s = slotFor(key);
        s->rssi = rssi;
        s->lastSeenMs = nowMs;
        if (type == 0x0) {
            memcpy(s->uasId, id, sizeof(id));
            s->uaType = uaType;
        } else if (hasLoc) {
            s->hasLocation = true;
            s->lat = lat;
            s->lon = lon;
        }
        portEXIT_CRITICAL(&mux_);
        return true;
    }

    // Drones heard within maxAgeMs, strongest first.
    std::vector<RemoteIdDrone> snapshot(uint32_t nowMs, uint32_t maxAgeMs) const {
        std::vector<RemoteIdDrone> out;
        out.reserve(kSlots);  // allocate outside the critical section
        portENTER_CRITICAL(&mux_);
        for (size_t i = 0; i < kSlots; i++) {
            if (!slots_[i].used) continue;
            int32_t age = (int32_t)(nowMs - slots_[i].lastSeenMs);
            if (age < 0) age = 0;
            if ((uint32_t)age <= maxAgeMs) out.push_back(slots_[i]);
        }
        portEXIT_CRITICAL(&mux_);
        std::sort(out.begin(), out.end(),
                  [](const RemoteIdDrone& a, const RemoteIdDrone& b) { return a.rssi > b.rssi; });
        return out;
    }

private:
    RemoteIdDrone* slotFor(uint32_t key) {  // caller holds the lock
        RemoteIdDrone* freeSlot = nullptr;
        RemoteIdDrone* oldest = &slots_[0];
        for (size_t i = 0; i < kSlots; i++) {
            RemoteIdDrone& s = slots_[i];
            if (s.used && s.key == key) return &s;
            if (!s.used) { if (!freeSlot) freeSlot = &s; }
            else if (s.lastSeenMs < oldest->lastSeenMs) oldest = &s;
        }
        RemoteIdDrone* t = freeSlot ? freeSlot : oldest;
        *t = RemoteIdDrone();
        t->used = true;
        t->key = key;
        return t;
    }

    RemoteIdDrone slots_[kSlots];
    mutable portMUX_TYPE mux_ = portMUX_INITIALIZER_UNLOCKED;
};

} // namespace rf
