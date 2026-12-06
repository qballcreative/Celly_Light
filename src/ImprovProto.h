// Celly Light - QBall Creative - MIT licence
// Improv Wi-Fi serial protocol (https://www.improv-wifi.com/serial/): packet parser and builder.
// Plain C++ with no Arduino code, so it can be tested on a computer (test/improv).
#pragma once
#include <stdint.h>
#include <stddef.h>
#include <string.h>

namespace improv {

enum Type : uint8_t { CURRENT_STATE = 0x01, ERROR_STATE = 0x02, RPC = 0x03, RPC_RESULT = 0x04 };
enum State : uint8_t { STATE_AUTHORIZED = 0x02, STATE_PROVISIONING = 0x03, STATE_PROVISIONED = 0x04 };
enum Error : uint8_t { ERR_NONE = 0x00, ERR_INVALID_RPC = 0x01, ERR_UNKNOWN_RPC = 0x02,
                       ERR_UNABLE_TO_CONNECT = 0x03, ERR_UNKNOWN = 0xFF };
enum Command : uint8_t { CMD_WIFI_SETTINGS = 0x01, CMD_GET_STATE = 0x02, CMD_GET_INFO = 0x03, CMD_GET_NETWORKS = 0x04 };

static const uint8_t VERSION = 1;
static const char HEADER[6] = {'I', 'M', 'P', 'R', 'O', 'V'};

enum Feed : uint8_t { NOT_IMPROV = 0, CONSUMED = 1, PACKET = 2, BAD_PACKET = 3 };

// Feed bytes one at a time. NOT_IMPROV: the byte is not part of a packet (handle it yourself).
// PACKET: a full, valid packet is ready in type / data / len until the next feed().
struct Parser {
  uint8_t buf[264];
  uint16_t pos = 0;
  uint8_t type = 0, len = 0;
  const uint8_t* data = nullptr;

  Feed feed(uint8_t b) {
    if (pos < 6) {
      if (b == (uint8_t)HEADER[pos]) { buf[pos++] = b; return CONSUMED; }
      pos = 0;
      if (b == (uint8_t)HEADER[0]) { buf[pos++] = b; return CONSUMED; }
      return NOT_IMPROV;
    }
    buf[pos++] = b;
    if (pos == 7 && b != VERSION) { pos = 0; return BAD_PACKET; }
    if (pos < 9) return CONSUMED;                       // version, type, length
    uint16_t total = 9 + buf[8] + 1;                    // header + version + type + len + data + checksum
    if (pos < total) return CONSUMED;
    uint8_t sum = 0;
    for (uint16_t i = 0; i < total - 1; i++) sum += buf[i];
    pos = 0;
    if (sum != buf[total - 1]) return BAD_PACKET;
    type = buf[7]; len = buf[8]; data = buf + 9;
    return PACKET;
  }
};

// Whole packet into out (needs len + 11 bytes): header, version, type, len, data, checksum, newline.
inline size_t build(uint8_t* out, uint8_t type, const uint8_t* data, uint8_t len) {
  memcpy(out, HEADER, 6);
  out[6] = VERSION; out[7] = type; out[8] = len;
  if (len) memcpy(out + 9, data, len);
  uint8_t sum = 0;
  for (size_t i = 0; i < 9u + len; i++) sum += out[i];
  out[9 + len] = sum;
  out[10 + len] = '\n';
  return 11 + len;
}

// RPC result body: command, length, then each string as length + bytes. Returns its size (0 if too long).
inline size_t rpcResult(uint8_t* out, uint8_t cmd, const char* const* strs, int n) {
  size_t p = 2;
  for (int i = 0; i < n; i++) {
    size_t l = strlen(strs[i]);
    if (l > 255 || p + 1 + l > 255) return 0;
    out[p++] = (uint8_t)l;
    memcpy(out + p, strs[i], l); p += l;
  }
  out[0] = cmd; out[1] = (uint8_t)(p - 2);
  return p;
}

// Reads the SSID and password from a Wi-Fi settings RPC body (command byte first). False if malformed.
inline bool parseWifi(const uint8_t* d, uint8_t len, char* ssid, size_t ssidMax, char* pass, size_t passMax) {
  if (len < 4 || d[0] != CMD_WIFI_SETTINGS || (size_t)d[1] + 2 > len) return false;
  const uint8_t* p = d + 2; uint8_t rest = d[1];
  uint8_t sl = p[0];
  if (sl == 0 || (size_t)sl + 2 > rest || sl >= ssidMax) return false;
  uint8_t pl = p[1 + sl];
  if ((size_t)sl + 2 + pl > rest || pl >= passMax) return false;
  memcpy(ssid, p + 1, sl); ssid[sl] = 0;
  memcpy(pass, p + 2 + sl, pl); pass[pl] = 0;
  return true;
}

}  // namespace improv
