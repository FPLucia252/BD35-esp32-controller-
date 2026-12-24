#include "ruuvi_mac.h"

#include <stdio.h>
#include <string.h>

static void mac_to_upper(char* mac) {
  for (char* p = mac; *p; p++) {
    if (*p >= 'a' && *p <= 'f') {
      *p = (char)(*p - 32);
    }
  }
}

bool ruuvi_mac_normalize(const char* in, char* out, size_t out_len) {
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

bool ruuvi_mac_is_any(const char* mac) {
  if (!mac || mac[0] == '\0') {
    return true;
  }
  char norm[18];
  if (!ruuvi_mac_normalize(mac, norm, sizeof(norm))) {
    return false;
  }
  return strcmp(norm, "00:00:00:00:00:00") == 0;
}

bool ruuvi_mac_equal(const char* a, const char* b) {
  char aa[18];
  char bb[18];
  if (!ruuvi_mac_normalize(a, aa, sizeof(aa)) || !ruuvi_mac_normalize(b, bb, sizeof(bb))) {
    return false;
  }
  mac_to_upper(aa);
  mac_to_upper(bb);
  return strcmp(aa, bb) == 0;
}

bool ruuvi_mac_accept(const char* configured_mac, char* locked_mac, size_t locked_len,
                      const char* seen_mac) {
  char seen[18];
  if (!ruuvi_mac_normalize(seen_mac, seen, sizeof(seen))) {
    return false;
  }

  if (!ruuvi_mac_is_any(configured_mac)) {
    return ruuvi_mac_equal(configured_mac, seen);
  }

  if (!locked_mac || locked_len < 18) {
    return false;
  }

  if (ruuvi_mac_is_any(locked_mac)) {
    strncpy(locked_mac, seen, locked_len - 1);
    locked_mac[locked_len - 1] = 0;
    return true;
  }

  return ruuvi_mac_equal(locked_mac, seen);
}
