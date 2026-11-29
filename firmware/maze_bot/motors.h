// motors.h - motor driver (motor sürücü)
#ifndef MOTORS_H
#define MOTORS_H

#include <Arduino.h>

struct MotorTelemetry {
    int leftPWM;
    int rightPWM;
    float headingDeg;
    float angularVelocity;
    float pTerm;
    float dTerm;
    float correction;
    bool hasPD;
};

const MotorTelemetry &getMotorTelemetry();
int setMotor(int in_x, int in_y, int speed);
void drive(int leftSpeed, int rightSpeed);
void stopMotors();
void turnDegrees(float degrees, bool toRight, MotorTelemetry *sample = nullptr);
void driveStraight();
#endif
