#pragma once

#include <stddef.h>

// Normalize a BLE MAC into AA:BB:CC:DD:EE:FF. Returns false if the string
// is not six hex bytes.
bool ruuvi_mac_normalize(const char* in, char* out, size_t out_len);

bool ruuvi_mac_is_any(const char* mac);

bool ruuvi_mac_equal(const char* a, const char* b);

// Decide whether this advertisement MAC should be used.
// If configured_mac is a real tag, only that MAC is accepted.
// If configured_mac is empty or 00:00:00:00:00:00, lock onto the first
// valid MAC seen and ignore every other tag after that.
// locked_mac is RAM state, 18 bytes, start it empty or all zeros.
bool ruuvi_mac_accept(const char* configured_mac, char* locked_mac, size_t locked_len,
                      const char* seen_mac);
