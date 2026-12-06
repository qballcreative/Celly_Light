// Celly Light - Improv protocol tests (run: sh test/improv/run.sh)
#include "../../src/ImprovProto.h"
#include <cstdio>
#include <vector>
#include <string>
static int fails = 0, checks = 0;
#define CHECK(c) do { checks++; if (!(c)) { fails++; printf("FAIL line %d: %s\n", __LINE__, #c); } } while (0)

static std::vector<uint8_t> wifiPacket(const std::string& ssid, const std::string& pass) {
  std::vector<uint8_t> body = {improv::CMD_WIFI_SETTINGS, 0, (uint8_t)ssid.size()};
  body.insert(body.end(), ssid.begin(), ssid.end());
  body.push_back((uint8_t)pass.size());
  body.insert(body.end(), pass.begin(), pass.end());
  body[1] = (uint8_t)(body.size() - 2);
  uint8_t out[300]; size_t n = improv::build(out, improv::RPC, body.data(), (uint8_t)body.size());
  return std::vector<uint8_t>(out, out + n);
}

int main() {
  // 1. a packet surrounded by noise that includes the serial command letters
  improv::Parser p;
  std::string noise = "gswIMPRXio";
  int notImprov = 0, packets = 0;
  std::vector<uint8_t> stream(noise.begin(), noise.end());
  auto pkt = wifiPacket("Home gwis", "p@ss word!");
  stream.insert(stream.end(), pkt.begin(), pkt.end());
  stream.push_back('s');
  char ssid[33], pass[65];
  for (uint8_t b : stream) {
    improv::Feed f = p.feed(b);
    if (f == improv::NOT_IMPROV) notImprov++;
    if (f == improv::PACKET) {
      packets++;
      CHECK(p.type == improv::RPC);
      CHECK(improv::parseWifi(p.data, p.len, ssid, sizeof ssid, pass, sizeof pass));
      CHECK(std::string(ssid) == "Home gwis");
      CHECK(std::string(pass) == "p@ss word!");
    }
  }
  CHECK(packets == 1);
  // noise chars g,s,w,X,i,o + the trailing newline and 's' pass through; "IMPR" is swallowed
  CHECK(notImprov == 8);

  // 2. a corrupted checksum is rejected
  auto bad = wifiPacket("a", "b"); bad[bad.size() - 2] ^= 0x55;
  improv::Parser p2; int got = 0;
  for (uint8_t b : bad) if (p2.feed(b) == improv::BAD_PACKET) got++;
  CHECK(got == 1);

  // 3. builder: checksum is the byte sum, newline at the end
  uint8_t s = improv::STATE_AUTHORIZED, out[16];
  size_t n = improv::build(out, improv::CURRENT_STATE, &s, 1);
  unsigned sum = 0; for (size_t i = 0; i < 10; i++) sum += out[i];
  CHECK(n == 12 && out[10] == (uint8_t)sum && out[11] == '\n');
  CHECK(memcmp(out, "IMPROV\x01\x01\x01\x02", 10) == 0);

  // 4. RPC result: device info
  const char* info[] = {"Celly Light", "0.1.9", "ESP32-S3", "Celly Light"};
  uint8_t body[256]; size_t bl = improv::rpcResult(body, improv::CMD_GET_INFO, info, 4);
  CHECK(body[0] == improv::CMD_GET_INFO && body[1] == bl - 2 && body[2] == 11 && memcmp(body + 3, "Celly Light", 11) == 0);
  CHECK(improv::rpcResult(body, improv::CMD_GET_NETWORKS, nullptr, 0) == 2 && body[1] == 0);

  // 5. malformed wifi bodies
  uint8_t m1[] = {improv::CMD_WIFI_SETTINGS, 5, 9, 'a', 'b'};          // ssid length past the end
  CHECK(!improv::parseWifi(m1, sizeof m1, ssid, sizeof ssid, pass, sizeof pass));
  uint8_t m2[] = {improv::CMD_WIFI_SETTINGS, 2, 0, 0};                 // empty ssid
  CHECK(!improv::parseWifi(m2, sizeof m2, ssid, sizeof ssid, pass, sizeof pass));
  uint8_t m3[] = {improv::CMD_WIFI_SETTINGS, 3, 1, 'x', 0};            // open network, no password
  CHECK(improv::parseWifi(m3, sizeof m3, ssid, sizeof ssid, pass, sizeof pass) && std::string(ssid) == "x" && pass[0] == 0);

  printf("%d/%d Improv checks passed\n", checks - fails, checks);
  return fails ? 1 : 0;
}
