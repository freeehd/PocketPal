#pragma once

// PocketPal's fixed GY-521 mounting profile. With the pins opposite the OLED,
// sensor +X points toward the bottom edge and +Y points left. MotionCore
// expects X to be the left/right tilt axis and Y to be the forward/back tilt
// axis. The forward/back polarity is inverted so tilt toward the bottom edge
// reads down. Reverse the left/right axis for the horizontal mounting flip,
// then reverse Z for the package orientation.
// Apply identically to accelerometer and gyroscope before calibration.
namespace pocketpal {
struct MotionVector3 {
    float x, y, z;
    MotionVector3() : x(0.0f), y(0.0f), z(0.0f) {}
    MotionVector3(float px, float py, float pz) : x(px), y(py), z(pz) {}
};
inline MotionVector3 mpu6050ToPocketPal(MotionVector3 sensor) {
    return MotionVector3{-sensor.y, -sensor.x, -sensor.z};
}
} // namespace pocketpal
