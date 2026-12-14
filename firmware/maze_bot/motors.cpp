#include "motors.h"
#include "config.h"
#include "gyro.h"

//motor speed control
static float currentLeftspeed = 0.0;
static float currentRightspeed = 0.0;

static int targetLeftspeed = 0;
static int targetRightspeed = 0;

static unsigned long lastMotorUpdate=0;

static bool rampActive = false;

// Independent ramp states for each motor
static RampState leftRamp = {};
static RampState rightRamp = {};
  
  /////////////////////// 2-) MOTORS ///////////////////////////////////////////////

    //setMotor: manage a just one motor 
    void setMotor(int in_x,int in_y, int speed){

      speed=constrain(speed,-MAX_PWM,MAX_PWM);  // keep in range   // CHANGED: -255,255 -> MAX_PWM (6V motorları koru)
      
      if(speed>0){
        analogWrite(in_x,speed); //PWM
        digitalWrite(in_y,LOW);
        }

       else if(speed<0){
        digitalWrite(in_x,LOW);
        analogWrite(in_y,-speed); //analogWrite eksi sayı kabul etmez. -(-150) = 150.
        }
        
       else {
        digitalWrite(in_x,LOW);
        digitalWrite(in_y,LOW);
        }
      }

// Drive both motors with selectable speed control
void drive(int leftSpeed, int rightSpeed, DriveMode mode) {

    // Limit target speeds
    targetLeftspeed = constrain(leftSpeed, -MAX_PWM, MAX_PWM);
    targetRightspeed = constrain(rightSpeed, -MAX_PWM, MAX_PWM);

    // Smooth driving mode
    if (mode == DriveMode::SMOOTH) {

        if (!rampActive) {
            lastMotorUpdate = millis();
        }

        rampActive = true;

        return;
    }

    // Direct driving mode
    rampActive = false;
    // Reset previous ramp information
  leftRamp = {};
  rightRamp = {};
    currentLeftspeed = targetLeftspeed;
    currentRightspeed = targetRightspeed;

    setMotor(LEFT_IN1, LEFT_IN2,
             (int)(currentLeftspeed * LEFT_SCALE));

    setMotor(RIGHT_IN3, RIGHT_IN4,
             (int)(currentRightspeed * RIGHT_SCALE));
}
      //Gradually adjust motor speed towards target
      float rampSpeed(float current,int target, float dt){
        //stop before changing direction
        if ((current>0 && target < 0)||(current < 0 && target > 0)){
          target = 0;
        }
        //selct accelereration or deceleration
        float rate;
        if (fabs(target) > fabs(current)){
          rate =ACCEL_RATE;
        }
        else{
          rate = DECEL_RATE;
        }
        //calculate maximum speed change
        float step = rate *dt;

        //increase speed 
        if(current < target){
          return min(current + step, (float(target)));
        }
      
        //decrease speed
        if(current >target) {
          return max(current-step , float(target));
        }
        // target reached
        return current;
      }
            // Calculate PWM using S-Curve interpolation
static float sCurvePWM(float start,
                       float target,
                       float elapsedMs,
                       float durationMs) {

    // Check if transition is complete
    if (durationMs <= 0 || elapsedMs >= durationMs) {
        return target;
    }

    // Normalize time between 0 and 1
    float x = elapsedMs / durationMs;

    // Calculate S-Curve coefficient
    float s = x * x * (3.0f - 2.0f * x);

    // Calculate new PWM
    return start + (target - start) * s;
}      

// Calculate the next PWM using the selected profile
float nextPWM(float current,
              int target,
              unsigned long dtMs,
              RampState &state,
              SpeedProfile profile) {

    // Linear profile
    if (profile == SpeedProfile::LINEAR) {

        return rampSpeed(current, target, dtMs / 1000.0f);
    }

    // Stop before changing direction
    if ((current > 0 && target < 0) ||
        (current < 0 && target > 0)) {

        target = 0;
    }

    // Target reached
    if (current == target) {

        state = {};
        return current;
    }

    // Start a new S-Curve transition
    if (state.timeMs == 0 || state.target != target) {

        state = {current, target, 0};
    }

    // Select acceleration or deceleration rate
    float rate = fabs(target) > fabs(state.start)
                 ? ACCEL_RATE
                 : DECEL_RATE;

    // Calculate transition duration
    float durationMs =
        1000.0f * fabs(target - state.start) / rate;

    // Update elapsed time
    state.timeMs += dtMs;

    // Calculate S-Curve PWM
    return sCurvePWM(
        state.start,
        target,
        state.timeMs,
        durationMs
    );
}



void updateMotors() {

    if (!rampActive) {
        return;
    }

    unsigned long now = millis();

    unsigned long elapsed = now - lastMotorUpdate;

    if (elapsed < MOTOR_UPDATE_MS) {
        return;
    }

    lastMotorUpdate = now;

    // Update left motor
    currentLeftspeed = nextPWM(
        currentLeftspeed,
        targetLeftspeed,
        elapsed,
        leftRamp,
        ACTIVE_PROFILE
    );

    // Update right motor
    currentRightspeed = nextPWM(
        currentRightspeed,
        targetRightspeed,
        elapsed,
        rightRamp,
        ACTIVE_PROFILE
    );

    // Apply PWM values
    setMotor(LEFT_IN1, LEFT_IN2,
             (int)(currentLeftspeed * LEFT_SCALE));

    setMotor(RIGHT_IN3, RIGHT_IN4,
             (int)(currentRightspeed * RIGHT_SCALE));
} 
    // Drive straight using gyro feedback (jiroskopla düz git)
// Drive straight with adaptive speed and gyro feedback
void driveStraight(int baseSpeed) {

    // Stop if target speed is zero
    if (baseSpeed <= 0) {

        stopMotors();
        return;
    }

    // Update robot heading
    updateHeading();

    // Calculate heading error
    float error = 0.0 - heading;

    // Calculate steering correction
    float correction = HEADING_KP * error;

    // Limit steering correction
    correction = constrain(correction, -MAX_CORR, MAX_CORR);

    // Calculate motor target speeds
    int leftSpeed = baseSpeed - correction;
    int rightSpeed = baseSpeed + correction;

    // Apply smooth motor control
    drive(leftSpeed, rightSpeed, DriveMode::SMOOTH);
}
      // Gradually decrease motor speeds to zero  
      void smoothStop(){
        drive(0, 0, DriveMode::SMOOTH);
        
}


// Immediately stop both motors
void stopMotors() {

    drive(0, 0, DriveMode::DIRECT);

}

// Apply immediate braking and reset motor control
void brakeMotors() {

    stopMotors();

}

    // NEW: spin in place until gyro says 'degrees' turned (jiroskop 'degrees' derece diyene kadar dön)
    // We choose direction with motors, so only HOW MUCH matters -> fabs()
    // (yönü motorla biz seçiyoruz, sadece NE KADAR döndüğü önemli -> mutlak değer)
    void turnDegrees(float degrees, bool toRight){
      stopMotors(); delay(150);

      if (!mpuOk){                                  // no MPU -> old timed turn (MPU yoksa eski süreli dönüş)
        if (toRight) drive(TURN_SPEED,-TURN_SPEED); else drive(-TURN_SPEED,TURN_SPEED);
        delay(TURN_90_MS * degrees / 90.0);
        stopMotors();
        return;
        }

  float target = toRight ? -degrees : degrees;     // right = minus, left = plus (sağ eksi, sol artı)
  resetHeading();                                  // count from 0 (0'dan say)
  unsigned long start = millis();                  // for timeout (zaman aşımı için)

  while (millis() - start < TURN_TIMEOUT_MS){
    updateHeading();                               // update direction (yönü güncelle)
    float error = target - heading;                // degrees left, sign = direction (kalan açı)

    if (fabs(error) < TURN_TOLERANCE_DEG){         // close enough (yeterince yakın)
      brakeMotors();                               // brake (fren)
      if (fabs(readGyroZ()) < 5.0) break;          // really stopped -> done (gerçekten durduysa bitti)
      continue;                                    // still sliding -> keep checking (kayıyorsa izle)
    }

    int speed = TURN_MIN_SPEED + TURN_KP * fabs(error);   // far = fast, near = slow (uzak hızlı, yakın yavaş)
    if (speed > TURN_SPEED) speed = TURN_SPEED;           // limit (sınırla)
    if (error > 0) drive(-speed, speed);           // need more left (sola dön)
    else           drive(speed, -speed);           // need more right or passed target (sağa dön / geri düzelt)
  }
  stopMotors();
#if 0
  Serial.print("Turned (deg): "); Serial.println(fabs(heading));
#endif
  resetHeading();                                  // new corridor = 0 (yeni koridor = 0)
  }



























