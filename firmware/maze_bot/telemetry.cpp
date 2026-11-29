#include "telemetry.h"
#include "encoder.h"
#include "gyro.h"

namespace {
constexpr unsigned long TELEMETRY_INTERVAL_MS = 500;

class TelemetryRecord : public Print {
public:
  size_t write(uint8_t byte) override {
    if (length == sizeof(bytes)) {
      setWriteError();
      return 0;
    }
    bytes[length++] = byte;
    return 1;
  }

  uint8_t bytes[320];
  size_t length = 0;
  size_t sent = 0;
};

TelemetryRecord record;
unsigned long lastSendMs = 0;
bool started = false;
}

void serviceTelemetry() {
  if (record.sent == record.length) return;

  const size_t available = Serial.availableForWrite();
  const size_t remaining = record.length - record.sent;
  const size_t count = min(available, remaining);
  if (count > 0) {
    if (record.sent == 0) {
      lastSendMs = millis();
      started = true;
    }
    record.sent += Serial.write(record.bytes + record.sent, count);
  }
}

void sendTelemetry(float left, float front, float right, const char *action,
                   const MotorTelemetry &motors, bool includeGyroRate) {
  const unsigned long now = millis();
  if (record.sent != record.length ||
      (started && now - lastSendMs < TELEMETRY_INTERVAL_MS)) return;

  record.length = 0;
  record.sent = 0;
  record.clearWriteError();
  updateEncoders();  // refresh encoder values with real elapsed time (enkoder değerlerini gerçek süreyle tazele)

  record.print(F("T=")); record.print(now);
  record.print(F(",L=")); record.print(left, 1);
  record.print(F(",F=")); record.print(front, 1);
  record.print(F(",R=")); record.print(right, 1);
  record.print(F(",ACT=")); record.print(action);
  // Optional encoder fields, old base fields stay unchanged (isteğe bağlı enkoder alanları, temel alanlar aynı)
  record.print(F(",EL=")); record.print(getLeftRpm(), 1);
  record.print(F(",ER=")); record.print(getRightRpm(), 1);
  record.print(F(",SL=")); record.print(getLeftSpeedCmS(), 1);
  record.print(F(",SR=")); record.print(getRightSpeedCmS(), 1);
  record.print(F(",PL=")); record.print(getLeftPulseCount());
  record.print(F(",PR=")); record.print(getRightPulseCount());
  record.print(F(",DL=")); record.print(getLeftDistanceCm(), 1);
  record.print(F(",DR=")); record.print(getRightDistanceCm(), 1);
  record.print(F(",MPU=")); record.print(mpuConnected() ? 1 : 0);
  record.print(F(",HDG=")); record.print(motors.headingDeg, 2);
  if (motors.hasPD || includeGyroRate) {
    record.print(F(",GZ=")); record.print(motors.angularVelocity, 2);
  }
  if (motors.hasPD) {
    record.print(F(",P=")); record.print(motors.pTerm, 2);
    record.print(F(",D=")); record.print(motors.dTerm, 2);
    record.print(F(",CORR=")); record.print(motors.correction, 2);
  }
  record.print(F(",PWM_L=")); record.print(motors.leftPWM);
  record.print(F(",PWM_R=")); record.println(motors.rightPWM);

  // Drop an oversized record before any bytes reach the serial port.
  if (record.getWriteError()) {
    record.length = 0;
    return;
  }
  serviceTelemetry();
}
