#include "tests.h"
#include "config.h"
#include "motors.h"

    void motorTest(){
      
#if 0
      Serial.println("Forward");
#endif
      drive(TEST_SPEED,TEST_SPEED); delay(3000);
      stopMotors(); delay(3000);
      
#if 0
      Serial.println("Backward");
#endif
      drive(-TEST_SPEED,-TEST_SPEED); delay(3000);
      stopMotors(); delay(3000);
      
#if 0
      Serial.println("Spin left");
#endif
      drive(-TEST_SPEED,TEST_SPEED);delay(3000);
      stopMotors(); delay(3000);
      
#if 0
      Serial.println("Spin Right");
#endif
      drive(TEST_SPEED,-TEST_SPEED); delay(3000);
      stopMotors(); delay(3000);
      }
    /////////////////////////////////////////////////////////////////////////////////7

          void forwardBackwardTest() {
#if 0
          Serial.println("Forward");
#endif
          drive(TEST_SPEED, TEST_SPEED);     // both wheels forward (iki teker ileri)
          delay(5000);
          stopMotors();
          delay(2000);                       // pause to observe (gözlem molası)
        
#if 0
          Serial.println("Backward");
#endif
          drive(-TEST_SPEED, -TEST_SPEED);   // both wheels backward (iki teker geri)
          delay(5000);
          stopMotors();
          delay(2000);
}

// Compare Linear and S-Curve profiles
void compareRampProfiles() {

    RampState a = {};
    RampState b = {};

    float linear = 0;
    float curve = 0;

    Serial.println(F("ms,target,linear,s_curve"));
    Serial.println(F("0,0,0,0"));

    for (unsigned long t = MOTOR_UPDATE_MS;
         t <= 1500;
         t += MOTOR_UPDATE_MS) {

        int target = (t <= 1000) ? DRIVE_SPEED : 0;

        // Linear profile
        linear = nextPWM(
            linear,
            target,
            MOTOR_UPDATE_MS,
            a,
            SpeedProfile::LINEAR
        );

        // S-Curve profile
        curve = nextPWM(
            curve,
            target,
            MOTOR_UPDATE_MS,
            b,
            SpeedProfile::S_CURVE
        );

        Serial.print(t);
        Serial.print(',');

        Serial.print(target);
        Serial.print(',');

        Serial.print(linear, 1);
        Serial.print(',');

        Serial.println(curve, 1);
    }
}