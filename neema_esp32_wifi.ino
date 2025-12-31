/*
 * Neema ESP32 WiFi - Google Assistant Controlled Stepper Motor Blinds
 *
 * Control your window blinds with voice commands via Google Assistant!
 * "Ok Google, open the blinds"
 * "Ok Google, close the blinds"
 * "Ok Google, set blinds to 50%"
 *
 * HARDWARE:
 * - Arduino Nano ESP32-S3
 * - Stepperonline 17HS19-2004S1 NEMA 17 stepper (2.0A, 59Ncm torque)
 * - Pololu DRV8825 stepper driver
 * - 12V battery power
 *
 * IMPORTANT - ESP32-S3 uses 3.3V logic (NOT 5V!)
 * - DRV8825 VDD to 3.3V (not 5V)
 * - DRV8825 M0, M1, M2 to 3.3V for 1/32 microstepping
 *
 * Wiring:
 * - DRV8825 STEP pin to GPIO3 (D3)
 * - DRV8825 DIR pin to GPIO2 (D2)
 * - DRV8825 ENABLE pin to GPIO4 (D4)
 * - DRV8825 VDD to 3.3V (logic power)
 * - DRV8825 M0, M1, M2 to 3.3V for 1/32 microstepping
 * - DRV8825 VMOT to 12V battery positive
 * - DRV8825 GND to battery negative AND ESP32 GND (common ground!)
 * - Connect motor coils to DRV8825 A1, A2, B1, B2
 * - ESP32 VIN to 12V or USB-C for power
 */

#include <WiFi.h>
#include <SinricPro.h>
#include <SinricProBlinds.h>
#include <AccelStepper.h>

// WiFi Credentials
#define WIFI_SSID "Frontier2211_EXT"
#define WIFI_PASS "ChairNotebook8146"

// Sinric Pro Credentials
#define APP_KEY "c831c095-31d4-4e84-b3bf-d106f03d105f"
#define APP_SECRET "a1fc1d88-819d-4baa-998e-3cd05d0ab9d3-cf2a9653-a68f-4ab1-9852-85c0d2c84edc"
#define BLINDS_ID "694f82666ebb39d664d5169d"

// Pin definitions (ESP32-S3 pins)
const int STEP_PIN = 3;           // Step pulse pin (GPIO3 / D3)
const int DIR_PIN = 2;            // Direction pin (GPIO2 / D2)
const int ENABLE_PIN = 4;         // Enable pin (GPIO4 / D4)

// Stepper motor configuration
const int STEPS_PER_REVOLUTION = 200;  // 17HS19-2004S1: 1.8° per step = 200 steps/rev
const int MICROSTEPS = 32;             // DRV8825 with M0,M1,M2 HIGH = 1/32 microstepping
const int TOTAL_STEPS = STEPS_PER_REVOLUTION * MICROSTEPS;  // 6400 steps per revolution

// Motion parameters
const int MAX_SPEED = 2000;        // Maximum steps per second
const int ACCELERATION = 1000;     // Steps per second^2

// Blinds-specific configuration
const int ROTATION_RANGE = TOTAL_STEPS * 8;  // 8 full revolutions (2880°) for flaps

// Initialize stepper with DRIVER interface (step, direction pins)
AccelStepper stepper(AccelStepper::DRIVER, STEP_PIN, DIR_PIN);

// Current blinds position (0-100%)
int currentPosition = 0;

// Sinric Pro callback: Handle position commands from Google Assistant
bool onRangeValue(const String &deviceId, int &position) {
  Serial.printf("Google Assistant requested position: %d%%\n", position);

  // Convert percentage (0-100) to stepper steps (0-ROTATION_RANGE)
  long targetSteps = map(position, 0, 100, 0, ROTATION_RANGE);

  stepper.moveTo(targetSteps);
  currentPosition = position;

  Serial.printf("Moving to %d steps (%d%%)\n", targetSteps, position);

  return true; // Success
}

// Sinric Pro callback: Report current position
bool onAdjustRangeValue(const String &deviceId, int &positionDelta) {
  // Adjust position by delta (e.g., "Ok Google, increase blinds by 20%")
  int newPosition = currentPosition + positionDelta;
  newPosition = constrain(newPosition, 0, 100);

  Serial.printf("Adjusting position by %d%% (from %d%% to %d%%)\n",
                positionDelta, currentPosition, newPosition);

  return onRangeValue(deviceId, newPosition);
}

void setupWiFi() {
  Serial.print("Connecting to WiFi");
  WiFi.begin(WIFI_SSID, WIFI_PASS);

  while (WiFi.status() != WL_CONNECTED) {
    Serial.print(".");
    delay(500);
  }

  Serial.println();
  Serial.print("Connected! IP address: ");
  Serial.println(WiFi.localIP());
}

void setupSinricPro() {
  // Get the blinds device
  SinricProBlinds &myBlinds = SinricPro[BLINDS_ID];

  // Register callbacks for voice commands
  myBlinds.onRangeValue(onRangeValue);
  myBlinds.onAdjustRangeValue(onAdjustRangeValue);

  // Initialize SinricPro
  SinricPro.begin(APP_KEY, APP_SECRET);
  SinricPro.restoreDeviceStates(true); // Restore last position after reboot

  Serial.println("Sinric Pro connected!");
  Serial.println("You can now control blinds with Google Assistant:");
  Serial.println("  'Ok Google, open the blinds'");
  Serial.println("  'Ok Google, close the blinds'");
  Serial.println("  'Ok Google, set blinds to 50%'");
}

void setup() {
  Serial.begin(115200);
  delay(1000);

  Serial.println("==================================================");
  Serial.println("Neema ESP32 WiFi - Google Assistant Blinds Control");
  Serial.println("==================================================");

  // Configure enable pin
  if (ENABLE_PIN >= 0) {
    pinMode(ENABLE_PIN, OUTPUT);
    digitalWrite(ENABLE_PIN, LOW);  // Enable driver (active LOW)
  }

  // Configure stepper motor
  stepper.setMaxSpeed(MAX_SPEED);
  stepper.setAcceleration(ACCELERATION);
  stepper.setCurrentPosition(0);  // Start at 0%

  Serial.println("Motor initialized");
  Serial.print("Steps per revolution: ");
  Serial.println(TOTAL_STEPS);
  Serial.print("Rotation range: ");
  Serial.print(ROTATION_RANGE);
  Serial.println(" steps (180 degrees)");

  // Connect to WiFi
  setupWiFi();

  // Connect to Sinric Pro
  setupSinricPro();

  Serial.println("\nSetup complete! Listening for Google Assistant commands...");
}

void loop() {
  // Handle Sinric Pro events (Google Assistant commands)
  SinricPro.handle();

  // Run the stepper motor (must be called frequently)
  stepper.run();

  // Optional: Print status when motor finishes moving
  static bool wasRunning = false;
  bool isRunning = stepper.distanceToGo() != 0;

  if (wasRunning && !isRunning) {
    Serial.printf("✓ Movement complete! Position: %d%% (%ld steps)\n",
                  currentPosition, stepper.currentPosition());
  }
  wasRunning = isRunning;
}
