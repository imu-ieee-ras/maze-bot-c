#include "behaviors.h"
#include "config.h"
#include "sensors.h"
#include "motors.h"
#include "telemetry.h"

    //Last good reading of each sensor (global variables)
    float lastLeft = -1;
    float lastFront = -1;
    float lastRight = -1;

    ///////////// BEHAVIOUR ///////////////////////////////////////////////////////////
    // Calculate target speed according to front distance
static int adaptiveSpeed(float frontCm) {

    // Stop if obstacle is too close or no echo
    if (frontCm == NO_ECHO_CM ||
        frontCm <= FRONT_STOP_CM) {

        return 0;
    }

    // Full driving speed
    if (frontCm >= SLOWDOWN_CM) {

        return DRIVE_SPEED;
    }

    // Calculate distance ratio
    float ratio = (frontCm - FRONT_STOP_CM) /
                  (SLOWDOWN_CM - FRONT_STOP_CM);

    // Calculate adaptive PWM
    float pwm = APPROACH_PWM +
                ratio * (DRIVE_SPEED - APPROACH_PWM);

    // Round to nearest integer
    return (int)(pwm + 0.5f);
}
    
    
    
    //main dirving logic
    void avoidObstacles(){
      static byte phase = 0;
      static unsigned long lastRead = 0;

      //check sensor reading interval
      if (millis() - lastRead < SENSOR_GAP_MS){
        return;
      }
    // Phase 0: Read left sensor
    if(phase == 0){
      readDistanceOrLast(LEFT_TRIG, LEFT_ECHO, lastLeft);
      lastRead = millis();
      phase = 1;
      return;
    }
    //Phase 1: Read front sensor
    if (phase == 1) {
      readDistanceOrLast(FRONT_TRIG, FRONT_ECHO,lastFront);
      lastRead = millis();
      if (lastFront <= FRONT_STOP_CM || lastFront == NO_ECHO_CM){
        stopMotors();
      }
     phase = 2;
      return;
    }

    // Phase 2: Read right sensor
    readDistanceOrLast(RIGHT_TRIG, RIGHT_ECHO,lastRight);

    lastRead = millis();
    phase = 0;
    // Checl front sensor
    if (lastFront == NO_ECHO_CM){

      sendTelemetry(lastLeft, lastFront, lastRight, "STOP");

      return;
    }

    //Obstacle detected
    if(lastFront <= FRONT_STOP_CM){

      bool turnRight = lastRight >= lastLeft;
      sendTelemetry(lastLeft, lastFront, lastRight, turnRight ? "TURN_R" : "TURN_L");
      turnDegrees(90, turnRight);
      return;  
    }
    
    
    // Calculate adaptive driving speed
    int baseSpeed = adaptiveSpeed(lastFront);

    // Drive with gyro correction
    driveStraight(baseSpeed);
    sendTelemetry(lastLeft, lastFront, lastRight, "FWD");
  }

     void turnRight90(){
      turnDegrees(90, true);   // CHANGED: gyro turn instead of delay (delay yerine jiroskop)
      }

      void turnLeftCorner(){
        // a bit forward
        drive(DRIVE_SPEED,DRIVE_SPEED);
        delay(CORNER_FWD_MS);
        stopMotors();
        delay(100);

        //spin left
        turnDegrees(90, false);   // CHANGED: gyro turn instead of delay (delay yerine jiroskop)

         // 3) into new corridor (yeni koridora gir)
        drive(DRIVE_SPEED,DRIVE_SPEED);
        delay(CORNER_FWD_MS);
        stopMotors();
        }

    // Go straight keeping left wall at 10 cm (düz git, sol duvarı 10 cm'de tut)
      void followStraight(float leftDist) {
        float error = leftDist - TARGET_LEFT_CM;     // sol mesafe − 10
        float steer = KP * error;                     // direksiyon = 5 × hata
        steer = constrain(steer, -MAX_CORR, MAX_CORR);   // limit steering (direksiyonu sınırla)
         drive(DRIVE_SPEED - steer, DRIVE_SPEED + steer);
          }

    // Keep distance from obstacle in front (öndeki engelle mesafeyi koru)
void keepDistance(){
  float front = readDistanceOrLast(FRONT_TRIG, FRONT_ECHO, lastFront);
#if 0
  Serial.println(front);
#endif

  if (front == -1)       { stopMotors(); }
  else if (front < 12)   {
    drive(-200, -200);   // reverse, scale applied inside drive (geri, scale drive içinde)
    delay(3000);          // reverse duration (geri gitme süresi)
    stopMotors();
  }
  else if (front < 20)   { stopMotors(); }
  else                   { drive(DRIVE_SPEED, DRIVE_SPEED); }
}
    
    void followLeftWall(){
      float left_distance = readDistanceOrLast(LEFT_TRIG,LEFT_ECHO,lastLeft);
      delay(SENSOR_GAP_MS);
      float front_distance = readDistanceOrLast(FRONT_TRIG,FRONT_ECHO,lastFront);
      delay(SENSOR_GAP_MS);
      float right_distance = readDistanceOrLast(RIGHT_TRIG,RIGHT_ECHO,lastRight);

      if(left_distance == -1 || front_distance == -1 || right_distance == -1)
      {stopMotors(); return;}

      // sol el kuralı
      // sol açıksa sola dön
      if(left_distance > OPEN_CM)
      {turnLeftCorner();}
      
      // sol kapalı + ön açık
      else if(front_distance > FRONT_STOP_CM)
      {followStraight(left_distance);
      }
        
      // sol + ön kapalı + sağ açık veya kapalı fark etmez sağa dön (bazen 2 kez peş peşe dönecek loopta)
      
      else
      { turnRight90();}  
      
      }

    //////////////////////////////////////////////////////////////////////////////////
