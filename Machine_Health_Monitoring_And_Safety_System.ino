#include <ESP8266WiFi.h>
#include <ESP8266WebServer.h>
#include <WebSocketsServer.h>
#include <DHT.h>
#include <Wire.h>
#include <LiquidCrystal_I2C.h>

// ==========================================
// WiFi Credentials
// ==========================================
const char* ssid = "Galaxy A25 5G";
const char* password = "wasi1234";

// ==========================================
// Hardware Pins & Variables
// ==========================================
const int relayPin = 5;       // D1 for Relay (Active-LOW)
#define DHTPIN 4              // D2 for DHT11
#define DHTTYPE DHT11         
const int vibPin = 14;        // D5 for SW-420

LiquidCrystal_I2C lcd(0x27, 16, 2); 
DHT dht(DHTPIN, DHTTYPE);

ESP8266WebServer server(80);
WebSocketsServer webSocket = WebSocketsServer(81);

unsigned long lastUpdate = 0;
bool autoMode = true;         
bool hasVibrated = false;     
bool relayState = false;      

// ==========================================
// Modern Mobile App UI (HTML/CSS/JS/SVG)
// ==========================================
String getHTML() {
  return R"rawliteral(
  <!DOCTYPE html>
  <html lang="en">
  <head>
  <meta charset="UTF-8">
  <meta name="viewport" content="width=device-width, initial-scale=1.0, maximum-scale=1.0, user-scalable=no">
  <title>Machine Health</title>
  <style>
    :root { 
      --bg: #f3f4f6; --card: #ffffff; --text: #1f2937; --muted: #6b7280; 
      --green: #10b981; --green-bg: #d1fae5; 
      --red: #ef4444; --red-bg: #fee2e2; 
      --blue: #3b82f6; --border: #e5e7eb; 
    }
    body { 
      font-family: -apple-system, BlinkMacSystemFont, "Segoe UI", Roboto, sans-serif; 
      background: var(--bg); color: var(--text); margin: 0; padding: 20px; 
      display: flex; justify-content: center; -webkit-tap-highlight-color: transparent; 
    }
    .app { width: 100%; max-width: 400px; display: flex; flex-direction: column; gap: 16px; }
    
    .header { text-align: center; padding: 5px 0 10px 0; }
    .header h1 { margin: 0; font-size: 24px; font-weight: 800; letter-spacing: -0.5px; }
    .header p { margin: 4px 0 0; color: var(--muted); font-size: 14px; }
    
    .card { background: var(--card); border-radius: 24px; padding: 24px; box-shadow: 0 10px 25px -5px rgba(0,0,0,0.05); }
    
    .status-card { display: flex; flex-direction: column; align-items: center; text-align: center; }
    .status-icon { 
      width: 72px; height: 72px; border-radius: 50%; 
      display: flex; align-items: center; justify-content: center; 
      margin-bottom: 16px; transition: 0.3s; 
    }
    .status-icon svg { width: 40px; height: 40px; }
    .status-safe { background: var(--green-bg); color: var(--green); }
    .status-danger { background: var(--red-bg); color: var(--red); }
    
    .status-title { font-size: 24px; font-weight: 700; margin: 0 0 12px 0; }
    .mode-badge { 
      background: var(--bg); color: var(--muted); padding: 6px 14px; 
      border-radius: 20px; font-size: 12px; font-weight: 700; 
      text-transform: uppercase; letter-spacing: 0.5px; 
    }
    
    .metrics { display: grid; grid-template-columns: 1fr 1fr; gap: 16px; }
    .metric { 
      background: var(--card); border-radius: 20px; padding: 20px; 
      box-shadow: 0 4px 6px -1px rgba(0,0,0,0.02); 
      display: flex; flex-direction: column; border: 1px solid var(--border); 
    }
    .metric-head { 
      display: flex; align-items: center; gap: 8px; color: var(--muted); 
      font-size: 14px; font-weight: 600; margin-bottom: 12px; 
    }
    .metric-head svg { width: 20px; height: 20px; color: var(--blue); }
    .metric-val { font-size: 24px; font-weight: 700; }
    
    .text-red { color: var(--red); }
    .text-green { color: var(--green); }
    .vib-text { font-size: 15px; line-height: 1.2; margin-top: 4px; }
    
    .controls { display: flex; flex-direction: column; gap: 12px; background: var(--card); border-radius: 24px; padding: 20px; box-shadow: 0 10px 25px -5px rgba(0,0,0,0.05); }
    .btn { 
      border: none; border-radius: 16px; padding: 16px; font-size: 16px; font-weight: 600; 
      cursor: pointer; display: flex; align-items: center; justify-content: center; gap: 8px; 
      transition: 0.2s; width: 100%; 
    }
    .btn svg { width: 20px; height: 20px; }
    .btn-auto { background: var(--blue); color: white; box-shadow: 0 4px 12px rgba(59, 130, 246, 0.3); }
    .btn-auto:active { transform: scale(0.98); opacity: 0.9; }
    
    .row { display: flex; gap: 12px; }
    .btn-on { background: var(--green-bg); color: var(--green); flex: 1; }
    .btn-off { background: var(--red-bg); color: var(--red); flex: 1; }
    .btn-on:active, .btn-off:active { transform: scale(0.95); }
  </style>
  <script>
    var connection = new WebSocket('ws://' + location.hostname + ':81/');
    
    connection.onmessage = function(event) {
      var data = JSON.parse(event.data);
      
      // Update Temperature
      document.getElementById('tempVal').innerHTML = data.t + ' &deg;C';
      
      // Update Vibration
      var vibBox = document.getElementById('vibVal');
      if (data.v === 1) {
        vibBox.innerHTML = "Abnormal Vibration Detected";
        vibBox.className = "metric-val vib-text text-red";
      } else {
        vibBox.innerHTML = "Stable";
        vibBox.className = "metric-val text-green";
      }
      
      // Update Main System Status
      var iconWrap = document.getElementById('iconWrap');
      var statTitle = document.getElementById('statTitle');
      var statIcon = document.getElementById('statIcon');
      
      if (data.r === 1) {
        statTitle.innerHTML = "Machine Running";
        iconWrap.className = "status-icon status-safe";
        statIcon.innerHTML = '<path stroke-linecap="round" stroke-linejoin="round" stroke-width="2.5" d="M5 13l4 4L19 7"/>';
      } else {
        statTitle.innerHTML = "System Halted";
        iconWrap.className = "status-icon status-danger";
        statIcon.innerHTML = '<path stroke-linecap="round" stroke-linejoin="round" stroke-width="2.5" d="M12 9v2m0 4h.01m-6.938 4h13.856c1.54 0 2.502-1.667 1.732-3L13.732 4c-.77-1.333-2.694-1.333-3.464 0L3.34 16c-.77 1.333.192 3 1.732 3z"/>';
      }
    };

    function sendCommand(cmd) {
      connection.send(cmd);
      if(cmd === 'AUTO_ON') {
        document.getElementById('modeBadge').innerHTML = "AUTOMATIC MODE";
      } else {
        document.getElementById('modeBadge').innerHTML = "MANUAL OVERRIDE";
      }
    }
  </script>
  </head>
  <body>
    <div class="app">
      <div class="header">
        <h1>Safety Dashboard</h1>
        <p>Real-time Machine Monitoring</p>
      </div>
      
      <div class="card status-card">
        <div id="iconWrap" class="status-icon status-safe">
          <svg id="statIcon" fill="none" stroke="currentColor" viewBox="0 0 24 24">
            <path stroke-linecap="round" stroke-linejoin="round" stroke-width="2.5" d="M5 13l4 4L19 7"/>
          </svg>
        </div>
        <h2 id="statTitle" class="status-title">Waiting...</h2>
        <div id="modeBadge" class="mode-badge">AUTOMATIC MODE</div>
      </div>

      <div class="metrics">
        <div class="metric">
          <div class="metric-head">
            <svg fill="none" stroke="currentColor" viewBox="0 0 24 24"><path stroke-linecap="round" stroke-linejoin="round" stroke-width="2" d="M9 19v-6a2 2 0 00-2-2H5a2 2 0 00-2 2v6a2 2 0 002 2h2a2 2 0 002-2zm0 0V9a2 2 0 012-2h2a2 2 0 012 2v10m-6 0a2 2 0 002 2h2a2 2 0 002-2m0 0V5a2 2 0 012-2h2a2 2 0 012 2v14a2 2 0 01-2 2h-2a2 2 0 01-2-2z"/></svg>
            Temp
          </div>
          <div id="tempVal" class="metric-val">-- &deg;C</div>
        </div>
        
        <div class="metric">
          <div class="metric-head">
            <svg fill="none" stroke="currentColor" viewBox="0 0 24 24"><path stroke-linecap="round" stroke-linejoin="round" stroke-width="2" d="M13 10V3L4 14h7v7l9-11h-7z"/></svg>
            Vibration
          </div>
          <div id="vibVal" class="metric-val text-green">Checking...</div>
        </div>
      </div>

      <div class="controls">
        <button class="btn btn-auto" onclick="sendCommand('AUTO_ON')">
          <svg fill="none" stroke="currentColor" viewBox="0 0 24 24"><path stroke-linecap="round" stroke-linejoin="round" stroke-width="2" d="M4 4v5h.582m15.356 2A8.001 8.001 0 004.582 9m0 0H9m11 11v-5h-.581m0 0a8.003 8.003 0 01-15.357-2m15.357 2H15"/></svg>
          Enable Auto Mode
        </button>
        <div class="row">
          <button class="btn btn-on" onclick="sendCommand('RELAY_ON')">Force ON</button>
          <button class="btn btn-off" onclick="sendCommand('RELAY_OFF')">Force OFF</button>
        </div>
      </div>
    </div>
  </body>
  </html>
  )rawliteral";
}

// ==========================================
// WebSocket Request Handler
// ==========================================
void webSocketEvent(uint8_t num, WStype_t type, uint8_t * payload, size_t length) {
  if (type == WStype_TEXT) {
    String command = String((char*)payload);
    
    if (command == "RELAY_ON") {
      autoMode = false;
      digitalWrite(relayPin, LOW); 
      relayState = true;
    } 
    else if (command == "RELAY_OFF") {
      autoMode = false;
      digitalWrite(relayPin, HIGH); 
      relayState = false;
    }
    else if (command == "AUTO_ON") {
      autoMode = true;
    }
  }
}

// ==========================================
// Setup
// ==========================================
void setup() {
  Serial.begin(115200);
  
  Wire.begin(12, 13);
  lcd.begin(16, 2);
  lcd.backlight();
  lcd.setCursor(0, 0);
  lcd.print("System Booting..");
  
  pinMode(relayPin, OUTPUT);
  digitalWrite(relayPin, HIGH); 
  pinMode(vibPin, INPUT);       
  
  dht.begin();

  WiFi.begin(ssid, password);
  lcd.setCursor(0, 1);
  lcd.print("Connecting Wi-Fi");
  
  while (WiFi.status() != WL_CONNECTED) {
    delay(500);
  }
  
  lcd.clear();
  lcd.setCursor(0, 0);
  lcd.print("IP Address:");
  lcd.setCursor(0, 1);
  lcd.print(WiFi.localIP());
  delay(3000); 

  server.on("/", []() {
    server.send(200, "text/html", getHTML());
  });
  server.begin();

  webSocket.begin();
  webSocket.onEvent(webSocketEvent);
  
  lcd.clear();
}

// ==========================================
// Main Loop
// ==========================================
void loop() {
  server.handleClient();
  webSocket.loop();

  // 1. FAST SAFETY OVERRIDE
  if (digitalRead(vibPin) == HIGH) {
    hasVibrated = true;
    
    if (autoMode) {
      digitalWrite(relayPin, HIGH); // Kill relay instantly
      relayState = false;
    }
  }

  // 2. TIMED UI & SENSOR UPDATE
  if (millis() - lastUpdate > 2000) {
    float t = dht.readTemperature();
    
    if (!isnan(t)) {
      
      // Automation Logic
      if (autoMode) {
        if (t < 30.0 && !hasVibrated) {
          digitalWrite(relayPin, LOW);  
          relayState = true;
        } else {
          digitalWrite(relayPin, HIGH); 
          relayState = false;
        }
      }

      // LCD Update
      lcd.setCursor(0, 0);
      lcd.print("T:");
      lcd.print(t, 1); 
      lcd.print("C  Rly:");
      lcd.print(relayState ? "ON " : "OFF");
      
      lcd.setCursor(0, 1);
      if (hasVibrated) {
        lcd.print("! VIB DETECTED !");
      } else if (t >= 30.0) {
        lcd.print("! HIGH TEMP !   ");
      } else {
        lcd.print("Sys: Stable     ");
      }

      // Web UI Update
      String payload = "{\"t\":" + String(t) + ", \"v\":" + String(hasVibrated ? 1 : 0) + ", \"r\":" + String(relayState ? 1 : 0) + "}";
      webSocket.broadcastTXT(payload); 
      
      hasVibrated = false; 

    } else {
      lcd.setCursor(0, 0);
      lcd.print("Sensor Error!   ");
    }
    
    lastUpdate = millis();
  }
}