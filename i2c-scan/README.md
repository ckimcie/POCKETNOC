# i2c-scan

Throwaway PlatformIO sketch that scans the I2C bus (SDA=GPIO1, SCL=GPIO3)
on the Viewe 2.8" ESP32-S3 board.

Result: a single device at 0x2E (the CHSC6540 touch controller).
Nothing answered at 0x36, 0x34 or 0x6B, so there is no fuel gauge,
PMU or charger on this bus.
