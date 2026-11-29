// encoder.h - wheel encoder measurements (tekerlek enkoder ölçümleri)
#ifndef ENCODER_H
#define ENCODER_H

#include <Arduino.h>

void encoderInit();                    // configure pins and interrupts (pinleri ve kesmeleri ayarla)
void updateEncoders();                 // sample counters using real elapsed time (gerçek geçen süreyle sayaçları örnekle)
uint32_t getLeftPulseCount();          // atomic left counter snapshot (sol sayacın atomik kopyası)
uint32_t getRightPulseCount();         // atomic right counter snapshot (sağ sayacın atomik kopyası)
float getLeftRpm();                    // left wheel speed in RPM (sol teker RPM)
float getRightRpm();                   // right wheel speed in RPM (sağ teker RPM)
float getLeftSpeedCmS();               // left wheel speed in cm/s (sol teker cm/s)
float getRightSpeedCmS();              // right wheel speed in cm/s (sağ teker cm/s)
float getLeftDistanceCm();             // left wheel travelled distance in cm (sol teker mesafesi, cm)
float getRightDistanceCm();            // right wheel travelled distance in cm (sağ teker mesafesi, cm)
void resetEncoders();                  // zero counters and measurements (sayaçları ve ölçümleri sıfırla)

#endif
