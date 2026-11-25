# ESP32-Jammer

Passive RF monitor UI for the Viewe 2.8" ESP32-S3 touchscreen board
(PlatformIO, Arduino, LVGL 8, NimBLE-Arduino).

This firmware is **receive-only**. It never transmits, jams or interferes with
any signal. It scans for nearby BLE advertisers and Wi-Fi networks and shows
them on screen.

- RF Monitor overview with Wi-Fi, Bluetooth and SDR status
- BLE screen with RSSI and advertised name or manufacturer ID (MAC addresses
  are deliberately not recorded)
- Drone RF screen (placeholder until an external receive-only module is added)

## Build

    pio run -t upload && pio device monitor
