#include <Arduino.h>
#include <ArduinoOTA.h>
#include <NimBLEDevice.h>
#include <Preferences.h>
#include <WebServer.h>
#include <WiFi.h>
#include <esp_task_wdt.h>

#include <stdio.h>
#include <string.h>

#include "button.h"
#include "config.h"
#include "controller.h"
#include "fw_version.h"
#include "led_pattern.h"
#include "pins.h"
#include "pwm_map.h"
#include "ruuvi_rawv2.h"

#if __has_include("secrets.h")
#include "secrets.h"
#else
#include "secrets.h.example"
#endif

static const char* NVS_NAMESPACE = "bd35";

static Controller g_ctrl;
static ButtonDecoder g_button;
static Preferences g_prefs;
static WebServer g_http(HTTP_PORT);

static ControllerConfig g_cfg;
static char g_ruuvi_mac[18] = RUUVI_MAC;
static uint8_t g_led_brightness_pct = DEFAULT_LED_BRIGHTNESS_PCT;
static bool g_night_dim = false;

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

static NimBLEScan* g_scan = nullptr;

static void force_safe_pins() {
  pinMode(PIN_RELAY_EN, OUTPUT);
  digitalWrite(PIN_RELAY_EN, LOW);
  pinMode(PIN_COMP_PWM, OUTPUT);
  digitalWrite(PIN_COMP_PWM, LOW);
  pinMode(PIN_STATUS_LED, OUTPUT);
  digitalWrite(PIN_STATUS_LED, LOW);
}

static void mac_to_upper(char* mac) {
  for (char* p = mac; *p; p++) {
    if (*p >= 'a' && *p <= 'f') {
      *p = (char)(*p - 32);
    }
  }
}

static bool mac_is_any(const char* mac) {
  return !mac || mac[0] == '\0' || strcmp(mac, "00:00:00:00:00:00") == 0;
}

static bool mac_equal(const char* a, const char* b) {
  if (!a || !b) {
    return false;
  }
  char aa[18];
  char bb[18];
  strncpy(aa, a, sizeof(aa) - 1);
  strncpy(bb, b, sizeof(bb) - 1);
  aa[17] = 0;
  bb[17] = 0;
  mac_to_upper(aa);
  mac_to_upper(bb);
  return strcmp(aa, bb) == 0;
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
  strncpy(g_ruuvi_mac, mac.c_str(), sizeof(g_ruuvi_mac) - 1);
  g_ruuvi_mac[sizeof(g_ruuvi_mac) - 1] = 0;
  mac_to_upper(g_ruuvi_mac);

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
    if (!mac_is_any(g_ruuvi_mac) && !mac_equal(mac.c_str(), g_ruuvi_mac)) {
      return;
    }
    const std::string mfg = advertisedDevice->getManufacturerData();
    RuuviRawV2 decoded;
    if (!ruuvi_decode_rawv2(reinterpret_cast<const uint8_t*>(mfg.data()), mfg.size(), &decoded)) {
      return;
    }
    g_temp_c = decoded.temp_c;
    g_temp_f = c_to_f(decoded.temp_c);
    g_batt_v = decoded.battery_v;
    g_rssi = advertisedDevice->getRSSI();
    g_seq = decoded.sequence;
    g_tx_dbm = decoded.tx_power_dbm;
    g_last_reading_ms = millis();
    g_have_reading = true;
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

static void wifi_service() {
  if (WiFi.status() == WL_CONNECTED) {
    if (!g_http_ready) {
      g_http.begin();
      g_http_ready = true;
    }
    if (!g_ota_ready) {
      ArduinoOTA.setHostname("bd35-controller");
      if (OTA_PASSWORD[0] != '\0') {
        ArduinoOTA.setPassword(OTA_PASSWORD);
      }
      ArduinoOTA.begin();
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

static void send_json_status() {
  const uint32_t now = millis();
  const uint32_t age_s = g_have_reading ? ((now - g_last_reading_ms) / 1000u) : 0xFFFFFFFFu;
  char buf[896];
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
           "\"wifi\":\"%s\","
           "\"led_brightness_pct\":%u,"
           "\"night_dim\":%s"
           "}",
           g_have_reading ? g_temp_f : 0.0f, g_have_reading ? g_temp_c : 0.0f,
           (unsigned long)age_s, g_batt_v, g_rssi, mode_name(g_out.mode),
           g_out.relay_on ? "true" : "false", g_out.compressor_on ? "true" : "false",
           (unsigned)g_out.target_rpm, g_out.pwm_duty_pct, g_ctrl.duty_cycle_1h_pct(now),
           (unsigned long)(now / 1000u), FW_VERSION, g_cfg.setpoint_f, g_cfg.hysteresis_f,
           g_cfg.profile == Profile::Freezer ? "freezer" : "fridge", g_ruuvi_mac,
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
</style>
</head>
<body>
<h2>BD35 fridge controller</h2>
<div class="card" id="st">Loading...</div>
<div class="card">
<button onclick="post('/api/normal')">Normal</button>
<button onclick="post('/api/boost')">Boost</button>
<button onclick="post('/api/defrost')">Defrost</button>
<button onclick="post('/api/failsafe')">Fail-safe</button>
</div>
<div class="card">
<label>Profile <select id="profile"><option>fridge</option><option>freezer</option></select></label>
<label>Setpoint F <input id="set_f" type="number" step="0.1"/></label>
<label>Hysteresis F <input id="hyst_f" type="number" step="0.1"/></label>
<label>Ruuvi MAC <input id="mac"/></label>
<label>LED brightness <input id="led_bri" type="range" min="5" max="100" step="1"/></label>
<label><input id="night_dim" type="checkbox"/> Night dim (25% brightness)</label>
<button onclick="saveCfg()">Save config</button>
</div>
<script>
async function refresh(){
  const r = await fetch('/api/status');
  const j = await r.json();
  document.getElementById('st').textContent =
    j.temp_f.toFixed(1)+' F  mode '+j.mode+
    '  rpm '+j.target_rpm+'  duty '+j.pwm_duty_pct+'%'+
    '  relay '+(j.relay_on?'on':'off')+
    '  age '+j.ruuvi_age_s+'s  batt '+j.ruuvi_batt_v+' V';
  document.getElementById('set_f').value = j.setpoint_f;
  document.getElementById('hyst_f').value = j.hysteresis_f;
  document.getElementById('profile').value = j.profile;
  document.getElementById('mac').value = j.ruuvi_mac;
  document.getElementById('led_bri').value = j.led_brightness_pct;
  document.getElementById('night_dim').checked = !!j.night_dim;
}
async function post(url){
  await fetch(url,{method:'POST'});
  refresh();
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
  await fetch('/api/config',{method:'POST',headers:{'Content-Type':'application/json'},body:JSON.stringify(body)});
  refresh();
}
refresh();
setInterval(refresh, 3000);
</script>
</body>
</html>
)HTML";

static void handle_root() { g_http.send_P(200, "text/html", INDEX_HTML); }

static void queue_cmd(Command cmd) {
  g_pending_cmd = cmd;
  send_json_status();
}

static bool parse_mac(const char* in, char* out, size_t out_len) {
  if (!in || !out || out_len < 18) {
    return false;
  }
  unsigned int b[6];
  if (sscanf(in, "%x:%x:%x:%x:%x:%x", &b[0], &b[1], &b[2], &b[3], &b[4], &b[5]) != 6) {
    return false;
  }
  for (int i = 0; i < 6; i++) {
    if (b[i] > 255) {
      return false;
    }
  }
  snprintf(out, out_len, "%02X:%02X:%02X:%02X:%02X:%02X", b[0], b[1], b[2], b[3], b[4], b[5]);
  return true;
}

static void handle_config() {
  String body = g_http.arg("plain");
  if (body.length() == 0) {
    g_http.send(400, "application/json", "{\"ok\":false,\"error\":\"empty body\"}");
    return;
  }

  // Tiny parser so we do not need a JSON library on the ESP32.
  auto find_num = [&](const char* key, float* dest) -> bool {
    const int i = body.indexOf(key);
    if (i < 0) {
      return false;
    }
    const int colon = body.indexOf(':', i);
    if (colon < 0) {
      return false;
    }
    *dest = body.substring(colon + 1).toFloat();
    return true;
  };

  if (body.indexOf("freezer") >= 0) {
    const float keep_set = g_cfg.setpoint_f;
    const float keep_h = g_cfg.hysteresis_f;
    controller_default_config(&g_cfg, Profile::Freezer);
    g_cfg.setpoint_f = keep_set;
    g_cfg.hysteresis_f = keep_h;
    g_cfg.pwm_cal = g_ctrl.config().pwm_cal;
  } else if (body.indexOf("fridge") >= 0) {
    const float keep_set = g_cfg.setpoint_f;
    const float keep_h = g_cfg.hysteresis_f;
    PwmCalTable keep_cal = g_cfg.pwm_cal;
    controller_default_config(&g_cfg, Profile::Fridge);
    g_cfg.setpoint_f = keep_set;
    g_cfg.hysteresis_f = keep_h;
    g_cfg.pwm_cal = keep_cal;
  }

  float v = 0;
  if (find_num("setpoint_f", &v)) {
    g_cfg.setpoint_f = v;
  }
  if (find_num("hysteresis_f", &v) && v >= 0.2f && v <= 10.0f) {
    g_cfg.hysteresis_f = v;
  }
  if (find_num("min_on_s", &v) && v >= 0 && v <= 1800) {
    g_cfg.min_on_s = (uint32_t)v;
  }
  if (find_num("min_off_s", &v) && v >= 0 && v <= 1800) {
    g_cfg.min_off_s = (uint32_t)v;
  }
  if (find_num("stale_s", &v) && v >= 30 && v <= 7200) {
    g_cfg.stale_s = (uint32_t)v;
  }
  if (find_num("led_brightness_pct", &v)) {
    g_led_brightness_pct = led_clamp_brightness((int)(v + 0.5f));
  }
  const int night_key = body.indexOf("night_dim");
  if (night_key >= 0) {
    const int colon = body.indexOf(':', night_key);
    if (colon >= 0) {
      String rest = body.substring(colon + 1);
      rest.trim();
      g_night_dim = rest.startsWith("true") || rest.startsWith("1");
    }
  }

  const int mac_key = body.indexOf("ruuvi_mac");
  if (mac_key >= 0) {
    const int q1 = body.indexOf('"', body.indexOf(':', mac_key));
    const int q2 = q1 >= 0 ? body.indexOf('"', q1 + 1) : -1;
    if (q1 >= 0 && q2 > q1) {
      char parsed[18];
      String mac = body.substring(q1 + 1, q2);
      if (parse_mac(mac.c_str(), parsed, sizeof(parsed))) {
        strncpy(g_ruuvi_mac, parsed, sizeof(g_ruuvi_mac) - 1);
      }
    }
  }

  // Optional PWM cal: "pwm_cal":[{"rpm":2000,"duty_pct":100}, ...]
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
    if (pwm_cal_validate(&t)) {
      g_cfg.pwm_cal = t;
    }
  }

  g_ctrl.set_config(g_cfg);
  save_nvs();
  send_json_status();
}

static void setup_http() {
  g_http.on("/", HTTP_GET, handle_root);
  g_http.on("/api/status", HTTP_GET, send_json_status);
  g_http.on("/api/boost", HTTP_POST, []() { queue_cmd(Command::EnterBoost); });
  g_http.on("/api/defrost", HTTP_POST, []() { queue_cmd(Command::EnterDefrost); });
  g_http.on("/api/failsafe", HTTP_POST, []() { queue_cmd(Command::EnterFailsafe); });
  g_http.on("/api/normal", HTTP_POST, []() { queue_cmd(Command::EnterNormal); });
  g_http.on("/api/config", HTTP_POST, handle_config);
}

void setup() {
  force_safe_pins();

  Serial.begin(115200);
  delay(20);
  Serial.println();
  Serial.print("BD35 controller ");
  Serial.println(FW_VERSION);

#if ENABLE_EXT_BUTTON
  pinMode(PIN_BUTTON, INPUT_PULLUP);
#endif
  ledcSetup(PWM_LEDC_CHANNEL, PWM_FREQ_HZ, PWM_RES_BITS);
  ledcAttachPin(PIN_COMP_PWM, PWM_LEDC_CHANNEL);
  ledcWrite(PWM_LEDC_CHANNEL, 0);

#if ENABLE_STATUS_LED
  ledcSetup(LED_LEDC_CHANNEL, LED_PWM_FREQ_HZ, LED_PWM_RES_BITS);
  ledcAttachPin(PIN_STATUS_LED, LED_LEDC_CHANNEL);
  ledcWrite(LED_LEDC_CHANNEL, STATUS_LED_ACTIVE_HIGH ? 0 : duty_pct_to_ledc(100.0f, LED_PWM_RES_BITS));
#endif
  force_safe_pins();

  load_nvs();
  memset(&g_out, 0, sizeof(g_out));
  g_out.mode = Mode::BootWait;

  start_ble();
  setup_http();
  wifi_begin_nonblocking();

  esp_task_wdt_init(WDT_TIMEOUT_S, true);
  esp_task_wdt_add(NULL);
}

void loop() {
  esp_task_wdt_reset();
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

  ControllerInputs in;
  in.now_ms = now;
  in.reading_valid = g_have_reading;
  in.temp_f = g_temp_f;
  in.last_reading_ms = g_last_reading_ms;
  in.ever_had_reading = g_have_reading;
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
