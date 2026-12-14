// motors.h - motor driver (motor sürücü)
#ifndef MOTORS_H
#define MOTORS_H

#include <Arduino.h>
#include "config.h"
//Motor driving modes
enum class DriveMode{
    DIRECT,
    SMOOTH
};

// Stores the current ramp information
struct RampState {

    float start;

    int target;

    unsigned long timeMs;
};
void setMotor(int in_x, int in_y, int speed);
void drive(int leftSpeed, int rightSpeed,
           DriveMode mode = DriveMode::DIRECT);

float rampSpeed(float current, int target, float dt);

float nextPWM(float current,
              int target,
              unsigned long dtMs,
              RampState &state,
              SpeedProfile profile);
void updateMotors();

void smoothStop();
void stopMotors();
void brakeMotors();

void turnDegrees(float degrees, bool toRight);
void driveStraight(int baseSpeed);
#endif
