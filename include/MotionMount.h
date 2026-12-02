#pragma once

// PocketPal's fixed GY-521 mounting profile.
// Prototype reference: vertical board, pin header toward OLED, MPU-6050
// package side facing away from the user (GY-521 lettering side faces user).
// PocketPal axis convention from the prototype owner:
//   X = vertical axis (toward OLED / toward bottom)
//   Y = horizontal axis (left / right across the device)
//   Z = depth axis (toward user / away from user)
// The board is not quarter-turned in its plane: preserve sensor X and Y,
// and reverse Z because the package face points away from the user.
// Apply identically to accelerometer and gyroscope before calibration.
namespace pocketpal {
struct MotionVector3 { float x=0.0f, y=0.0f, z=0.0f; };
inline MotionVector3 mpu6050ToPocketPal(MotionVector3 sensor) {
    return MotionVector3{sensor.x, sensor.y, -sensor.z};
}
} // namespace pocketpal
