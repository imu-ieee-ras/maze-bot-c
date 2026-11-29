// encoder.cpp - external interrupt wheel encoders (harici kesme tekerlek enkoderleri)
#include "encoder.h"
#include "config.h"
#include <util/atomic.h>

namespace {

// Pulse counters written by the ISRs (ISR'lerin yazdığı pulse sayaçları)
volatile uint32_t leftPulseCount = 0;
volatile uint32_t rightPulseCount = 0;

// Measurement state, only touched from normal code (ölçüm durumu, sadece normal kodda)
uint32_t lastLeftPulses = 0;
uint32_t lastRightPulses = 0;
uint32_t lastSampleUs = 0;

float leftRpm = 0.0;
float rightRpm = 0.0;
float leftSpeedCmS = 0.0;
float rightSpeedCmS = 0.0;

const float WHEEL_CIRCUMFERENCE_CM = PI * WHEEL_DIAMETER_CM;
// Use at least the two 30 ms sensor gaps to reduce pulse-count noise.
const uint32_t MIN_SAMPLE_US = 60000UL;

void isrLeftEncoder() {
  leftPulseCount++;
}

void isrRightEncoder() {
  rightPulseCount++;
}

// 32-bit read needs interrupts off on AVR (AVR'de 32-bit okuma kesme kapalı olmalı)
uint32_t readPulseCount(const volatile uint32_t &counter) {
  uint32_t value;
  ATOMIC_BLOCK(ATOMIC_RESTORESTATE) {
    value = counter;
  }
  return value;
}

}  // namespace

void encoderInit() {
  pinMode(LEFT_ENCODER_PIN, INPUT_PULLUP);
  pinMode(RIGHT_ENCODER_PIN, INPUT_PULLUP);

  attachInterrupt(digitalPinToInterrupt(LEFT_ENCODER_PIN), isrLeftEncoder, RISING);
  attachInterrupt(digitalPinToInterrupt(RIGHT_ENCODER_PIN), isrRightEncoder, RISING);

  resetEncoders();
}

// Convert pulse deltas to RPM, cm/s and distance using real elapsed time.
// (Gerçek geçen süreyi kullanarak pulse farklarını RPM, cm/s ve mesafeye çevir.)
void updateEncoders() {
  uint32_t nowUs = micros();
  uint32_t elapsedUs = nowUs - lastSampleUs;  // unsigned subtraction handles micros() overflow (taşmayı halleder)
  if (elapsedUs < MIN_SAMPLE_US) return;      // not enough time for a stable reading (kararlı ölçüm için yeterli süre yok)

  uint32_t leftNow = readPulseCount(leftPulseCount);
  uint32_t rightNow = readPulseCount(rightPulseCount);

  uint32_t leftDelta = leftNow - lastLeftPulses;
  uint32_t rightDelta = rightNow - lastRightPulses;
  float elapsedSec = elapsedUs / 1000000.0;

  leftRpm = (leftDelta * 60.0) / (ENCODER_PULSES_PER_REV * elapsedSec);
  rightRpm = (rightDelta * 60.0) / (ENCODER_PULSES_PER_REV * elapsedSec);
  leftSpeedCmS = (leftDelta * WHEEL_CIRCUMFERENCE_CM) / (ENCODER_PULSES_PER_REV * elapsedSec);
  rightSpeedCmS = (rightDelta * WHEEL_CIRCUMFERENCE_CM) / (ENCODER_PULSES_PER_REV * elapsedSec);

  lastLeftPulses = leftNow;
  lastRightPulses = rightNow;
  lastSampleUs = nowUs;
}

uint32_t getLeftPulseCount() {
  return readPulseCount(leftPulseCount);
}

uint32_t getRightPulseCount() {
  return readPulseCount(rightPulseCount);
}

float getLeftRpm() {
  return leftRpm;
}

float getRightRpm() {
  return rightRpm;
}

float getLeftSpeedCmS() {
  return leftSpeedCmS;
}

float getRightSpeedCmS() {
  return rightSpeedCmS;
}

// Single-channel encoders cannot see direction, so this is total travel.
// (Tek kanallı enkoder yön görmez, bu yüzden bu toplam katedilen yoldur.)
float getLeftDistanceCm() {
  return (getLeftPulseCount() / (float)ENCODER_PULSES_PER_REV) * WHEEL_CIRCUMFERENCE_CM;
}

float getRightDistanceCm() {
  return (getRightPulseCount() / (float)ENCODER_PULSES_PER_REV) * WHEEL_CIRCUMFERENCE_CM;
}

void resetEncoders() {
  ATOMIC_BLOCK(ATOMIC_RESTORESTATE) {
    leftPulseCount = 0;
    rightPulseCount = 0;
  }

  lastLeftPulses = 0;
  lastRightPulses = 0;
  leftRpm = 0.0;
  rightRpm = 0.0;
  leftSpeedCmS = 0.0;
  rightSpeedCmS = 0.0;
  lastSampleUs = micros();
}
