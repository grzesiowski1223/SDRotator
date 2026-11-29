#include <Sgp4.h>
#include <Streaming.h>
#include <time.h>
#include <WiFi.h>

// Satellite config (replace TLE with current CelesTrak data when ready)
Sgp4 sat;
char satName[] = "METEOR-M2 4";
char tleLine1[] = "1 59051U 24039A   26330.60223462 -.00000013  00000+0  13910-4 0  9999";
char tleLine2[] = "2 59051  98.7261 288.0371 0008071  63.5511 296.6494 14.22444475142353";
          
// WiFi config
const char* ssid = "";
const char* password = "";

// NTP server config
const char* ntpServer = "pool.ntp.org";
const long gmtOffset_sec = 0;
const int daylightOffset_sec = 3600;

static int mode = 0; // 0 - Normal Operational, 1 - Maintenance mode, 2 - (Planned) SatNOGS może coś kiedyś wymyśle czy coś, 3 - Safe mode (more for debbuging setting it makes the safemode loop)
bool isThrottled = false;
bool cliEnabled = false;

void calibrateExpert() {
  // niepojem, trzeba czekać na silniczki
}

void maintenanceMode() {
  static int wasrun = 0;

  if (wasrun == 0) {
    Serial.println("WARNING: Maintenance Mode is Activated, all user actions are reset."); Serial.println("");
    wasrun = wasrun + 1;
  }

  calibrateExpert();
}

void calibrateUserland() {
  // tutaj tak samo jak w calibrateExpert()
}

void onWiFiEvent(WiFiEvent_t event, WiFiEventInfo_t info) {
  if (event == ARDUINO_EVENT_WIFI_STA_DISCONNECTED) {
    Serial.print("Wi-Fi disconnected, reason: ");
    Serial.println(info.wifi_sta_disconnected.reason);
  }
}

void syncTimeNTP() {
  configTime(gmtOffset_sec, daylightOffset_sec, ntpServer);
  Serial.print("Syncing NTP time");

  time_t now = time(nullptr);
  unsigned long start = millis();
  while (now < 1700000000 && millis() - start < 15000) {
    delay(500);
    Serial.print(".");
    now = time(nullptr);
  }

  if (now >= 1700000000) {
    Serial.print("\nTime synced! UNIX: ");
    Serial.println(now);
  } else {
    Serial.println("\nNTP sync timed out.");
    Serial.println(WiFi.localIP());
  }
}

bool safePowerApplied = false;

void applyThrottlePower() {
  float temp_c = temperatureRead();
  if (safePowerApplied) return; // Already applied, do not repeat in loop()

  setCpuFrequencyMhz(80);
  Serial.println("Setting CPU frequency to 80MHz.");

  WiFi.setSleep(WIFI_PS_MIN_MODEM);
  Serial.println("Using Minimal WiFi Mode.");

  safePowerApplied = true;
}

void restoreNormalPower() {
  if (!safePowerApplied) return; // Already normal, do not repeat in loop()

  setCpuFrequencyMhz(240); // Default ESP32 frequency
  WiFi.setSleep(false);     // Or WIFI_PS_NONE
  Serial.println("Restored normal CPU frequency and Wi-Fi sleep mode.");

  safePowerApplied = false;
}

void safeMode() {
  static bool announced = false;
  if (!announced) {
    Serial.println("\nEntering Safe Mode...\n");
    announced = true;
  }
  applyThrottlePower();
}

void throttleProtection() {
  float temp_c = temperatureRead();

  if (temp_c >= 70.00 && !isThrottled) {
    Serial.println("Thermal Protection Tripped. Oh great heavens CPU overheating!");
    isThrottled = true;
  } else if (temp_c <= 60.00 && isThrottled) {
    Serial.println("CPU cooled down. Exiting thermal throttle.");
    isThrottled = false;
    if (mode != 3) {    Serial.println(WiFi.localIP());
      restoreNormalPower();
    }
  }

  if (isThrottled) {
    safeMode();
  }
}
void sateliteTrack() {
  time_t t = time(nullptr);
  if (t < 1700000000) {
    Serial.println("System time not set yet");
    return;
  }

  unsigned long now = static_cast<unsigned long>(t);
  sat.findsat(now);
  
  //float temp_c = temperatureRead();
  //Serial << "UNIX Time: " << now << " | Az: " << sat.satAz << " st." << " | El: " << sat.satEl << " st." << " Current Target: " << satName << "     [\/] CPU Temp: " << temp_c << " °C" << endl;
}

// TODO: Refactor WiFi code, I feel like it can be done better
void connectWiFiWithReset() {
  WiFi.onEvent(onWiFiEvent);
  WiFi.persistent(false);
  WiFi.setAutoReconnect(false);

  WiFi.mode(WIFI_STA);
  WiFi.disconnect(true, true);
  delay(500);

  WiFi.setSleep(false);
  WiFi.setTxPower(WIFI_POWER_8_5dBm);

  Serial.print("Connecting to ");
  Serial.println(ssid);
  WiFi.begin(ssid, password);

  unsigned long startAttempt = millis();
  while (WiFi.status() != WL_CONNECTED && millis() - startAttempt < 15000) {
    delay(500);
    Serial.print(".");
  }

  if (WiFi.status() == WL_CONNECTED) {
    Serial.println("\nConnected!");
    Serial.print("IP address: ");
    Serial.println(WiFi.localIP());
    syncTimeNTP();
  } else {
    Serial.print("\nFailed to connect. Status: ");
    Serial.println(WiFi.status());
  }
}
// ------------------------------------------------------------------------------

String cliBuffer = "";

void printPrompt() {
  Serial.print("\rCLI> ");
}

void commandUserInterface() {
  if (!cliEnabled || Serial.available() == 0) {
    return;
  }

  while (Serial.available() > 0) {
    char c = static_cast<char>(Serial.read());

    if (c == '\r' || c == '\n') {
      Serial.print("\r\n");
      String command = cliBuffer;
      cliBuffer = "";
      command.trim();

      if (command.length() == 0) {
        printPrompt();
        return;
      }

      if (command == "?") {
        Serial.println("List of usable commands:");
        Serial.println("  ?         - shows this command list");
        Serial.println("  telemetry - shows UNIX time, Azimuth, Elevation, target satellite, and ESP32-S3 CPU temp");
        Serial.println("  mset - set operating modes for guidance check documentation");
        Serial.println("  calibrate - calibrate the rotors (User mode calibration)"); // planned 
        if (mode == 1) {
          Serial.println("List of usable Maintainance commands");
          Serial.println("  powercalibrate - calibrate the rotors (Super user mode calibration)"); // 
          Serial.println("  disablerotors - disables any rotor movement");                         // planned commands
          Serial.println("  enablerotors - enables any rotor movement");                           // 
        }
        printPrompt();
      } else if (command == "telemetry") {
        float temp_c = temperatureRead();
        time_t currentUnixTime = time(nullptr);

        Serial << "UNIX Time: " << static_cast<long long>(currentUnixTime)<< " | Az: " << sat.satAz << " deg"<< " | El: " << sat.satEl << " deg" << " | Current Target: " << satName << " | CPU Temp: " << temp_c << " C" << endl;

        if (currentUnixTime < 1700000000) {
          Serial.println("Warning: System clock may not be NTP-synced yet.");
        }

        printPrompt();
      } else if (command == "mset") {
        // todo
      } else {
        Serial << "Unknown command: " << command << endl;
        printPrompt();
      }
      return;
    }

    if (c == 8 || c == 127) {
      if (cliBuffer.length() > 0) {
        cliBuffer.remove(cliBuffer.length() - 1);
        Serial.print("\b \b");
      }
      continue;
    }

    if (static_cast<unsigned char>(c) < 32 && c != '\t') {
      continue;
    }

    if (cliBuffer.length() < 128) {
      cliBuffer += c;
      Serial.print(c);
    }
  }
}

void setup() {
  Serial.begin(115200);
  delay(500);

  connectWiFiWithReset();
  cliEnabled = true;

  sat.site(LAT, LONG, ALT); //set site latitude[°], longitude[°] and altitude[m]
  sat.init(satName, tleLine1, tleLine2);
}

void loop() {
  static int lastMode = -1;
  if (mode != lastMode) {
    if (lastMode == 3 && mode != 3 && !isThrottled) {
      restoreNormalPower();
    }
    lastMode = mode;
  }

  throttleProtection();

  if (mode == 1) {
    maintenanceMode();
    delay(2000);
  } else if (mode == 2) {
    // Place for mode 2
    delay(500);
  } else if (mode == 3) {
    safeMode();
    delay(500);
  } else {
    sateliteTrack();
    delay(2000);
  }

  commandUserInterface();
}
