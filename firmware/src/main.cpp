#include <Arduino.h>
#include <ArduinoOTA.h>
#include <NimBLEDevice.h>
#include <Preferences.h>
#include <WebServer.h>
#include <WiFi.h>
#include <esp_task_wdt.h>
#include <freertos/FreeRTOS.h>

#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "button.h"
#include "config.h"
#include "config_validate.h"
#include "controller.h"
#include "fw_version.h"
#include "led_pattern.h"
#include "pins.h"
#include "pwm_map.h"
#include "ruuvi_mac.h"
#include "ruuvi_rawv2.h"

#if __has_include("secrets.h")
#include "secrets.h"
#else
#include "secrets.h.example"
#endif

#ifndef API_TOKEN
#define API_TOKEN ""
#endif

static const char* NVS_NAMESPACE = "bd35";

static Controller g_ctrl;
static ButtonDecoder g_button;
static Preferences g_prefs;
static WebServer g_http(HTTP_PORT);

static ControllerConfig g_cfg;
static char g_ruuvi_mac[18] = RUUVI_MAC;
static char g_locked_mac[18] = "";
static uint8_t g_led_brightness_pct = DEFAULT_LED_BRIGHTNESS_PCT;
static bool g_night_dim = false;

static portMUX_TYPE g_ruuvi_mux = portMUX_INITIALIZER_UNLOCKED;
static bool g_have_reading = false;
static uint32_t g_last_reading_ms = 0;
static float g_temp_c = 0.0f;
static float g_temp_f = 0.0f;
static float g_batt_v = 0.0f;
static int g_rssi = 0;
static uint16_t g_seq = 0;
static int g_tx_dbm = 0;

static ControllerOutputs g_out;
static Command g_pending_cmd = Command::None;
static uint32_t g_last_wifi_attempt_ms = 0;
static bool g_ota_ready = false;
static bool g_http_ready = false;
static bool g_ledc_ready = false;
static bool g_wdt_armed = false;

static NimBLEScan* g_scan = nullptr;

struct RuuviSnapshot {
  bool have_reading;
  uint32_t last_reading_ms;
  float temp_c;
  float temp_f;
  float batt_v;
  int rssi;
  char configured_mac[18];
  char locked_mac[18];
};

static void boot_safe_pins() {
  pinMode(PIN_RELAY_EN, OUTPUT);
  digitalWrite(PIN_RELAY_EN, LOW);
  pinMode(PIN_COMP_PWM, OUTPUT);
  digitalWrite(PIN_COMP_PWM, LOW);
  pinMode(PIN_STATUS_LED, OUTPUT);
  digitalWrite(PIN_STATUS_LED, LOW);
}

static void outputs_safe_off() {
  digitalWrite(PIN_RELAY_EN, LOW);
  if (g_ledc_ready) {
    ledcWrite(PWM_LEDC_CHANNEL, 0);
#if ENABLE_STATUS_LED
    ledcWrite(LED_LEDC_CHANNEL, STATUS_LED_ACTIVE_HIGH ? 0 : duty_pct_to_ledc(100.0f, LED_PWM_RES_BITS));
#endif
  } else {
    digitalWrite(PIN_COMP_PWM, LOW);
    digitalWrite(PIN_STATUS_LED, LOW);
  }
}

static void wdt_arm() {
  if (!g_wdt_armed) {
    esp_task_wdt_add(NULL);
    g_wdt_armed = true;
  }
}

static void wdt_disarm() {
  if (g_wdt_armed) {
    esp_task_wdt_delete(NULL);
    g_wdt_armed = false;
  }
}

static void copy_ruuvi_snapshot(RuuviSnapshot* snap) {
  portENTER_CRITICAL(&g_ruuvi_mux);
  snap->have_reading = g_have_reading;
  snap->last_reading_ms = g_last_reading_ms;
  snap->temp_c = g_temp_c;
  snap->temp_f = g_temp_f;
  snap->batt_v = g_batt_v;
  snap->rssi = g_rssi;
  strncpy(snap->configured_mac, g_ruuvi_mac, sizeof(snap->configured_mac) - 1);
  snap->configured_mac[sizeof(snap->configured_mac) - 1] = 0;
  strncpy(snap->locked_mac, g_locked_mac, sizeof(snap->locked_mac) - 1);
  snap->locked_mac[sizeof(snap->locked_mac) - 1] = 0;
  portEXIT_CRITICAL(&g_ruuvi_mux);
}

static void load_nvs() {
  controller_default_config(&g_cfg, Profile::Fridge);
  g_prefs.begin(NVS_NAMESPACE, false);
  const uint8_t profile = g_prefs.getUChar("profile", 0);
  if (profile == 1) {
    controller_default_config(&g_cfg, Profile::Freezer);
  }
  g_cfg.setpoint_f = g_prefs.getFloat("set_f", g_cfg.setpoint_f);
  g_cfg.hysteresis_f = g_prefs.getFloat("hyst_f", g_cfg.hysteresis_f);
  g_cfg.min_on_s = g_prefs.getUInt("min_on", g_cfg.min_on_s);
  g_cfg.min_off_s = g_prefs.getUInt("min_off", g_cfg.min_off_s);
  g_cfg.stale_s = g_prefs.getUInt("stale_s", g_cfg.stale_s);
  g_led_brightness_pct = led_clamp_brightness(g_prefs.getUChar("led_bri", DEFAULT_LED_BRIGHTNESS_PCT));
  g_night_dim = g_prefs.getBool("night", false);

  String mac = g_prefs.getString("ruuvi", RUUVI_MAC);
  char parsed[18];
  if (ruuvi_mac_normalize(mac.c_str(), parsed, sizeof(parsed))) {
    strncpy(g_ruuvi_mac, parsed, sizeof(g_ruuvi_mac) - 1);
  } else {
    strncpy(g_ruuvi_mac, RUUVI_MAC, sizeof(g_ruuvi_mac) - 1);
  }
  g_ruuvi_mac[sizeof(g_ruuvi_mac) - 1] = 0;
  g_locked_mac[0] = 0;

  const size_t n = g_prefs.getUChar("cal_n", 0);
  if (n >= 2 && n <= PWM_CAL_MAX_POINTS) {
    PwmCalTable t;
    memset(&t, 0, sizeof(t));
    t.count = n;
    bool ok = true;
    for (size_t i = 0; i < n; i++) {
      char kr[8];
      char kd[8];
      snprintf(kr, sizeof(kr), "cal_r%u", (unsigned)i);
      snprintf(kd, sizeof(kd), "cal_d%u", (unsigned)i);
      t.points[i].rpm = (uint16_t)g_prefs.getUInt(kr, 0);
      t.points[i].duty_pct = g_prefs.getFloat(kd, 0.0f);
      if (t.points[i].rpm == 0) {
        ok = false;
      }
    }
    if (ok && pwm_cal_validate(&t)) {
      g_cfg.pwm_cal = t;
    }
  }
  g_ctrl.set_config(g_cfg);
}

static void save_nvs() {
  g_prefs.putUChar("profile", g_cfg.profile == Profile::Freezer ? 1 : 0);
  g_prefs.putFloat("set_f", g_cfg.setpoint_f);
  g_prefs.putFloat("hyst_f", g_cfg.hysteresis_f);
  g_prefs.putUInt("min_on", g_cfg.min_on_s);
  g_prefs.putUInt("min_off", g_cfg.min_off_s);
  g_prefs.putUInt("stale_s", g_cfg.stale_s);
  g_prefs.putUChar("led_bri", g_led_brightness_pct);
  g_prefs.putBool("night", g_night_dim);
  g_prefs.putString("ruuvi", g_ruuvi_mac);
  g_prefs.putUChar("cal_n", (uint8_t)g_cfg.pwm_cal.count);
  for (size_t i = 0; i < g_cfg.pwm_cal.count; i++) {
    char kr[8];
    char kd[8];
    snprintf(kr, sizeof(kr), "cal_r%u", (unsigned)i);
    snprintf(kd, sizeof(kd), "cal_d%u", (unsigned)i);
    g_prefs.putUInt(kr, g_cfg.pwm_cal.points[i].rpm);
    g_prefs.putFloat(kd, g_cfg.pwm_cal.points[i].duty_pct);
  }
}

static const char* mode_name(Mode m) {
  switch (m) {
    case Mode::BootWait:
      return "boot_wait";
    case Mode::Normal:
      return "normal";
    case Mode::Boost:
      return "boost";
    case Mode::Defrost:
      return "defrost";
    case Mode::FailsafeBypass:
      return "failsafe";
    case Mode::SensorStale:
      return "sensor_stale";
  }
  return "unknown";
}

static void apply_outputs(const ControllerOutputs& out) {
  digitalWrite(PIN_RELAY_EN, out.relay_on ? HIGH : LOW);
  const uint32_t ledc = duty_pct_to_ledc(out.pwm_duty_pct, PWM_RES_BITS);
  ledcWrite(PWM_LEDC_CHANNEL, ledc);
}

static void drive_status_led(uint32_t now_ms) {
#if ENABLE_STATUS_LED
  LedDriveConfig led_cfg;
  led_cfg.brightness_pct = g_led_brightness_pct;
  led_cfg.night_dim = g_night_dim;
  const LedPattern pat =
      led_pattern_for(g_out.mode, g_out.waiting_first_reading, g_out.sensor_stale, g_out.compressor_on);
  float duty = led_duty_pct(pat, now_ms, led_cfg);
#if !STATUS_LED_ACTIVE_HIGH
  duty = 100.0f - duty;
#endif
  ledcWrite(LED_LEDC_CHANNEL, duty_pct_to_ledc(duty, LED_PWM_RES_BITS));
#else
  (void)now_ms;
#endif
}

class RuuviScanCallbacks : public NimBLEAdvertisedDeviceCallbacks {
  void onResult(NimBLEAdvertisedDevice* advertisedDevice) override {
    if (!advertisedDevice || !advertisedDevice->haveManufacturerData()) {
      return;
    }
    const std::string mac = advertisedDevice->getAddress().toString();
    const std::string mfg = advertisedDevice->getManufacturerData();
    RuuviRawV2 decoded;
    if (!ruuvi_decode_rawv2(reinterpret_cast<const uint8_t*>(mfg.data()), mfg.size(), &decoded)) {
      return;
    }

    const int rssi = advertisedDevice->getRSSI();
    const uint32_t now_ms = millis();
    portENTER_CRITICAL(&g_ruuvi_mux);
    const bool accepted = ruuvi_mac_accept(g_ruuvi_mac, g_locked_mac, sizeof(g_locked_mac), mac.c_str());
    if (accepted) {
      g_temp_c = decoded.temp_c;
      g_temp_f = c_to_f(decoded.temp_c);
      g_batt_v = decoded.battery_v;
      g_rssi = rssi;
      g_seq = decoded.sequence;
      g_tx_dbm = decoded.tx_power_dbm;
      g_last_reading_ms = now_ms;
      g_have_reading = true;
    }
    portEXIT_CRITICAL(&g_ruuvi_mux);
  }
};

static RuuviScanCallbacks g_scan_cb;

static void start_ble() {
  NimBLEDevice::init("");
  NimBLEDevice::setPower(ESP_PWR_LVL_P9);
  g_scan = NimBLEDevice::getScan();
  g_scan->setAdvertisedDeviceCallbacks(&g_scan_cb, false);
  g_scan->setActiveScan(false);
  g_scan->setInterval(160);
  g_scan->setWindow(80);
  g_scan->setMaxResults(0);
  g_scan->start(0, nullptr, false);
}

static void ensure_ble_scan() {
  if (g_scan && !g_scan->isScanning()) {
    g_scan->start(0, nullptr, false);
  }
}

static void wifi_begin_nonblocking() {
  WiFi.mode(WIFI_STA);
  WiFi.setSleep(false);
  WiFi.begin(WIFI_SSID, WIFI_PASSWORD);
  g_last_wifi_attempt_ms = millis();
}

static void setup_ota() {
  ArduinoOTA.setHostname("bd35-controller");
  if (OTA_PASSWORD[0] != '\0') {
    ArduinoOTA.setPassword(OTA_PASSWORD);
  }
  ArduinoOTA.onStart([]() {
    // Drop K1 so the factory thermostat guards the fridge while flash is busy.
    outputs_safe_off();
    wdt_disarm();
  });
  ArduinoOTA.onEnd([]() { wdt_arm(); });
  ArduinoOTA.onError([](ota_error_t) { wdt_arm(); });
  ArduinoOTA.onProgress([](unsigned int, unsigned int) {
    if (g_wdt_armed) {
      esp_task_wdt_reset();
    }
  });
  ArduinoOTA.begin();
}

static void wifi_service() {
  if (WiFi.status() == WL_CONNECTED) {
    if (!g_http_ready) {
      g_http.begin();
      g_http_ready = true;
    }
    if (!g_ota_ready) {
      setup_ota();
      g_ota_ready = true;
    }
    return;
  }
  const uint32_t now = millis();
  if ((now - g_last_wifi_attempt_ms) >= WIFI_RETRY_MS) {
    WiFi.disconnect();
    WiFi.begin(WIFI_SSID, WIFI_PASSWORD);
    g_last_wifi_attempt_ms = now;
  }
}

static bool request_token_ok() {
  if (API_TOKEN[0] == '\0') {
    return true;
  }
  if (g_http.hasHeader("X-API-Token") &&
      api_token_authorized(API_TOKEN, g_http.header("X-API-Token").c_str())) {
    return true;
  }
  if (g_http.hasHeader("token") && api_token_authorized(API_TOKEN, g_http.header("token").c_str())) {
    return true;
  }
  if (g_http.hasArg("token") && api_token_authorized(API_TOKEN, g_http.arg("token").c_str())) {
    return true;
  }
  return false;
}

static bool require_post_auth() {
  if (request_token_ok()) {
    return true;
  }
  g_http.send(401, "application/json", "{\"ok\":false,\"error\":\"missing or bad API token\"}");
  return false;
}

static void send_json_status() {
  RuuviSnapshot snap;
  copy_ruuvi_snapshot(&snap);
  const uint32_t now = millis();
  const uint32_t age_s = snap.have_reading ? ((now - snap.last_reading_ms) / 1000u) : 0xFFFFFFFFu;
  const char* shown_mac = snap.locked_mac[0] ? snap.locked_mac : snap.configured_mac;
  char buf[1024];
  snprintf(buf, sizeof(buf),
           "{"
           "\"temp_f\":%.2f,"
           "\"temp_c\":%.2f,"
           "\"ruuvi_age_s\":%lu,"
           "\"ruuvi_batt_v\":%.3f,"
           "\"ruuvi_rssi\":%d,"
           "\"mode\":\"%s\","
           "\"relay_on\":%s,"
           "\"compressor_on\":%s,"
           "\"target_rpm\":%u,"
           "\"pwm_duty_pct\":%.1f,"
           "\"duty_cycle_1h_pct\":%.1f,"
           "\"uptime_s\":%lu,"
           "\"fw_version\":\"%s\","
           "\"setpoint_f\":%.2f,"
           "\"hysteresis_f\":%.2f,"
           "\"profile\":\"%s\","
           "\"ruuvi_mac\":\"%s\","
           "\"ruuvi_locked_mac\":\"%s\","
           "\"wifi\":\"%s\","
           "\"led_brightness_pct\":%u,"
           "\"night_dim\":%s"
           "}",
           snap.have_reading ? snap.temp_f : 0.0f, snap.have_reading ? snap.temp_c : 0.0f,
           (unsigned long)age_s, snap.batt_v, snap.rssi, mode_name(g_out.mode),
           g_out.relay_on ? "true" : "false", g_out.compressor_on ? "true" : "false",
           (unsigned)g_out.target_rpm, g_out.pwm_duty_pct, g_ctrl.duty_cycle_1h_pct(now),
           (unsigned long)(now / 1000u), FW_VERSION, g_cfg.setpoint_f, g_cfg.hysteresis_f,
           g_cfg.profile == Profile::Freezer ? "freezer" : "fridge", snap.configured_mac, shown_mac,
           WiFi.status() == WL_CONNECTED ? "up" : "down", (unsigned)g_led_brightness_pct,
           g_night_dim ? "true" : "false");
  g_http.send(200, "application/json", buf);
}

static const char INDEX_HTML[] PROGMEM = R"HTML(
<!DOCTYPE html>
<html>
<head>
<meta charset="utf-8"/>
<meta name="viewport" content="width=device-width,initial-scale=1"/>
<title>BD35 controller</title>
<style>
body{font-family:sans-serif;margin:16px;background:#111;color:#eee}
button{margin:4px;padding:8px 12px}
.card{background:#1c1c1c;padding:12px;border-radius:8px;margin-bottom:12px}
label{display:block;margin-top:8px}
input,select{width:100%;padding:6px;margin-top:4px}
input[type=checkbox]{width:auto}
.stat{margin:4px 0}
</style>
</head>
<body>
<h2>BD35 fridge controller</h2>
<div class="card" id="st">
<div class="stat">Temp: <span id="temp_f">--</span> F</div>
<div class="stat">Mode: <span id="mode">--</span></div>
<div class="stat">RPM: <span id="rpm">--</span>  duty <span id="duty">--</span>%</div>
<div class="stat">Relay: <span id="relay">--</span></div>
<div class="stat">Ruuvi age: <span id="age">--</span> s  batt <span id="batt">--</span> V</div>
<div class="stat">Locked tag: <span id="locked_mac">--</span></div>
</div>
<div class="card">
<button onclick="post('/api/normal')">Normal</button>
<button onclick="post('/api/boost')">Boost</button>
<button onclick="post('/api/defrost')">Defrost</button>
<button onclick="post('/api/failsafe')">Fail-safe</button>
</div>
<div class="card">
<label>Profile <select id="profile"><option>fridge</option><option>freezer</option></select></label>
<label>Setpoint F <input id="set_f" type="number" step="0.1" min="-20" max="60"/></label>
<label>Hysteresis F <input id="hyst_f" type="number" step="0.1" min="0.5" max="10"/></label>
<label>Ruuvi MAC <input id="mac"/></label>
<label>LED brightness <input id="led_bri" type="range" min="5" max="100" step="1"/></label>
<label><input id="night_dim" type="checkbox"/> Night dim (25% brightness)</label>
<label>API token <input id="api_token" type="password" autocomplete="off"/></label>
<button onclick="saveCfg()">Save config</button>
<div class="stat" id="cfg_msg"></div>
</div>
<script>
let formFilled = false;
function tokenHeaders(json){
  const h = {};
  if (json) h['Content-Type'] = 'application/json';
  const t = document.getElementById('api_token').value;
  if (t) h['X-API-Token'] = t;
  return h;
}
function setText(id, value){
  document.getElementById(id).textContent = value;
}
async function refreshStatus(){
  const r = await fetch('/api/status');
  const j = await r.json();
  setText('temp_f', Number(j.temp_f).toFixed(1));
  setText('mode', j.mode);
  setText('rpm', j.target_rpm);
  setText('duty', j.pwm_duty_pct);
  setText('relay', j.relay_on ? 'on' : 'off');
  setText('age', j.ruuvi_age_s);
  setText('batt', j.ruuvi_batt_v);
  setText('locked_mac', j.ruuvi_locked_mac || j.ruuvi_mac || '--');
  if (!formFilled) {
    document.getElementById('set_f').value = j.setpoint_f;
    document.getElementById('hyst_f').value = j.hysteresis_f;
    document.getElementById('profile').value = j.profile;
    document.getElementById('mac').value = j.ruuvi_mac;
    document.getElementById('led_bri').value = j.led_brightness_pct;
    document.getElementById('night_dim').checked = !!j.night_dim;
    formFilled = true;
  }
}
async function post(url){
  await fetch(url,{method:'POST',headers:tokenHeaders(false)});
  refreshStatus();
}
async function saveCfg(){
  const body = {
    profile: document.getElementById('profile').value,
    setpoint_f: parseFloat(document.getElementById('set_f').value),
    hysteresis_f: parseFloat(document.getElementById('hyst_f').value),
    ruuvi_mac: document.getElementById('mac').value,
    led_brightness_pct: parseInt(document.getElementById('led_bri').value, 10),
    night_dim: document.getElementById('night_dim').checked
  };
  const r = await fetch('/api/config',{method:'POST',headers:tokenHeaders(true),body:JSON.stringify(body)});
  const j = await r.json();
  document.getElementById('cfg_msg').textContent = r.ok ? 'Saved' : (j.error || 'Save failed');
  if (r.ok) {
    formFilled = false;
    refreshStatus();
  }
}
refreshStatus();
setInterval(refreshStatus, 3000);
</script>
</body>
</html>
)HTML";

static void handle_root() { g_http.send_P(200, "text/html", INDEX_HTML); }

static void queue_cmd(Command cmd) {
  if (!require_post_auth()) {
    return;
  }
  g_pending_cmd = cmd;
  send_json_status();
}

static bool json_find_number(const String& body, const char* key, float* dest) {
  const int i = body.indexOf(key);
  if (i < 0) {
    return false;
  }
  const int colon = body.indexOf(':', i);
  if (colon < 0) {
    return false;
  }
  const char* start = body.c_str() + colon + 1;
  while (*start == ' ' || *start == '\t') {
    start++;
  }
  char* end = nullptr;
  const float v = strtof(start, &end);
  if (end == start || !isfinite(v)) {
    return false;
  }
  *dest = v;
  return true;
}

static void send_config_error(const char* msg) {
  char buf[160];
  snprintf(buf, sizeof(buf), "{\"ok\":false,\"error\":\"%s\"}", msg);
  g_http.send(400, "application/json", buf);
}

static void handle_config() {
  if (!require_post_auth()) {
    return;
  }
  String body = g_http.arg("plain");
  if (body.length() == 0) {
    send_config_error("empty body");
    return;
  }

  ControllerConfig next = g_cfg;
  uint8_t next_led = g_led_brightness_pct;
  bool next_night = g_night_dim;
  char next_mac[18];
  strncpy(next_mac, g_ruuvi_mac, sizeof(next_mac) - 1);
  next_mac[sizeof(next_mac) - 1] = 0;

  if (body.indexOf("\"profile\"") >= 0) {
    if (body.indexOf("freezer") >= 0) {
      const float keep_set = next.setpoint_f;
      const float keep_h = next.hysteresis_f;
      PwmCalTable keep_cal = next.pwm_cal;
      controller_default_config(&next, Profile::Freezer);
      next.setpoint_f = keep_set;
      next.hysteresis_f = keep_h;
      next.pwm_cal = keep_cal;
    } else if (body.indexOf("fridge") >= 0) {
      const float keep_set = next.setpoint_f;
      const float keep_h = next.hysteresis_f;
      PwmCalTable keep_cal = next.pwm_cal;
      controller_default_config(&next, Profile::Fridge);
      next.setpoint_f = keep_set;
      next.hysteresis_f = keep_h;
      next.pwm_cal = keep_cal;
    }
  }

  float v = 0;
  if (body.indexOf("setpoint_f") >= 0) {
    if (!json_find_number(body, "setpoint_f", &v) || !config_setpoint_valid(v)) {
      send_config_error("setpoint_f must be between -20.0 and 60.0");
      return;
    }
    next.setpoint_f = v;
  }
  if (body.indexOf("hysteresis_f") >= 0) {
    if (!json_find_number(body, "hysteresis_f", &v) || !config_hysteresis_valid(v)) {
      send_config_error("hysteresis_f must be between 0.5 and 10.0");
      return;
    }
    next.hysteresis_f = v;
  }
  if (body.indexOf("min_on_s") >= 0) {
    if (!json_find_number(body, "min_on_s", &v) || v < 0 || v > 1800) {
      send_config_error("min_on_s must be between 0 and 1800");
      return;
    }
    next.min_on_s = (uint32_t)v;
  }
  if (body.indexOf("min_off_s") >= 0) {
    if (!json_find_number(body, "min_off_s", &v) || v < 0 || v > 1800) {
      send_config_error("min_off_s must be between 0 and 1800");
      return;
    }
    next.min_off_s = (uint32_t)v;
  }
  if (body.indexOf("stale_s") >= 0) {
    if (!json_find_number(body, "stale_s", &v) || v < 30 || v > 7200) {
      send_config_error("stale_s must be between 30 and 7200");
      return;
    }
    next.stale_s = (uint32_t)v;
  }
  if (body.indexOf("led_brightness_pct") >= 0) {
    if (!json_find_number(body, "led_brightness_pct", &v) || v < 5.0f || v > 100.0f) {
      send_config_error("led_brightness_pct must be between 5 and 100");
      return;
    }
    next_led = (uint8_t)(v + 0.5f);
  }
  const int night_key = body.indexOf("night_dim");
  if (night_key >= 0) {
    const int colon = body.indexOf(':', night_key);
    if (colon >= 0) {
      String rest = body.substring(colon + 1);
      rest.trim();
      next_night = rest.startsWith("true") || rest.startsWith("1");
    }
  }

  const int mac_key = body.indexOf("ruuvi_mac");
  if (mac_key >= 0) {
    const int q1 = body.indexOf('"', body.indexOf(':', mac_key));
    const int q2 = q1 >= 0 ? body.indexOf('"', q1 + 1) : -1;
    if (q1 < 0 || q2 <= q1) {
      send_config_error("ruuvi_mac must look like AA:BB:CC:DD:EE:FF");
      return;
    }
    char parsed[18];
    String mac = body.substring(q1 + 1, q2);
    if (!ruuvi_mac_normalize(mac.c_str(), parsed, sizeof(parsed))) {
      send_config_error("ruuvi_mac must look like AA:BB:CC:DD:EE:FF");
      return;
    }
    strncpy(next_mac, parsed, sizeof(next_mac) - 1);
    next_mac[sizeof(next_mac) - 1] = 0;
  }

  const int cal_key = body.indexOf("pwm_cal");
  if (cal_key >= 0) {
    PwmCalTable t;
    memset(&t, 0, sizeof(t));
    int pos = cal_key;
    while (t.count < PWM_CAL_MAX_POINTS) {
      const int rpm_i = body.indexOf("rpm", pos);
      const int duty_i = body.indexOf("duty_pct", pos);
      if (rpm_i < 0 || duty_i < 0) {
        break;
      }
      const int rpm_c = body.indexOf(':', rpm_i);
      const int duty_c = body.indexOf(':', duty_i);
      if (rpm_c < 0 || duty_c < 0) {
        break;
      }
      t.points[t.count].rpm = (uint16_t)body.substring(rpm_c + 1).toInt();
      t.points[t.count].duty_pct = body.substring(duty_c + 1).toFloat();
      t.count++;
      pos = duty_c + 1;
    }
    if (!pwm_cal_validate(&t)) {
      send_config_error("pwm_cal table is invalid");
      return;
    }
    next.pwm_cal = t;
  }

  g_cfg = next;
  g_led_brightness_pct = next_led;
  g_night_dim = next_night;
  portENTER_CRITICAL(&g_ruuvi_mux);
  const bool mac_changed = strcmp(g_ruuvi_mac, next_mac) != 0;
  strncpy(g_ruuvi_mac, next_mac, sizeof(g_ruuvi_mac) - 1);
  g_ruuvi_mac[sizeof(g_ruuvi_mac) - 1] = 0;
  if (mac_changed) {
    g_locked_mac[0] = 0;
  }
  portEXIT_CRITICAL(&g_ruuvi_mux);
  g_ctrl.set_config(g_cfg);
  save_nvs();
  send_json_status();
}

static void setup_http() {
  const char* header_keys[] = {"X-API-Token", "token"};
  g_http.collectHeaders(header_keys, 2);
  g_http.on("/", HTTP_GET, handle_root);
  g_http.on("/api/status", HTTP_GET, send_json_status);
  g_http.on("/api/boost", HTTP_POST, []() { queue_cmd(Command::EnterBoost); });
  g_http.on("/api/defrost", HTTP_POST, []() { queue_cmd(Command::EnterDefrost); });
  g_http.on("/api/failsafe", HTTP_POST, []() { queue_cmd(Command::EnterFailsafe); });
  g_http.on("/api/normal", HTTP_POST, []() { queue_cmd(Command::EnterNormal); });
  g_http.on("/api/config", HTTP_POST, handle_config);
}

void setup() {
  // Drive the outputs LOW before LEDC is attached. pinMode() after attach
  // would steal GPIO26 and GPIO14 back from LEDC on Arduino-ESP32 2.0.17.
  boot_safe_pins();

  Serial.begin(115200);
  delay(20);
  Serial.println();
  Serial.print("BD35 controller ");
  Serial.println(FW_VERSION);

#if ENABLE_EXT_BUTTON
  // carrier-v1 already has R8 10k pull-up to 3V3, C3 debounce, and R9 series.
  pinMode(PIN_BUTTON, INPUT);
#endif
  ledcSetup(PWM_LEDC_CHANNEL, PWM_FREQ_HZ, PWM_RES_BITS);
  ledcAttachPin(PIN_COMP_PWM, PWM_LEDC_CHANNEL);
  ledcWrite(PWM_LEDC_CHANNEL, 0);

#if ENABLE_STATUS_LED
  ledcSetup(LED_LEDC_CHANNEL, LED_PWM_FREQ_HZ, LED_PWM_RES_BITS);
  ledcAttachPin(PIN_STATUS_LED, LED_LEDC_CHANNEL);
  ledcWrite(LED_LEDC_CHANNEL, STATUS_LED_ACTIVE_HIGH ? 0 : duty_pct_to_ledc(100.0f, LED_PWM_RES_BITS));
#endif
  g_ledc_ready = true;
  outputs_safe_off();

  load_nvs();
  memset(&g_out, 0, sizeof(g_out));
  g_out.mode = Mode::BootWait;

  start_ble();
  setup_http();
  wifi_begin_nonblocking();

  esp_task_wdt_init(WDT_TIMEOUT_S, true);
  wdt_arm();
}

void loop() {
  if (g_wdt_armed) {
    esp_task_wdt_reset();
  }
  const uint32_t now = millis();

  Command cmd = g_pending_cmd;
  g_pending_cmd = Command::None;

#if ENABLE_EXT_BUTTON
  const bool pressed = digitalRead(PIN_BUTTON) == LOW;
  const ButtonEvent ev = g_button.update(pressed, now);
  const Command bcmd = g_button.event_to_command(ev);
  if (bcmd != Command::None) {
    cmd = bcmd;
  }
#endif

  RuuviSnapshot snap;
  copy_ruuvi_snapshot(&snap);

  ControllerInputs in;
  in.now_ms = now;
  in.reading_valid = snap.have_reading;
  in.temp_f = snap.temp_f;
  in.last_reading_ms = snap.last_reading_ms;
  in.ever_had_reading = snap.have_reading;
  in.command = cmd;
  g_out = g_ctrl.update(in);
  apply_outputs(g_out);
  drive_status_led(now);

  ensure_ble_scan();
  wifi_service();
  if (g_http_ready) {
    g_http.handleClient();
  }
  if (g_ota_ready) {
    ArduinoOTA.handle();
  }
}
