#include <Arduino.h>
#include <Wire.h>

void setup() {
    Serial.begin(115200);
    delay(2000);
    Wire.begin(1, 3, 400000);   // SDA=1, SCL=3 from the Viewe board file
    Serial.println("I2C scan on SDA=1 SCL=3");
}

void loop() {
    int found = 0;
    for (uint8_t a = 1; a < 127; a++) {
        Wire.beginTransmission(a);
        if (Wire.endTransmission() == 0) {
            Serial.printf("  device at 0x%02X\n", a);
            found++;
        }
    }
    Serial.printf("done, %d device(s)\n\n", found);
    delay(3000);
}
