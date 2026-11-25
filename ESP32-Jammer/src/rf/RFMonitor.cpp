#include "app/RFMonitor.h"
#include <Arduino.h>

namespace rf {

RFMonitor::RFMonitor(RFConfig config)
    : config_(config), events_(config.eventHistoryCapacity) {}

void RFMonitor::begin() {
    // Phase 1: no radios are started here. This just stands the service
    // up so Phase 2/3 scanners have an RFEventManager to report into.
    lastObservationMs_ = millis();
}

void RFMonitor::stop() {
    wifiOnline_ = false;
    bleOnline_ = false;
    sdrOnline_ = false;
}

} // namespace rf
