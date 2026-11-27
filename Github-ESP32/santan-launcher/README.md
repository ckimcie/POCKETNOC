# santan-launcher

eDEX-style GitHub dashboard for the Viewe 2.8" ESP32-S3 touchscreen. It boots with a
terminal log, joins Wi-Fi, pulls your public GitHub data and shows it in swipeable tabs.

| Tab | Shows |
| :-- | :-- |
| ME | name, bio, location, followers, following, repo and gist counts, member since |
| REPO | latest 30 repos, tap one for language, stars, forks, last push and description |
| LOG | last 20 public events (pushes, branches, stars, issues, PRs) |
| LANG | language breakdown across your repos |
| NET | Wi-Fi state, IP, signal, last sync, manual refresh button |

Swipe left and right to change tab, scroll up and down inside a tab. Data refreshes every
10 minutes, or on demand from the NET tab.

## Build and flash

```bash
chmod +x setup.sh
./setup.sh                  # copies lv_conf.h, DisplayManager and local libs from PULSEON_FIRMWARE
nano include/secrets.h      # set WIFI_SSID and WIFI_PASS
pio run -t upload
pio device monitor
```

`include/secrets.h` is git-ignored. Do not commit it.

## Layout

- `src/main.cpp`: LVGL screens, tabs and boot animation
- `src/net/GithubClient.*`: background task for Wi-Fi and the GitHub REST API (ArduinoJson)
- `include/secrets.example.h`: template for Wi-Fi, GitHub user and optional token
- `setup.sh`: pulls the board-specific pieces from PULSEON_FIRMWARE

## Limits

- Public data only unless you add a token. The REST API does not expose the contribution
  heatmap; that needs GraphQL with a token.
- TLS is encrypted but the server certificate is not verified (see `GithubClient.cpp`).
