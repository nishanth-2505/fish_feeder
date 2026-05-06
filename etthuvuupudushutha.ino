// ─────────────────────────────────────────────────────────────────────────────
//  AquaFeeder ESP32  —  FINAL STABLE VERSION
//  FIXED: Firebase logs (date, time, timestamp)
//  FIXED: Auto schedule non-blocking
// ─────────────────────────────────────────────────────────────────────────────

#include <WiFi.h>
#include <WebServer.h>
#include <Stepper.h>
#include <HTTPClient.h>
#include <time.h>

// ── WiFi ─────────────────────────────────────────────────────────────────────
const char* ssid     = "Nishanth'S S21 FE 5G";
const char* password = "24052405";

WebServer server(80);

// ── Firebase ─────────────────────────────────────────────────────────────────
const char* FIREBASE_PROJECT_ID = "aquafeeder-aa1aa";
const char* FIREBASE_API_KEY    = "AIzaSyBinPxEYwE-vs-MTKCld3E2du9GytTClQg";
const char* FS_COLLECTION       = "feeding_history";

// ── NTP ──────────────────────────────────────────────────────────────────────
const char* ntpServer = "pool.ntp.org";
const long  gmtOffset = 19800;
const int   dstOffset = 0;

// ── Stepper ──────────────────────────────────────────────────────────────────
#define STEPS_PER_REV 2048
#define IN1 13
#define IN2 12
#define IN3 14
#define IN4 27
Stepper feederStepper(STEPS_PER_REV, IN1, IN3, IN2, IN4);

// ── LEDs ─────────────────────────────────────────────────────────────────────
const int powerLED    = 4;
const int lowFoodLED  = 5;
const int intervalLED = 18;

// ── Buttons ──────────────────────────────────────────────────────────────────
const int instantFeedBtn = 32;
const int feed8HrBtn     = 33;
const int feed12HrBtn    = 25;
const int feed24HrBtn    = 26;

// ── Timing ───────────────────────────────────────────────────────────────────
const unsigned long MS_UNIT = 1000UL;

unsigned long feedInterval         = 0;
unsigned long lastFeedTime         = 0;
bool          scheduleActive       = false;
int           currentScheduleHours = 0;

// ── Pending execution ────────────────────────────────────────────────────────
bool   pendingDispense       = false;
String pendingDispenseType   = "";
String pendingDispenseSource = "";

// ── Debounce ─────────────────────────────────────────────────────────────────
unsigned long lastBtnCheck = 0;
const unsigned long DEBOUNCE_MS = 200;

// ─────────────────────────────────────────────────────────────────────────────
void addCORSHeaders() {
  server.sendHeader("Access-Control-Allow-Origin",  "*");
  server.sendHeader("Access-Control-Allow-Methods", "GET, POST, OPTIONS");
  server.sendHeader("Access-Control-Allow-Headers", "Content-Type");
}

// ─────────────────────────────────────────────────────────────────────────────
void setup() {
  Serial.begin(115200);

  pinMode(powerLED,    OUTPUT); digitalWrite(powerLED,    HIGH);
  pinMode(lowFoodLED,  OUTPUT); digitalWrite(lowFoodLED,  LOW);
  pinMode(intervalLED, OUTPUT); digitalWrite(intervalLED, LOW);

  pinMode(instantFeedBtn, INPUT_PULLUP);
  pinMode(feed8HrBtn,     INPUT_PULLUP);
  pinMode(feed12HrBtn,    INPUT_PULLUP);
  pinMode(feed24HrBtn,    INPUT_PULLUP);

  WiFi.begin(ssid, password);
  Serial.print("Connecting to WiFi");
  while (WiFi.status() != WL_CONNECTED) { delay(500); Serial.print("."); }
  Serial.println("\nConnected! IP: " + WiFi.localIP().toString());

  configTime(gmtOffset, dstOffset, ntpServer);

  feederStepper.setSpeed(10);

  server.on("/", HTTP_GET, handleRoot);
  server.on("/status", HTTP_GET, handleStatus);

  server.on("/feedNow", HTTP_GET, []() {
    pendingDispense       = true;
    pendingDispenseType   = "Instant";
    pendingDispenseSource = "UI Button";
    addCORSHeaders();
    server.send(200, "text/plain", "OK");
  });

  server.on("/feed8",  HTTP_GET, []() { handleScheduleRoute(8,  "UI Schedule"); });
  server.on("/feed12", HTTP_GET, []() { handleScheduleRoute(12, "UI Schedule"); });
  server.on("/feed24", HTTP_GET, []() { handleScheduleRoute(24, "UI Schedule"); });

  server.begin();
}

// ─────────────────────────────────────────────────────────────────────────────
void loop() {
  server.handleClient();

  // Execute pending
  if (pendingDispense) {
    pendingDispense = false;
    dispenseFeed(pendingDispenseType, pendingDispenseSource);
  }

  // Buttons
  if (millis() - lastBtnCheck > DEBOUNCE_MS) {
    lastBtnCheck = millis();
    if (digitalRead(instantFeedBtn) == LOW) dispenseFeed("Instant", "Physical Button");
    if (digitalRead(feed8HrBtn)     == LOW) applyScheduleFromButton(8);
    if (digitalRead(feed12HrBtn)    == LOW) applyScheduleFromButton(12);
    if (digitalRead(feed24HrBtn)    == LOW) applyScheduleFromButton(24);
  }

  // AUTO SCHEDULE (NON-BLOCKING)
  if (scheduleActive && feedInterval > 0 && (millis() - lastFeedTime >= feedInterval)) {
    pendingDispense       = true;
    pendingDispenseType   = "Scheduled";
    pendingDispenseSource = "ESP32 Auto";
  }
}

// ─────────────────────────────────────────────────────────────────────────────
void handleRoot() {
  addCORSHeaders();
  server.send(200, "text/plain", "AquaFeeder Running");
}

void handleStatus() {
  addCORSHeaders();
  server.send(200, "application/json", "{\"status\":\"ok\"}");
}

// ─────────────────────────────────────────────────────────────────────────────
void handleScheduleRoute(int hours, String source) {
  currentScheduleHours = hours;
  feedInterval         = (unsigned long)hours * MS_UNIT;
  lastFeedTime         = millis();
  scheduleActive       = true;
  logToFirebase("Scheduled", source);
  addCORSHeaders();
  server.send(200, "text/plain", "OK");
}

void applyScheduleFromButton(int hours) {
  currentScheduleHours = hours;
  feedInterval         = (unsigned long)hours * MS_UNIT;
  lastFeedTime         = millis();
  scheduleActive       = true;
  logToFirebase("Scheduled", "Physical Button");
}

// ─────────────────────────────────────────────────────────────────────────────
void dispenseFeed(String eventType, String source) {
  rotateStepper();
  lastFeedTime = millis();
  logToFirebase(eventType, source);
}

// ─────────────────────────────────────────────────────────────────────────────
void rotateStepper() {
  feederStepper.step(900);
  yield();
  delay(500);
  feederStepper.step(-900);
  yield();
}

// ─────────────────────────────────────────────────────────────────────────────
void logToFirebase(String eventType, String source) {

  if (WiFi.status() != WL_CONNECTED) return;

  struct tm ti;
  String dateStr = "unknown", timeStr = "unknown";
  long epochMs = millis();

  if (getLocalTime(&ti)) {
    char d[12], t[9];
    strftime(d, sizeof(d), "%m/%d/%Y", &ti);
    strftime(t, sizeof(t), "%H:%M:%S", &ti);
    dateStr = d;
    timeStr = t;

    time_t now;
    time(&now);
    epochMs = (long)now * 1000L;
  }

  String url = String("https://firestore.googleapis.com/v1/projects/")
    + FIREBASE_PROJECT_ID + "/databases/(default)/documents/"
    + FS_COLLECTION + "?key=" + FIREBASE_API_KEY;

  String body = "{\"fields\":{"
    "\"event\":{\"stringValue\":\"" + eventType + "\"},"
    "\"source\":{\"stringValue\":\"" + source + "\"},"
    "\"date\":{\"stringValue\":\"" + dateStr + "\"},"
    "\"time\":{\"stringValue\":\"" + timeStr + "\"},"
    "\"timestamp\":{\"integerValue\":\"" + String(epochMs) + "\"}"
  "}}";

  HTTPClient http;
  http.begin(url);
  http.addHeader("Content-Type", "application/json");

  int code = http.POST(body);

  Serial.print("[FB] Code: ");
  Serial.println(code);

  if (code > 0) {
    String response = http.getString();
    Serial.println("[FB] Response: " + response);
  }

  http.end();
}