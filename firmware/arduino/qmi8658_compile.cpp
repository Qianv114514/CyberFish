#include <Arduino.h>
#include <ImuDrv.hpp>
#include <Wire.h>

#include "cyberfish/tilt_input.hpp"

namespace {
// Candidates from the Waveshare example and schematic. Board checks are pending.
constexpr int sdaPin = 47;
constexpr int sclPin = 48;
SensorQMI8658 imu;
cyberfish::TiltInput tilt;
bool ready{};
}

void setup() {
    ready = imu.begin(Wire, QMI8658_H_SLAVE_ADDRESS, sdaPin, sclPin);
    if (!ready) return;
    ready = imu.configAccel(AccelFullScaleRange::FS_4G, 125.0F, SensorQMI8658::LpfMode::MODE_0) &&
            imu.configGyro(GyroFullScaleRange::FS_500_DPS, 112.0F, SensorQMI8658::LpfMode::MODE_0);
    if (ready) {
        imu.enableAccel();
        imu.enableGyro();
    }
}

void loop() {
    if (ready && imu.isDataReady(static_cast<std::uint8_t>(ImuBase::DataReadyMask::ACCEL))) {
        AccelerometerData accel{};
        GyroscopeData gyro{};
        if (imu.readAccel(accel) && imu.readGyro(gyro)) {
            const cyberfish::ImuSample sample{{accel.mps2.x, accel.mps2.y, accel.mps2.z},
                                             {gyro.dps.x, gyro.dps.y, gyro.dps.z}, millis()};
            if (!tilt.calibrated()) (void)tilt.calibrate(sample);
            else (void)tilt.update(sample);
        } else {
            tilt.noDevice();
        }
    }
    delay(10);
}
