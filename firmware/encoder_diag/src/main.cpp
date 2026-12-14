#include <Arduino.h>

// Pinout matching maze-bot-c-main/firmware/maze_bot/config.h and README.md
const uint8_t ENC_LEFT_PIN  = 2;  // INT0
const uint8_t ENC_RIGHT_PIN = 3;  // INT1

const uint8_t LEFT_IN1  = 9;   // Left Forward PWM
const uint8_t LEFT_IN2  = 10;  // Left Reverse PWM
const uint8_t RIGHT_IN3 = 5;   // Right Forward PWM
const uint8_t RIGHT_IN4 = 6;   // Right Reverse PWM

const int MAX_PWM = 160;                     // 6V motors on ~12V battery
const uint8_t MIN_COUNT_PWM = 85;            // Floor breakaway threshold (locks stall-buzz below this)
const unsigned long MAX_RATE_MIN_DT_US = 12000UL;  // 5000 slits/min physical ceiling (60e6 / 5000)
const unsigned long DROPOUT_WINDOW_MS  = 600UL;    // Zero-signal watchdog window
const unsigned long LOG_INTERVAL_MS    = 100UL;
const unsigned long DEFAULT_RUN_MS     = 5000UL;

volatile unsigned long encDebounceUs = 5000UL;     // Hardened default: 5000 us
volatile bool guardEnabled = true;                 // Full Section 5 software safeguards ON by default
volatile uint8_t curPwmAbsL = 0;
volatile uint8_t curPwmAbsR = 0;

volatile unsigned long encLeftCount   = 0;
volatile unsigned long encRightCount  = 0;
volatile unsigned long lastLeftUs     = 0;
volatile unsigned long lastRightUs    = 0;
volatile unsigned long lastPulseMsL   = 0;
volatile unsigned long lastPulseMsR   = 0;

// Raw pulse-timing diagnostics (tracks chatter / bounces directly in ISR)
volatile unsigned long rawEdgesL      = 0;
volatile unsigned long rawEdgesR      = 0;
volatile unsigned long rejectedL      = 0;
volatile unsigned long rejectedR      = 0;
volatile unsigned long short5msL      = 0;  // raw edges with dt < 5000 us
volatile unsigned long short5msR      = 0;
volatile unsigned long lastRawUsL     = 0;
volatile unsigned long lastRawUsR     = 0;
volatile unsigned long minRawDtUsL    = 0xFFFFFFFFUL;
volatile unsigned long minRawDtUsR    = 0xFFFFFFFFUL;
volatile unsigned long minAccDtUsL    = 0xFFFFFFFFUL;
volatile unsigned long minAccDtUsR    = 0xFFFFFFFFUL;

// Section 5 Software Guard breakdown counters
volatile unsigned long guardPwmRejL   = 0;  // blocked because |PWM| < MIN_COUNT_PWM
volatile unsigned long guardPwmRejR   = 0;
volatile unsigned long guardBuzzRejL  = 0;  // blocked by retriggerable quiet-gap (rawDt < debounce)
volatile unsigned long guardBuzzRejR  = 0;
volatile unsigned long guardRateRejL  = 0;  // blocked by >5000 spm physical speed ceiling (accDt < 12ms)
volatile unsigned long guardRateRejR  = 0;

// Zero-signal dropout watchdog flags (latched per run)
bool dropFaultL = false;
bool dropFaultR = false;

// Polled pin state during RUN (detects stuck HIGH vs stuck LOW)
unsigned long pollTotal = 0;
unsigned long pollHighL = 0;
unsigned long pollHighR = 0;

bool running = false;
int curPwmL = 0;
int curPwmR = 0;
unsigned long runStartMs = 0;
unsigned long runDurationMs = 0;
unsigned long lastLogMs = 0;
unsigned long prevSampleMs = 0;
unsigned long prevSampleL = 0;
unsigned long prevSampleR = 0;

char cmdBuf[48];
uint8_t cmdLen = 0;

void isrEncoderLeft() {
  unsigned long now = micros();
  unsigned long rawDt = 0xFFFFFFFFUL;
  if (rawEdgesL > 0) {
    rawDt = now - lastRawUsL;
    if (rawDt < minRawDtUsL) minRawDtUsL = rawDt;
    if (rawDt < 5000UL) short5msL++;
  }
  rawEdgesL++;
  lastRawUsL = now;

  unsigned long accDt = now - lastLeftUs;
  if (guardEnabled) {
    // 1. Breakaway PWM gate: ignore sub-breakaway stall vibration
    if (curPwmAbsL < MIN_COUNT_PWM) {
      guardPwmRejL++;
      rejectedL++;
      return;
    }
    // 2. Retriggerable quiet-gap filter: rejects continuous stall-buzz storms
    if (rawDt < encDebounceUs) {
      guardBuzzRejL++;
      rejectedL++;
      return;
    }
    // 3. Physical speed ceiling (>5000 slits/min -> dt < 12 ms is impossible)
    if (encLeftCount > 0 && accDt < MAX_RATE_MIN_DT_US) {
      guardRateRejL++;
      rejectedL++;
      return;
    }
  } else {
    // Classic V2 baseline: simple non-retriggerable debounce only
    if (encLeftCount > 0 && accDt < encDebounceUs) {
      rejectedL++;
      return;
    }
  }

  if (encLeftCount > 0 && accDt < minAccDtUsL) minAccDtUsL = accDt;
  encLeftCount++;
  lastLeftUs = now;
  lastPulseMsL = millis();
}

void isrEncoderRight() {
  unsigned long now = micros();
  unsigned long rawDt = 0xFFFFFFFFUL;
  if (rawEdgesR > 0) {
    rawDt = now - lastRawUsR;
    if (rawDt < minRawDtUsR) minRawDtUsR = rawDt;
    if (rawDt < 5000UL) short5msR++;
  }
  rawEdgesR++;
  lastRawUsR = now;

  unsigned long accDt = now - lastRightUs;
  if (guardEnabled) {
    if (curPwmAbsR < MIN_COUNT_PWM) {
      guardPwmRejR++;
      rejectedR++;
      return;
    }
    if (rawDt < encDebounceUs) {
      guardBuzzRejR++;
      rejectedR++;
      return;
    }
    if (encRightCount > 0 && accDt < MAX_RATE_MIN_DT_US) {
      guardRateRejR++;
      rejectedR++;
      return;
    }
  } else {
    if (encRightCount > 0 && accDt < encDebounceUs) {
      rejectedR++;
      return;
    }
  }

  if (encRightCount > 0 && accDt < minAccDtUsR) minAccDtUsR = accDt;
  encRightCount++;
  lastRightUs = now;
  lastPulseMsR = millis();
}

void setMotorRaw(uint8_t pinFwd, uint8_t pinRev, int pwm) {
  pwm = constrain(pwm, -MAX_PWM, MAX_PWM);
  if (pwm > 0) {
    analogWrite(pinFwd, pwm);
    digitalWrite(pinRev, LOW);
  } else if (pwm < 0) {
    digitalWrite(pinFwd, LOW);
    analogWrite(pinRev, -pwm);
  } else {
    digitalWrite(pinFwd, LOW);
    digitalWrite(pinRev, LOW);
  }
}

void driveRaw(int pwmL, int pwmR) {
  curPwmL = constrain(pwmL, -MAX_PWM, MAX_PWM);
  curPwmR = constrain(pwmR, -MAX_PWM, MAX_PWM);
  curPwmAbsL = (uint8_t)abs(curPwmL);
  curPwmAbsR = (uint8_t)abs(curPwmR);
  setMotorRaw(LEFT_IN1, LEFT_IN2, curPwmL);
  setMotorRaw(RIGHT_IN3, RIGHT_IN4, curPwmR);
}

void stopAndBrake() {
  curPwmAbsL = 0;
  curPwmAbsR = 0;
  digitalWrite(LEFT_IN1, HIGH);
  digitalWrite(LEFT_IN2, HIGH);
  digitalWrite(RIGHT_IN3, HIGH);
  digitalWrite(RIGHT_IN4, HIGH);
  delay(80);
  driveRaw(0, 0);
}

void readEncoders(unsigned long &outL, unsigned long &outR) {
  noInterrupts();
  outL = encLeftCount;
  outR = encRightCount;
  interrupts();
}

void resetEncoders() {
  unsigned long nowMs = millis();
  noInterrupts();
  encLeftCount  = 0;
  encRightCount = 0;
  lastLeftUs    = 0;
  lastRightUs   = 0;
  lastPulseMsL  = nowMs;
  lastPulseMsR  = nowMs;
  rawEdgesL     = 0;
  rawEdgesR     = 0;
  rejectedL     = 0;
  rejectedR     = 0;
  short5msL     = 0;
  short5msR     = 0;
  lastRawUsL    = 0;
  lastRawUsR    = 0;
  minRawDtUsL   = 0xFFFFFFFFUL;
  minRawDtUsR   = 0xFFFFFFFFUL;
  minAccDtUsL   = 0xFFFFFFFFUL;
  minAccDtUsR   = 0xFFFFFFFFUL;
  guardPwmRejL  = 0;
  guardPwmRejR  = 0;
  guardBuzzRejL = 0;
  guardBuzzRejR = 0;
  guardRateRejL = 0;
  guardRateRejR = 0;
  interrupts();
  dropFaultL = false;
  dropFaultR = false;
  pollTotal = 0;
  pollHighL = 0;
  pollHighR = 0;
  prevSampleL = 0;
  prevSampleR = 0;
  prevSampleMs = nowMs;
}

void emitSample(const char *stateTag) {
  unsigned long now = millis();
  unsigned long pl = 0, pr = 0;
  readEncoders(pl, pr);

  unsigned long dtMs = now - prevSampleMs;
  float spmL = 0.0f;
  float spmR = 0.0f;
  if (dtMs > 0) {
    spmL = ((float)(pl - prevSampleL) * 60000.0f) / (float)dtMs;
    spmR = ((float)(pr - prevSampleR) * 60000.0f) / (float)dtMs;
  }
  prevSampleMs = now;
  prevSampleL = pl;
  prevSampleR = pr;

  Serial.print("CAL,T=");       Serial.print(now);
  Serial.print(",STATE=");      Serial.print(stateTag);
  Serial.print(",PWM_L=");      Serial.print(curPwmL);
  Serial.print(",PWM_R=");      Serial.print(curPwmR);
  Serial.print(",PL=");         Serial.print(pl);
  Serial.print(",PR=");         Serial.print(pr);
  Serial.print(",SPM_L=");      Serial.print(spmL, 1);
  Serial.print(",SPM_R=");      Serial.println(spmR, 1);
}

void emitDiag(unsigned long debUs,
              unsigned long rawL, unsigned long rejL, unsigned long shL,
              unsigned long minRawL, unsigned long minAccL, float hiPctL,
              unsigned long rawR, unsigned long rejR, unsigned long shR,
              unsigned long minRawR, unsigned long minAccR, float hiPctR) {
  Serial.print("DIAG,DEB_US=");   Serial.print(debUs);
  Serial.print(",RAW_L=");        Serial.print(rawL);
  Serial.print(",REJ_L=");        Serial.print(rejL);
  Serial.print(",SHORT5_L=");     Serial.print(shL);
  Serial.print(",MIN_RAW_L=");    Serial.print(minRawL == 0xFFFFFFFFUL ? 0UL : minRawL);
  Serial.print(",MIN_ACC_L=");    Serial.print(minAccL == 0xFFFFFFFFUL ? 0UL : minAccL);
  Serial.print(",HI_PCT_L=");     Serial.print(hiPctL, 1);
  Serial.print(",RAW_R=");        Serial.print(rawR);
  Serial.print(",REJ_R=");        Serial.print(rejR);
  Serial.print(",SHORT5_R=");     Serial.print(shR);
  Serial.print(",MIN_RAW_R=");    Serial.print(minRawR == 0xFFFFFFFFUL ? 0UL : minRawR);
  Serial.print(",MIN_ACC_R=");    Serial.print(minAccR == 0xFFFFFFFFUL ? 0UL : minAccR);
  Serial.print(",HI_PCT_R=");     Serial.println(hiPctR, 1);
}

void emitGuardDiag(bool gOn,
                   unsigned long gPwmL, unsigned long gBuzzL, unsigned long gRateL, bool fDropL,
                   unsigned long gPwmR, unsigned long gBuzzR, unsigned long gRateR, bool fDropR) {
  Serial.print("GUARD_DIAG,G_ON="); Serial.print(gOn ? 1 : 0);
  Serial.print(",GPWM_L=");         Serial.print(gPwmL);
  Serial.print(",GBUZZ_L=");        Serial.print(gBuzzL);
  Serial.print(",GRATE_L=");        Serial.print(gRateL);
  Serial.print(",DROP_L=");         Serial.print(fDropL ? 1 : 0);
  Serial.print(",GPWM_R=");         Serial.print(gPwmR);
  Serial.print(",GBUZZ_R=");        Serial.print(gBuzzR);
  Serial.print(",GRATE_R=");        Serial.print(gRateR);
  Serial.print(",DROP_R=");         Serial.println(fDropR ? 1 : 0);
}

void emitSummary(const char *label, unsigned long elapsedMs, int pwmL, int pwmR,
                 unsigned long pl, unsigned long pr) {
  float spmL = (elapsedMs > 0) ? ((float)pl * 60000.0f / (float)elapsedMs) : 0.0f;
  float spmR = (elapsedMs > 0) ? ((float)pr * 60000.0f / (float)elapsedMs) : 0.0f;

  Serial.print("SUMMARY,LABEL="); Serial.print(label);
  Serial.print(",MS=");           Serial.print(elapsedMs);
  Serial.print(",PWM_L=");        Serial.print(pwmL);
  Serial.print(",PWM_R=");        Serial.print(pwmR);
  Serial.print(",PL=");           Serial.print(pl);
  Serial.print(",PR=");           Serial.print(pr);
  Serial.print(",SPM_L=");        Serial.print(spmL, 1);
  Serial.print(",SPM_R=");        Serial.println(spmR, 1);
}

void stopTest(bool emitSum = true) {
  int lastL = curPwmL;
  int lastR = curPwmR;
  unsigned long elapsed = millis() - runStartMs;
  unsigned long pl, pr, rawL, rawR, rejL, rejR, shL, shR, minRawL, minRawR, minAccL, minAccR, debUs;
  unsigned long gPwmL, gPwmR, gBuzzL, gBuzzR, gRateL, gRateR;
  bool gOn;
  noInterrupts();
  pl = encLeftCount;     pr = encRightCount;
  rawL = rawEdgesL;      rawR = rawEdgesR;
  rejL = rejectedL;      rejR = rejectedR;
  shL = short5msL;       shR = short5msR;
  minRawL = minRawDtUsL; minRawR = minRawDtUsR;
  minAccL = minAccDtUsL; minAccR = minAccDtUsR;
  gPwmL = guardPwmRejL;  gPwmR = guardPwmRejR;
  gBuzzL = guardBuzzRejL; gBuzzR = guardBuzzRejR;
  gRateL = guardRateRejL; gRateR = guardRateRejR;
  debUs = encDebounceUs;
  gOn = guardEnabled;
  interrupts();
  bool fDropL = dropFaultL;
  bool fDropR = dropFaultR;
  float hiPctL = (pollTotal > 0) ? (100.0f * (float)pollHighL / (float)pollTotal) : -1.0f;
  float hiPctR = (pollTotal > 0) ? (100.0f * (float)pollHighR / (float)pollTotal) : -1.0f;

  bool wasRunning = running;
  running = false;
  stopAndBrake();
  if (emitSum && wasRunning) {
    emitDiag(debUs, rawL, rejL, shL, minRawL, minAccL, hiPctL,
             rawR, rejR, shR, minRawR, minAccR, hiPctR);
    emitGuardDiag(gOn, gPwmL, gBuzzL, gRateL, fDropL,
                  gPwmR, gBuzzR, gRateR, fDropR);
    emitSummary("RUN", elapsed, lastL, lastR, pl, pr);
  }
  emitSample("IDLE");
}

void startRun(int pwmL, int pwmR, unsigned long durationMs) {
  resetEncoders();
  runStartMs = millis();
  runDurationMs = durationMs;
  running = true;
  driveRaw(pwmL, pwmR);
  emitSample("RUN");
}

void handleCommand(char *line) {
  while (*line == ' ' || *line == '\t') line++;
  if (*line == '\0') return;

  if (strcasecmp(line, "PING") == 0) {
    Serial.println("PONG,ENC_CAL_V3");
    return;
  }
  if (strcasecmp(line, "PINCHECK") == 0) {
    Serial.print("PINS,D2=");     Serial.print(digitalRead(ENC_LEFT_PIN));
    Serial.print(",D3=");         Serial.print(digitalRead(ENC_RIGHT_PIN));
    Serial.print(",DEB_US=");     Serial.print(encDebounceUs);
    Serial.print(",GUARD=");      Serial.println(guardEnabled ? 1 : 0);
    return;
  }
  if (strncasecmp(line, "DEBOUNCE", 8) == 0 && (line[8] == ' ' || line[8] == '\t')) {
    long us = 5000;
    if (sscanf(line + 8, "%ld", &us) == 1 && us >= 0 && us <= 50000L) {
      noInterrupts();
      encDebounceUs = (unsigned long)us;
      interrupts();
      Serial.print("INFO,DEB_US=");
      Serial.println(encDebounceUs);
      return;
    }
  }
  if (strncasecmp(line, "GUARD", 5) == 0 && (line[5] == ' ' || line[5] == '\t')) {
    const char *arg = line + 6;
    while (*arg == ' ' || *arg == '\t') arg++;
    bool enable = guardEnabled;
    if (strcasecmp(arg, "ON") == 0 || strcmp(arg, "1") == 0) {
      enable = true;
    } else if (strcasecmp(arg, "OFF") == 0 || strcmp(arg, "0") == 0) {
      enable = false;
    } else {
      Serial.print("ERR,BAD_GUARD=");
      Serial.println(arg);
      return;
    }
    noInterrupts();
    guardEnabled = enable;
    interrupts();
    Serial.print("INFO,GUARD=");
    Serial.println(enable ? 1 : 0);
    return;
  }
  if (strcasecmp(line, "S") == 0 || strcasecmp(line, "STOP") == 0) {
    stopTest(true);
    return;
  }
  if (strcasecmp(line, "R") == 0 || strcasecmp(line, "RESET") == 0) {
    stopTest(false);
    resetEncoders();
    emitSample("RESET");
    return;
  }
  if (strcasecmp(line, "STATUS") == 0) {
    emitSample(running ? "RUN" : "IDLE");
    return;
  }
  if (strncasecmp(line, "RUN", 3) == 0 && (line[3] == ' ' || line[3] == '\t')) {
    long a = 0, b = 0, dur = DEFAULT_RUN_MS;
    int parsed = sscanf(line + 3, "%ld %ld %ld", &a, &b, &dur);
    if (parsed == 1) {
      startRun((int)a, (int)a, DEFAULT_RUN_MS);
      return;
    }
    if (parsed >= 2) {
      if (parsed == 2 || dur <= 0) dur = DEFAULT_RUN_MS;
      startRun((int)a, (int)b, (unsigned long)dur);
      return;
    }
  }

  Serial.print("ERR,UNKNOWN_CMD=");
  Serial.println(line);
}

void pollSerialCommands() {
  while (Serial.available() > 0) {
    char c = (char)Serial.read();
    if (c == '\r' || c == '\n') {
      if (cmdLen > 0) {
        cmdBuf[cmdLen] = '\0';
        handleCommand(cmdBuf);
        cmdLen = 0;
      }
    } else if (c >= 32 && c <= 126 && cmdLen < sizeof(cmdBuf) - 1) {
      cmdBuf[cmdLen++] = c;
    }
  }
}

void setup() {
  pinMode(LEFT_IN1, OUTPUT);
  pinMode(LEFT_IN2, OUTPUT);
  pinMode(RIGHT_IN3, OUTPUT);
  pinMode(RIGHT_IN4, OUTPUT);
  driveRaw(0, 0);

  pinMode(ENC_LEFT_PIN, INPUT_PULLUP);
  pinMode(ENC_RIGHT_PIN, INPUT_PULLUP);
  attachInterrupt(digitalPinToInterrupt(ENC_LEFT_PIN), isrEncoderLeft, RISING);
  attachInterrupt(digitalPinToInterrupt(ENC_RIGHT_PIN), isrEncoderRight, RISING);

  Serial.begin(9600);
  prevSampleMs = millis();
  lastLogMs = prevSampleMs;
  Serial.println("INFO,ENC_CAL_V3_READY");
  emitSample("IDLE");
}

void loop() {
  pollSerialCommands();
  unsigned long now = millis();

  if (running) {
    pollTotal++;
    if (digitalRead(ENC_LEFT_PIN)) pollHighL++;
    if (digitalRead(ENC_RIGHT_PIN)) pollHighR++;

    // Zero-signal dropout watchdog (checks active channels >= breakaway PWM)
    if (now - runStartMs >= DROPOUT_WINDOW_MS) {
      unsigned long lpL, lpR;
      noInterrupts();
      lpL = lastPulseMsL;
      lpR = lastPulseMsR;
      interrupts();
      if (curPwmAbsL >= MIN_COUNT_PWM && now >= lpL && (now - lpL >= DROPOUT_WINDOW_MS)) {
        dropFaultL = true;
      }
      if (curPwmAbsR >= MIN_COUNT_PWM && now >= lpR && (now - lpR >= DROPOUT_WINDOW_MS)) {
        dropFaultR = true;
      }
    }

    if (now - runStartMs >= runDurationMs) {
      stopTest(true);
    }
  }

  if (now - lastLogMs >= LOG_INTERVAL_MS) {
    lastLogMs = now;
    if (running) {
      emitSample("RUN");
    } else {
      static uint8_t idleDiv = 0;
      if (++idleDiv >= 10) {
        idleDiv = 0;
        emitSample("IDLE");
      }
    }
  }
}
