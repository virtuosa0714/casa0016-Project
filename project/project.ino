#include <Wire.h>
#include <LiquidCrystal_I2C.h>
#include <DHT.h>
#include <Adafruit_NeoPixel.h>
#include <Adafruit_SGP30.h>

// --- Configuration Parameters ---

// DHT22 Configuration
#define DHTPIN 6
#define DHTTYPE DHT22
DHT dht(DHTPIN, DHTTYPE);

// SGP30 Object
Adafruit_SGP30 sgp;

// LCD I2C Configuration
#define LCD_ADDRESS 0x27       
#define LCD_COLS 20            
#define LCD_ROWS 4
LiquidCrystal_I2C lcd(LCD_ADDRESS, LCD_COLS, LCD_ROWS);

// --- Rotary Encoder Configuration ---
#define ROTARY_DT 3
#define ROTARY_CLK 4
#define ROTARY_SW 2

// --- LED Strip Configuration ---
#define LED_PIN 7
// *******************************************************
// ********** Keep at your actual 8 LEDs *****************
#define LED_COUNT 8            
// *******************************************************
Adafruit_NeoPixel strip(LED_COUNT, LED_PIN, NEO_GRB + NEO_KHZ800);

// --- State and Variables ---
// 0: Temp, 1: Humid, 2: TVOC, 3: eCO2
volatile int displayMode = 0; 
int lastCLK = HIGH;

volatile bool lcdOn = true;
int lastSwitchState = HIGH;
long lastDebounceTime = 0;
const long debounceDelay = 50;

// Timer Interval
unsigned long previousMillis = 0;
const long interval = 2000;

// Data Storage
float currentHumidity = 0.0;
float currentTemp_c = 0.0;
uint16_t currentTVOC = 0;
uint16_t currentECO2 = 400; // eCO2 default baseline is usually 400

// --- LED Visualization Range Configuration ---

// Mode 0: Temp (20-30C, Green->Red)
const float TEMP_MIN = 20.0; 
const float TEMP_MAX = 30.0;
const uint32_t COL_TEMP_START = 0x00FF00; // Green
const uint32_t COL_TEMP_END   = 0xFF0000; // Red

// Mode 1: Humid (40%-100%, Blue->Pink)
const float HUMID_MIN = 40.0;
const float HUMID_MAX = 100.0;
const uint32_t COL_HUMID_START = 0x0000FF; // Blue
const uint32_t COL_HUMID_END   = 0xFF00FF; // Pink/Magenta

// Mode 2: TVOC (0-250ppb, Green->Red)
const float TVOC_MIN = 0;   
const float TVOC_MAX = 250; 
const uint32_t COL_TVOC_START = 0x00FF00; // Green
const uint32_t COL_TVOC_END   = 0xFF0000; // Red

// Mode 3: eCO2 (400-1500ppm, Green->Red)
const float ECO2_MIN = 400.0;
const float ECO2_MAX = 1500.0;
const uint32_t COL_ECO2_START = 0x00FF00; // Green (Good Air)
const uint32_t COL_ECO2_END   = 0xFF0000; // Red (Bad Air)

// --- Function Declarations ---
void initializeSGP30();
void readAllSensorData(); 
void updateLCDDisplay(bool clearScreen);
void handleRotaryEncoder();
void handleRotarySwitch();
void updateLEDStrip();
uint32_t getGradientColor(float ratio, uint32_t colorStart, uint32_t colorEnd);

void setup() {
  Serial.begin(115200);
  
  // 1. Initialize LCD
  lcd.init();
  lcd.backlight();
  lcd.setCursor(0, 0);
  lcd.print("Sensor Station Init"); 
  lcd.setCursor(0, 1);
  lcd.print("LCD Address: 0x27");
  
  // 2. Initialize DHT22
  dht.begin();
  
  // 3. Initialize SGP30
  initializeSGP30();
  
  // 4. Initialize Rotary Encoder Pins
  pinMode(ROTARY_DT, INPUT_PULLUP);
  pinMode(ROTARY_CLK, INPUT_PULLUP);
  pinMode(ROTARY_SW, INPUT_PULLUP); 
  lastCLK = digitalRead(ROTARY_CLK);

  // 5. Initialize LED Strip
  strip.begin();
  strip.setBrightness(20); 
  strip.show(); 
  
  // Initial data read and display update
  readAllSensorData(); 
  updateLCDDisplay(true);
}

void loop() {
  // 1. Handle rotary input in real-time
  handleRotaryEncoder(); 
  handleRotarySwitch();  

  // 2. Periodically read all sensor data and update display
  unsigned long currentMillis = millis();
  if (currentMillis - previousMillis >= interval) {
    previousMillis = currentMillis;

    readAllSensorData(); 
    
    if (lcdOn) {
      updateLCDDisplay(false); 
      updateLEDStrip(); 
    }
  }
}

// --- Core Function Implementation ---

void initializeSGP30() {
  if (!sgp.begin()){
    Serial.println("SGP30 not found. Check wiring!");
    lcd.setCursor(0, 0);
    lcd.print("SGP30 Error!        ");
    lcd.setCursor(0, 1);
    lcd.print("Check Wiring...     ");
    delay(5000); 
    lcd.clear();
  } else {
    uint16_t eco2_base, tvoc_base; 
    sgp.getIAQBaseline(&eco2_base, &tvoc_base); 
    Serial.println("SGP30 found and initialized.");
  }
}

void readAllSensorData() {
  currentHumidity = dht.readHumidity();
  currentTemp_c = dht.readTemperature();

  if (sgp.IAQmeasure()) {
    currentTVOC = sgp.TVOC;
    currentECO2 = sgp.eCO2;
  }
  
  if (isnan(currentHumidity) || isnan(currentTemp_c)) {
    Serial.println("Error: DHT22 read failed!");
  } else {
    Serial.print("T/H: "); Serial.print(currentTemp_c); Serial.print(" C / "); Serial.print(currentHumidity); Serial.print(" % | ");
    Serial.print("TVOC/eCO2: "); Serial.print(currentTVOC); Serial.print(" ppb / "); Serial.print(currentECO2); Serial.println(" ppm");
  }
}

void updateLCDDisplay(bool clearScreen) {
  if (clearScreen) {
      lcd.clear();
  }
  
  if (isnan(currentTemp_c) || !sgp.IAQmeasure()) {
    lcd.setCursor(0, 0);
    lcd.print("Sensor Data Failed! ");
    return;
  }
  
  lcd.setCursor(0, 1); lcd.print("                    "); 
  lcd.setCursor(0, 3); lcd.print("                    "); 

  switch (displayMode) {
    case 0: // Temp
      lcd.setCursor(0, 0); 
      lcd.print("--- Temperature ----"); 
      lcd.setCursor(0, 2); 
      lcd.print(currentTemp_c, 1); 
      lcd.print(" C (20-30 G->R)     "); 
      break;
      
    case 1: // Humidity
      lcd.setCursor(0, 0); 
      lcd.print("----- Humidity -----"); 
      lcd.setCursor(0, 2); 
      lcd.print(currentHumidity, 0); 
      lcd.print(" % (40-100 B->P)    ");
      break;

    case 2: // TVOC
      lcd.setCursor(0, 0); 
      lcd.print("------ TVOC ------"); 
      lcd.setCursor(0, 2); 
      lcd.print(currentTVOC); 
      lcd.print(" ppb (0-250 G->R)   "); 
      break;
      
    case 3: // eCO2
      lcd.setCursor(0, 0); 
      lcd.print("------ eCO2 ------"); 
      lcd.setCursor(0, 2); 
      lcd.print(currentECO2); 
      // *** Mod: Display unique eCO2 range ***
      lcd.print("ppm(400-1500G->R)"); 
      break;
  }
}

void handleRotaryEncoder() {
    int newCLK = digitalRead(ROTARY_CLK);
    if (newCLK != lastCLK) {
        if (newCLK == LOW) {
            int newDT = digitalRead(ROTARY_DT);
            if (newDT == LOW) { 
                displayMode = (displayMode + 1) % 4;
            } else { 
                displayMode = (displayMode + 3) % 4; 
            }

            if (lcdOn) {
                updateLCDDisplay(true);
                updateLEDStrip(); 
            }
        }
        lastCLK = newCLK; 
    }
}

void handleRotarySwitch() {
    int reading = digitalRead(ROTARY_SW);
    if (reading != lastSwitchState) {
        lastDebounceTime = millis();
    }
    if ((millis() - lastDebounceTime) > debounceDelay) {
        if (reading != lastSwitchState) {
            lastSwitchState = reading; 
            if (lastSwitchState == LOW) {
                lcdOn = !lcdOn;
                if (lcdOn) {
                    lcd.backlight();
                    lcd.display();
                    updateLEDStrip(); 
                    updateLCDDisplay(true); 
                } else {
                    lcd.noBacklight();
                    lcd.noDisplay();
                    strip.clear(); 
                    strip.show(); 
                }
            }
        }
    }
}

// ==========================================
// ============ Generic Progress Bar LED Logic ===========
// ==========================================

void updateLEDStrip() {
  strip.clear(); 

  // 1. Define variables
  float currentVal = 0;
  float minVal = 0;
  float maxVal = 100;
  uint32_t colorStart = 0;
  uint32_t colorEnd = 0;

  // 2. Assign values based on mode
  switch (displayMode) {
    case 0: // Temp
      currentVal = currentTemp_c;
      minVal = TEMP_MIN;
      maxVal = TEMP_MAX;
      colorStart = COL_TEMP_START;
      colorEnd   = COL_TEMP_END;
      break;

    case 1: // Humidity
      currentVal = currentHumidity;
      minVal = HUMID_MIN;
      maxVal = HUMID_MAX;
      colorStart = COL_HUMID_START;
      colorEnd   = COL_HUMID_END;
      break;

    case 2: // TVOC
      currentVal = (float)currentTVOC;
      minVal = TVOC_MIN;
      maxVal = TVOC_MAX;
      colorStart = COL_TVOC_START;
      colorEnd   = COL_TVOC_END;
      break;

    case 3: // eCO2 - Logic is now independent
      currentVal = (float)currentECO2;
      minVal = ECO2_MIN;
      maxVal = ECO2_MAX;
      colorStart = COL_ECO2_START;
      colorEnd   = COL_ECO2_END;
      break;
    
    default:
      strip.show();
      return;
  }

  // 3. Generic progress bar calculation logic
  
  float ratio = (currentVal - minVal) / (maxVal - minVal);
  ratio = constrain(ratio, 0.0, 1.0); 

  int numPixelsLit = (int)(ratio * strip.numPixels());
  if (numPixelsLit == 0 && ratio > 0.01) numPixelsLit = 1;

  for (int i = 0; i < strip.numPixels(); i++) {
    
    // Physical reversal
    int physicalIndex = strip.numPixels() - 1 - i;

    if (i < numPixelsLit) {
      float pixelPosRatio = (float)i / (float)(strip.numPixels() - 1);
      if (strip.numPixels() <= 1) pixelPosRatio = 0.0;

      uint32_t color = getGradientColor(pixelPosRatio, colorStart, colorEnd);
      strip.setPixelColor(physicalIndex, color);
    } else {
      strip.setPixelColor(physicalIndex, 0); 
    }
  }
  
  strip.show();
}

/**
 * @brief Generic color interpolation function
 */
uint32_t getGradientColor(float ratio, uint32_t colorStart, uint32_t colorEnd) {
    ratio = constrain(ratio, 0.0, 1.0);
    
    uint8_t r1 = (colorStart >> 16) & 0xFF;
    uint8_t g1 = (colorStart >> 8) & 0xFF;
    uint8_t b1 = colorStart & 0xFF;

    uint8_t r2 = (colorEnd >> 16) & 0xFF;
    uint8_t g2 = (colorEnd >> 8) & 0xFF;
    uint8_t b2 = colorEnd & 0xFF;

    uint8_t r = (uint8_t)(r1 + (r2 - r1) * ratio);
    uint8_t g = (uint8_t)(g1 + (g2 - g1) * ratio);
    uint8_t b = (uint8_t)(b1 + (b2 - b1) * ratio);

    return strip.Color(r, g, b);
}