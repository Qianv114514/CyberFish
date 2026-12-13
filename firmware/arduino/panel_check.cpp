#include "panel.hpp"

void setup() {
    Serial.begin(115200);
    if (!cyberfish::board::beginPanel()) {
        Serial.println("LCD init failed");
        return;
    }
    auto& panel = cyberfish::board::panel;
    panel.fillRect(0, 0, 80, 240, RED);
    panel.fillRect(80, 0, 80, 240, GREEN);
    panel.fillRect(160, 0, 80, 240, BLUE);
    panel.fillRect(0, 0, 24, 24, WHITE);
}

void loop() {
    delay(1000);
}
