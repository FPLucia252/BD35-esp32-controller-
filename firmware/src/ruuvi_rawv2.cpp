#include "ruuvi_rawv2.h"

#include <string.h>

static int16_t read_i16_be(const uint8_t* p) {
  return (int16_t)((uint16_t)p[0] << 8 | (uint16_t)p[1]);
}

static uint16_t read_u16_be(const uint8_t* p) {
  return (uint16_t)((uint16_t)p[0] << 8 | (uint16_t)p[1]);
}

float c_to_f(float temp_c) { return temp_c * 9.0f / 5.0f + 32.0f; }

float f_to_c(float temp_f) { return (temp_f - 32.0f) * 5.0f / 9.0f; }

bool ruuvi_decode_rawv2(const uint8_t* data, size_t len, RuuviRawV2* out) {
  if (!data || !out) {
    return false;
  }
  memset(out, 0, sizeof(*out));

  const uint8_t* p = data;
  size_t n = len;

  if (n >= RUUVI_RAWV2_MFG_LEN && data[0] == 0x99 && data[1] == 0x04) {
    p = data + 2;
    n = len - 2;
  }

  if (n < RUUVI_RAWV2_PAYLOAD_LEN) {
    return false;
  }
  if (p[0] != RUUVI_FORMAT_RAWV2) {
    return false;
  }

  const int16_t temp_raw = read_i16_be(p + 1);
  if (temp_raw == (int16_t)0x8000) {
    out->temp_valid = false;
    out->temp_c = 0.0f;
  } else {
    out->temp_valid = true;
    out->temp_c = (float)temp_raw * 0.005f;
  }

  const uint16_t hum_raw = read_u16_be(p + 3);
  out->humidity_pct = (hum_raw == 0xFFFFu) ? -1.0f : (float)hum_raw * 0.0025f;

  const uint16_t press_raw = read_u16_be(p + 5);
  out->pressure_pa = (press_raw == 0xFFFFu) ? -1.0f : (float)press_raw + 50000.0f;

  const uint16_t power = read_u16_be(p + 13);
  const uint16_t batt_bits = (uint16_t)(power >> 5);
  const uint16_t tx_bits = (uint16_t)(power & 0x1Fu);
  if (batt_bits == 2047u) {
    out->battery_v = -1.0f;
  } else {
    out->battery_v = (float)(batt_bits + 1600u) / 1000.0f;
  }
  out->tx_power_dbm = (tx_bits == 31u) ? 0 : ((int)tx_bits * 2 - 40);

  out->movement = p[15];
  out->sequence = read_u16_be(p + 16);

  bool mac_all_ff = true;
  for (int i = 0; i < 6; i++) {
    out->mac[i] = p[18 + i];
    if (out->mac[i] != 0xFF) {
      mac_all_ff = false;
    }
  }
  out->mac_valid = !mac_all_ff;
  out->valid = out->temp_valid;
  return out->valid;
}
