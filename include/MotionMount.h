#pragma once

// PocketPal's fixed GY-521 mounting profile.
// Prototype reference: vertical board, pin header toward OLED, MPU-6050
// package side facing away from the user (GY-521 lettering side faces user).
// Apply the same proper rotation to accelerometer and gyroscope vectors at
// the transport boundary, before calibration, filtering or gesture logic.
namespace pocketpal {
struct MotionVector3 { float x=0.0f, y=0.0f, z=0.0f; };
inline MotionVector3 mpu6050ToPocketPal(MotionVector3 sensor) {
    return MotionVector3{-sensor.y, -sensor.x, -sensor.z};
}
} // namespace pocketpal
