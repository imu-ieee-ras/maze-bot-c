#include "tests.h"
#include "config.h"
#include "motors.h"
#include "sensors.h"
#include "telemetry.h"
#include "encoder.h"

    // One-shot test: both motors at fixed PWM, no PD or turning.
    // (Tek seferlik test: iki motor sabit PWM, PD veya dönüş yok.)
    void motorComparisonTest(){
      static bool started = false;
      static bool finished = false;
      static unsigned long startMs = 0;
      static float lastLeft = -1;
      static float lastFront = -1;
      static float lastRight = -1;

      if (!started){
        started = true;
        resetEncoders();
        startMs = millis();
        drive(MOTOR_TEST_PWM, MOTOR_TEST_PWM);
      }

      if (!finished && millis() - startMs >= MOTOR_TEST_DURATION_MS){
        finished = true;
        stopMotors();
      }

      float front = readDistanceOrLast(FRONT_TRIG, FRONT_ECHO, lastFront);
      if (!finished && front < FRONT_STOP_CM){
        finished = true;
        stopMotors();
      }
      delay(SENSOR_GAP_MS);

      float left = readDistanceOrLast(LEFT_TRIG, LEFT_ECHO, lastLeft);
      delay(SENSOR_GAP_MS);
      float right = readDistanceOrLast(RIGHT_TRIG, RIGHT_ECHO, lastRight);

      sendTelemetry(left, front, right, finished ? "STOP" : "FWD");
      delay(200);
    }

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
