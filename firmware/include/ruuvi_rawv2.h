#pragma once

#include <stddef.h>
#include <stdint.h>

static const uint16_t RUUVI_COMPANY_ID = 0x0499;
static const uint8_t RUUVI_FORMAT_RAWV2 = 5;
static const size_t RUUVI_RAWV2_PAYLOAD_LEN = 24;
static const size_t RUUVI_RAWV2_MFG_LEN = 26;

struct RuuviRawV2 {
  bool valid;
  bool temp_valid;
  float temp_c;
  float humidity_pct;
  float pressure_pa;
  float battery_v;
  int tx_power_dbm;
  uint8_t movement;
  uint16_t sequence;
  uint8_t mac[6];
  bool mac_valid;
};

// Decode a RAWv2 payload that starts at the format byte (0x05), or a full
// manufacturer field that starts with company ID 0x99 0x04.
bool ruuvi_decode_rawv2(const uint8_t* data, size_t len, RuuviRawV2* out);

float c_to_f(float temp_c);
float f_to_c(float temp_f);
