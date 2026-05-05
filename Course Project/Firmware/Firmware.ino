#include <LiquidCrystal.h>

// ── Pin definitions ──────────────────────────────────────────────────
#define PIN_TEMP      A0
#define PIN_MOIST     A1
#define PIN_LIGHT_S   A3
#define PIN_BTN_MENU  8
#define PIN_BTN_UP    9
#define PIN_BTN_DN    10
#define PIN_FAN       11
#define PIN_PUMP      12
#define PIN_GROWLIGHT 13

// ── Timing constants ─────────────────────────────────────────────────
#define SCAN_PERIOD_MS   300
#define DEBOUNCE_MS      200
#define SPLASH_MS       1500

// ── Hysteresis constants ─────────────────────────────────────────────
#define HYST_TEMP   1.0f
#define HYST_PCT    3

// ── Setpoint defaults & limits ───────────────────────────────────────
#define SP_TEMP_DEFAULT  30
#define SP_MOIST_DEFAULT 40
#define SP_LIGHT_DEFAULT 30
#define SP_TEMP_MIN   0
#define SP_TEMP_MAX  60
#define SP_PCT_MIN    0
#define SP_PCT_MAX  100
#define SP_TEMP_STEP  1
#define SP_PCT_STEP   5

// ── LCD: RS, EN, D4, D5, D6, D7 ─────────────────────────────────────
LiquidCrystal lcd(2, 3, 4, 5, 6, 7);

// ── Setpoints ────────────────────────────────────────────────────────
int SP_TEMP  = SP_TEMP_DEFAULT;
int SP_MOIST = SP_MOIST_DEFAULT;
int SP_LIGHT = SP_LIGHT_DEFAULT;

// ── Actuator state ───────────────────────────────────────────────────
bool fanOn   = false;
bool pumpOn  = false;
bool lightOn = false;

// ── Menu state (MS_ prefix avoids conflict with DISPLAY macro) ───────
enum MenuState { MS_DISPLAY, MENU_TEMP, MENU_MOIST, MENU_LIGHT };
MenuState menuState = MS_DISPLAY;
bool menuDirty = false;

// ── Debounce ─────────────────────────────────────────────────────────
unsigned long lastDebounce[3] = {0, 0, 0};

bool btnPressed(int index, int pin) {
    if (digitalRead(pin) == LOW) {
        if (millis() - lastDebounce[index] > DEBOUNCE_MS) {
            lastDebounce[index] = millis();
            return true;
        }
    }
    return false;
}

// ── Sensor reading ───────────────────────────────────────────────────
float readTemperature() {
    int raw = analogRead(PIN_TEMP);
    return raw * (500.0f / 1023.0f);
}

int readMoisture() {
    return map(analogRead(PIN_MOIST), 0, 1023, 100, 0);
}

int readLight() {
    return map(analogRead(PIN_LIGHT_S), 0, 1023, 0, 100);
}

// ── Control logic: hysteresis Schmitt trigger ────────────────────────
void runControl(float temp, int moist, int light) {
    if (!fanOn   && temp  > (float)(SP_TEMP)  + HYST_TEMP) fanOn   = true;
    if ( fanOn   && temp  < (float)(SP_TEMP)  - HYST_TEMP) fanOn   = false;

    if (!pumpOn  && moist < SP_MOIST - HYST_PCT)            pumpOn  = true;
    if ( pumpOn  && moist > SP_MOIST + HYST_PCT)            pumpOn  = false;

    if (!lightOn && light < SP_LIGHT - HYST_PCT)            lightOn = true;
    if ( lightOn && light > SP_LIGHT + HYST_PCT)            lightOn = false;

    digitalWrite(PIN_FAN,       fanOn   ? HIGH : LOW);
    digitalWrite(PIN_PUMP,      pumpOn  ? HIGH : LOW);
    digitalWrite(PIN_GROWLIGHT, lightOn ? HIGH : LOW);
}

// ── Display helpers ──────────────────────────────────────────────────
void printW(int val, int w) {
    int digits = (val == 0) ? 1 : 0;
    int tmp = val;
    while (tmp > 0) { digits++; tmp /= 10; }
    for (int i = digits; i < w; i++) lcd.print(' ');
    lcd.print(val);
}

void showSensorData(float temp, int moist, int light) {
    lcd.setCursor(0, 0);
    lcd.print("T:");
    printW((int)temp, 2);
    lcd.print("C M:");
    printW(moist, 3);
    lcd.print('%');

    lcd.setCursor(0, 1);
    lcd.print("L:");
    printW(light, 3);
    lcd.print("% ");
    lcd.print(fanOn   ? 'F' : '-');
    lcd.print(pumpOn  ? 'P' : '-');
    lcd.print(lightOn ? 'G' : '-');
    lcd.print("   ");
}

void showMenuScreen(const char* label, int value, const char* unit) {
    lcd.setCursor(0, 0);
    lcd.print("SET ");
    lcd.print(label);
    lcd.print(":       ");
    lcd.setCursor(0, 1);
    lcd.print("Value: ");
    printW(value, 3);
    lcd.print(unit);
    lcd.print("   ");
}

// ── Menu navigation ──────────────────────────────────────────────────
void handleMenu(bool menuBtn, bool upBtn, bool dnBtn) {
    switch (menuState) {
        case MS_DISPLAY:
            if (menuBtn) { menuState = MENU_TEMP; menuDirty = true; }
            break;

        case MENU_TEMP:
            if (upBtn)   SP_TEMP = constrain(SP_TEMP + SP_TEMP_STEP, SP_TEMP_MIN, SP_TEMP_MAX);
            if (dnBtn)   SP_TEMP = constrain(SP_TEMP - SP_TEMP_STEP, SP_TEMP_MIN, SP_TEMP_MAX);
            if (menuBtn) { menuState = MENU_MOIST; menuDirty = true; }
            showMenuScreen("TEMP", SP_TEMP, "C ");
            break;

        case MENU_MOIST:
            if (upBtn)   SP_MOIST = constrain(SP_MOIST + SP_PCT_STEP, SP_PCT_MIN, SP_PCT_MAX);
            if (dnBtn)   SP_MOIST = constrain(SP_MOIST - SP_PCT_STEP, SP_PCT_MIN, SP_PCT_MAX);
            if (menuBtn) { menuState = MENU_LIGHT; menuDirty = true; }
            showMenuScreen("MOIST", SP_MOIST, "% ");
            break;

        case MENU_LIGHT:
            if (upBtn)   SP_LIGHT = constrain(SP_LIGHT + SP_PCT_STEP, SP_PCT_MIN, SP_PCT_MAX);
            if (dnBtn)   SP_LIGHT = constrain(SP_LIGHT - SP_PCT_STEP, SP_PCT_MIN, SP_PCT_MAX);
            if (menuBtn) { menuState = MS_DISPLAY; menuDirty = true; }
            showMenuScreen("LIGHT", SP_LIGHT, "% ");
            break;
    }
}

// ── Setup ────────────────────────────────────────────────────────────
void setup() {
    // Set outputs LOW before pinMode to prevent power-on glitch
    digitalWrite(PIN_FAN,       LOW);
    digitalWrite(PIN_PUMP,      LOW);
    digitalWrite(PIN_GROWLIGHT, LOW);
    pinMode(PIN_FAN,       OUTPUT);
    pinMode(PIN_PUMP,      OUTPUT);
    pinMode(PIN_GROWLIGHT, OUTPUT);

    pinMode(PIN_BTN_MENU, INPUT_PULLUP);
    pinMode(PIN_BTN_UP,   INPUT_PULLUP);
    pinMode(PIN_BTN_DN,   INPUT_PULLUP);

    lcd.begin(16, 2);
    lcd.print("Greenhouse Ctrl");
    lcd.setCursor(0, 1);
    lcd.print("  Group 6  v1.0");
    delay(SPLASH_MS);
    lcd.clear();
}

// ── Main loop ────────────────────────────────────────────────────────
void loop() {
    // 1. Sense
    float temp  = readTemperature();
    int   moist = readMoisture();
    int   light = readLight();

    // 2. Control (hysteresis applied)
    runControl(temp, moist, light);

    // 3. Read buttons (debounced)
    bool mBtn = btnPressed(0, PIN_BTN_MENU);
    bool uBtn = btnPressed(1, PIN_BTN_UP);
    bool dBtn = btnPressed(2, PIN_BTN_DN);

    // 4. Clear LCD on menu state change
    if (menuDirty) {
        lcd.clear();
        menuDirty = false;
    }

    // 5. Handle menu / update display
    if (menuState == MS_DISPLAY) {
        showSensorData(temp, moist, light);
        if (mBtn) handleMenu(true, false, false);
    } else {
        handleMenu(mBtn, uBtn, dBtn);
    }

    // 6. Scan period delay
    delay(SCAN_PERIOD_MS);
}