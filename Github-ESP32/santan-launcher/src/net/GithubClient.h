#pragma once

#include <Arduino.h>
#include <vector>

// Data pulled from the GitHub REST API.
struct GhProfile {
    String login, name, bio, location, created;
    int followers = 0, following = 0, publicRepos = 0, publicGists = 0;
};

struct GhRepo {
    String name, lang, desc, pushed;
    int stars = 0, forks = 0;
    bool fork = false;
};

struct GhEvent {
    String when;    // "MM-DD HH:MM" (UTC)
    String repo;    // repo name without owner
    String detail;  // "push 3 commits", "starred", ...
};

struct GhData {
    GhProfile profile;
    std::vector<GhRepo> repos;
    std::vector<GhEvent> events;
};

enum class NetState : uint8_t { Idle, Connecting, Fetching, Ready, Error };

struct NetStatus {
    NetState state = NetState::Idle;
    String message;
    String ssid;
    String ip;
    int rssi = 0;
    uint32_t lastOkMs = 0;   // millis() of the last successful fetch, 0 = never
};

// Starts the background network task (Wi-Fi + GitHub). Call once from setup().
void gh_begin();

// Ask the task to refresh now instead of waiting for the 10 minute timer.
void gh_request_refresh();

// Thread-safe copy of the current network status.
NetStatus gh_status();

// If new data arrived since `version`, copies it into `out`, updates `version`
// and returns true. Call from the LVGL thread only.
bool gh_take(GhData &out, uint32_t &version);
