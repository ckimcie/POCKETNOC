#pragma once
#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <vector>
#include <freertos/FreeRTOS.h>
#include <freertos/portmacro.h>

namespace rf {

// Tracks how long each distinct BLE advertisement label has been seen,
// without storing MAC addresses (same identifier string the UI already
// shows -- a name, or "mfr 0x...."). Two different physical devices that
// happen to share a label are tracked as one entry; that is an accepted
// limit of not storing addresses.
struct BleSighting {
    char label[32] = {0};
    int16_t rssi = 0;
    uint32_t firstSeenMs = 0;
    uint32_t lastSeenMs = 0;
    uint32_t count = 0;
    bool used = false;
};

class BleSightingStore {
public:
    static const size_t kSlots = 24;

    void touch(const char* label, int16_t rssi, uint32_t nowMs) {
        portENTER_CRITICAL(&mux_);
        BleSighting* s = slotFor(label, nowMs);
        s->rssi = rssi;
        s->lastSeenMs = nowMs;
        s->count++;
        portEXIT_CRITICAL(&mux_);
    }

    // Entries seen within maxAgeMs, strongest first.
    std::vector<BleSighting> snapshot(uint32_t nowMs, uint32_t maxAgeMs) const {
        std::vector<BleSighting> out;
        out.reserve(kSlots);
        portENTER_CRITICAL(&mux_);
        for (size_t i = 0; i < kSlots; i++) {
            if (!slots_[i].used) continue;
            int32_t age = (int32_t)(nowMs - slots_[i].lastSeenMs);
            if (age < 0) age = 0;
            if ((uint32_t)age <= maxAgeMs) out.push_back(slots_[i]);
        }
        portEXIT_CRITICAL(&mux_);
        std::sort(out.begin(), out.end(),
                  [](const BleSighting& a, const BleSighting& b) { return a.rssi > b.rssi; });
        return out;
    }

private:
    BleSighting* slotFor(const char* label, uint32_t nowMs) {  // caller holds the lock
        BleSighting* freeSlot = nullptr;
        BleSighting* oldest = &slots_[0];
        for (size_t i = 0; i < kSlots; i++) {
            BleSighting& s = slots_[i];
            if (s.used && strncmp(s.label, label, sizeof(s.label)) == 0) return &s;
            if (!s.used) { if (!freeSlot) freeSlot = &s; }
            else if (s.lastSeenMs < oldest->lastSeenMs) oldest = &s;
        }
        BleSighting* t = freeSlot ? freeSlot : oldest;
        bool reused = t->used;
        *t = BleSighting();
        t->used = true;
        strncpy(t->label, label, sizeof(t->label) - 1);
        t->firstSeenMs = nowMs;
        (void)reused;
        return t;
    }

    BleSighting slots_[kSlots];
    mutable portMUX_TYPE mux_ = portMUX_INITIALIZER_UNLOCKED;
};

} // namespace rf
