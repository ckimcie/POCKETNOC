#include "rf/RFEventManager.h"

namespace rf {

RFEventManager::RFEventManager(size_t capacity)
    : capacity_(capacity), bleCapacity_(capacity / 2 > 0 ? capacity / 2 : 1) {
    history_.reserve(capacity_);
    bleHistory_.reserve(bleCapacity_);
}

void RFEventManager::record(const RFObservation& obs) {
    portENTER_CRITICAL(&mux_);
    std::vector<RFObservation>& buf = (obs.source == RFSource::BLE) ? bleHistory_ : history_;
    size_t cap = (obs.source == RFSource::BLE) ? bleCapacity_ : capacity_;
    if (buf.size() >= cap) {
        buf.erase(buf.begin());
    }
    buf.push_back(obs);
    portEXIT_CRITICAL(&mux_);
}

std::vector<RFObservation> RFEventManager::getSnapshot() const {
    std::vector<RFObservation> copy;
    copy.reserve(capacity_ + bleCapacity_);  // allocate outside the critical section
    portENTER_CRITICAL(&mux_);
    copy.insert(copy.end(), history_.begin(), history_.end());
    copy.insert(copy.end(), bleHistory_.begin(), bleHistory_.end());
    portEXIT_CRITICAL(&mux_);
    return copy;
}

void RFEventManager::clear() {
    portENTER_CRITICAL(&mux_);
    history_.clear();
    bleHistory_.clear();
    portEXIT_CRITICAL(&mux_);
}

} // namespace rf
