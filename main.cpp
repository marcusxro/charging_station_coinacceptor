#include <Arduino.h>
#include <EEPROM.h>
#include <elapsedMillis.h>
#include <Wire.h>
#include <Adafruit_SSD1306.h>

const int OLED_WIDTH = 128;
const int OLED_HEIGHT = 64;
#define OLED_SDA 21
#define OLED_SCL 22
Adafruit_SSD1306 display(OLED_WIDTH, OLED_HEIGHT, &Wire, -1);

int totalCoins = 0;         
float totalCredits = 0.0; 
volatile int pulseCount = 0; 
volatile bool coinDetectionActive = false;
volatile unsigned long lastPulseTime = 0;
volatile unsigned long firstPulseTime = 0;

elapsedMillis mainTimer;
elapsedMillis displayTimer;
elapsedMillis buzzerTimer;

const long SECONDS_PER_PESO = 10; 
bool systemActive = false;

const uint8_t COIN_PIN = 19;
const uint8_t RELAY_PIN = 13;
const uint8_t BUZZER_PIN = 12;  

const unsigned long PULSE_TIMEOUT = 500; 
const unsigned long DEBOUNCE_DELAY = 50;  


bool buzzerActive = false;
int buzzerBeeps = 0;
int currentBeep = 0;


int getCoinValueFromPulses(int pulses) {
  Serial.print("Raw pulses detected: ");
  Serial.println(pulses);
  

  if (pulses >= 18 && pulses <= 22) {     
    return 20;
  } else if (pulses >= 8 && pulses <= 12) {  
    return 10;
  } else if (pulses >= 3 && pulses <= 7) { 
    return 5;
  } else if (pulses >= 1 && pulses <= 2) { 
    return 1;
  } else {

    return pulses;
  }
}

void beepBuzzer(int beeps, int beepDuration = 100, int pauseDuration = 100) {
  buzzerActive = true;
  buzzerBeeps = beeps;
  currentBeep = 0;
  buzzerTimer = 0;
  digitalWrite(BUZZER_PIN, HIGH); 
  Serial.print("Buzzer activated: ");
  Serial.print(beeps);
  Serial.println(" beeps");
}

void updateBuzzer() {
  if (!buzzerActive) return;
  
  if (currentBeep < buzzerBeeps * 2) {
    if (buzzerTimer >= 100) {
      buzzerTimer = 0;
      digitalWrite(BUZZER_PIN, !digitalRead(BUZZER_PIN));
      if (digitalRead(BUZZER_PIN) == LOW) {
        currentBeep++;
      }
    }
  } else {
    digitalWrite(BUZZER_PIN, LOW);
    buzzerActive = false;
    Serial.println("Buzzer deactivated");
  }
}

void displayStatus(long timeLeft) {
  display.clearDisplay();
  display.setTextSize(2);
  display.setTextColor(WHITE);
  display.setCursor(0, 0);
  display.print("Time: ");
  display.println(timeLeft);
  
  display.setTextSize(1);
  display.setCursor(0, 25);
  display.print("Credits: P");
  display.println(totalCredits); 
  
  display.setCursor(0, 40);
  if (systemActive) {
    display.print("Status: ACTIVE");
  } else {
    display.print("Status: INSERT COIN");
  }
  
  display.display();
}

void IRAM_ATTR coinISR() {
  unsigned long currentTime = millis();

  if (currentTime - lastPulseTime < DEBOUNCE_DELAY) {
    return;
  }
  
  if (!coinDetectionActive) {
    coinDetectionActive = true;
    pulseCount = 1;
    firstPulseTime = currentTime;
    Serial.println("Coin detection started");
  } else {
    pulseCount++;
    Serial.print("Pulse count: ");
    Serial.println(pulseCount);
  }
  
  lastPulseTime = currentTime;
}

void setup() {
  Serial.begin(9600);
  
  pinMode(COIN_PIN, INPUT_PULLUP);
  attachInterrupt(digitalPinToInterrupt(COIN_PIN), coinISR, FALLING);

  Wire.begin(OLED_SDA, OLED_SCL);
  if(!display.begin(SSD1306_SWITCHCAPVCC, 0x3C)) {
    Serial.println("SSD1306 allocation failed");
    for(;;);
  }
  
  pinMode(RELAY_PIN, OUTPUT);
  pinMode(BUZZER_PIN, OUTPUT);
  digitalWrite(RELAY_PIN, LOW);
  digitalWrite(BUZZER_PIN, LOW);

  Serial.println("Coin timer system started...");
  Serial.println("Pulse-based coin detection system started...");
  Serial.println("Buzzer initialized on GPIO 12");
  Serial.println("Waiting for coins...");
  displayStatus(0);
}

void loop() {
  updateBuzzer();
  if (coinDetectionActive && (millis() - lastPulseTime > PULSE_TIMEOUT)) {
    coinDetectionActive = false;
    
    int coinValue = getCoinValueFromPulses(pulseCount);
    totalCoins++;
    totalCredits += coinValue;
    
    Serial.print("=== COIN DETECTED ===");
    Serial.print(" | Raw pulses: ");
    Serial.print(pulseCount);
    Serial.print(" | Coin value: P");
    Serial.print(coinValue);
    Serial.print(" | Total coins: ");
    Serial.print(totalCoins);
    Serial.print(" | Total credits: P");
    Serial.println(totalCredits);
    
    if (coinValue == 20) {
      beepBuzzer(3);
    } else if (coinValue == 10) {
      beepBuzzer(2); 
    } else if (coinValue == 5) {
      beepBuzzer(1);
    } else {
      beepBuzzer(1);
    }
    
    if (!systemActive) {
      systemActive = true;
      mainTimer = 0;
      displayTimer = 0;
      digitalWrite(RELAY_PIN, HIGH);
      Serial.println("System activated!");
    }
  
    long totalTimeSeconds = (long)(totalCredits * SECONDS_PER_PESO);
    long elapsedSeconds = mainTimer / 1000;
    long remainingSeconds = totalTimeSeconds - elapsedSeconds;
    displayStatus(remainingSeconds > 0 ? remainingSeconds : 0);
    
    pulseCount = 0;
  }


  if (systemActive) {
    long totalTimeSeconds = (long)(totalCredits * SECONDS_PER_PESO);
    
    long elapsedSeconds = mainTimer / 1000;
    
    long remainingSeconds = totalTimeSeconds - elapsedSeconds;
    
    if (displayTimer >= 1000) {
      displayTimer = 0;
      
      Serial.print("Time - Total: ");
      Serial.print(totalTimeSeconds);
      Serial.print("s | Elapsed: ");
      Serial.print(elapsedSeconds);
      Serial.print("s | Remaining: ");
      Serial.print(remainingSeconds);
      Serial.println("s");
      
      displayStatus(remainingSeconds > 0 ? remainingSeconds : 0);
    }
    
    if (remainingSeconds <= 0) {
      Serial.println("Time is up! System deactivated.");
      Serial.print("Session summary - Coins used: ");
      Serial.print(totalCoins);
      Serial.print(" | Credits used: P");
      Serial.println(totalCredits);
      
      beepBuzzer(5);
      
      digitalWrite(RELAY_PIN, LOW);
      systemActive = false;
      totalCoins = 0;
      totalCredits = 0.0;
      displayStatus(0);
    }
  }
}
