  #include <Wire.h>   // NEW: I2C library for MPU6050 (MPU6050 için I2C kütüphanesi)
  #include "config.h"
  #include "sensors.h"
  #include "gyro.h"
  #include "motors.h"
  #include "tests.h"
  #include "behaviors.h"
  #include "telemetry.h"
  #include "encoder.h"

  void setup() {
    Serial.begin(9600); // 9600bit data transfer speed
    //Arduino'ya sinyal geliyorsa INPUT, Arduino sinyal yolluyorsa OUTPUT
    pinMode(LEFT_TRIG,OUTPUT);
    pinMode(LEFT_ECHO,INPUT);
    pinMode(FRONT_TRIG,OUTPUT);
    pinMode(FRONT_ECHO,INPUT);
    pinMode(RIGHT_TRIG,OUTPUT);
    pinMode(RIGHT_ECHO,INPUT);
    pinMode(LEFT_IN1,OUTPUT);
    pinMode(LEFT_IN2,OUTPUT);
    pinMode(RIGHT_IN3,OUTPUT);
    pinMode(RIGHT_IN4,OUTPUT);
    stopMotors();
    encoderInit();  // start counting encoder pulses (enkoder pulse sayımını başlat)

    // NEW: restart marker + gyro setup (yeniden başlama işareti + jiroskop kurulumu)
#if 0
    Serial.println("=== RESET ===");
#endif
    mpuOk = mpuInit();
    if (mpuOk){
#if 0
      Serial.println("MPU6050 OK - keep robot still (robotu kıpırdatma)");
#endif
      delay(500);
      calibrateGyro();
      resetHeading();
      }
    else {
#if 0
      Serial.println("MPU6050 NOT FOUND - timed turns (MPU yok, süreyle dönülecek)");
#endif
      }
    }
  
  void loop() {
    serviceTelemetry();
    updateEncoders();  // keep measurements fresh without blocking (bloklamadan ölçümleri taze tut)

    if (STATIONARY_GYRO_TEST_MODE) {
      MotorTelemetry sample = {};
      if (mpuOk) {
        sample.angularVelocity = readGyroZ();
        updateHeading(mpuConnected() ? sample.angularVelocity : 0.0f);
      }
      sample.headingDeg = heading;
      sendTelemetry(-1, -1, -1, "STOP", sample, mpuConnected());
      return;
    }

    if (TELEMETRY_TEST_MODE) {
      motorComparisonTest();
      return;
    }

    avoidObstacles();
  }
