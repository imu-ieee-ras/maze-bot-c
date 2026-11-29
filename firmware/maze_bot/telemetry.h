#ifndef TELEMETRY_H
#define TELEMETRY_H

#include "motors.h"

void serviceTelemetry();
void sendTelemetry(float left, float front, float right, const char *action,
                   const MotorTelemetry &motors = getMotorTelemetry(),
                   bool includeGyroRate = false);

#endif
