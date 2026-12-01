// Host test (Mac): OSC packets for the grandMA3 remote (osc.ino oscEncode, ma3.ino ma3Address), checked
// byte by byte against the OSC 1.0 format and the address syntax of the grandMA3 manual.
// Run: tools/test_ma3_osc.sh
#include <cstdio>
#include <cstdint>
#include <cstring>
#include <string>
struct String {  // the little of Arduino's String that the code uses
  std::string s;
  size_t length() const { return s.size(); }
  const char *c_str() const { return s.c_str(); }
};
enum { P_MA3PAGE, P_COUNT };
float params[P_COUNT];
String ma3Prefix;
#include "osc_section.inc"
#include "ma3_section.inc"

int fails = 0;
void check(bool ok, const char *what) {
  printf("%s  %s\n", ok ? "ok  " : "FAIL", what);
  if (!ok) fails++;
}

int main() {
  char a[48];
  params[P_MA3PAGE] = 1;
  ma3Address(a, sizeof(a), "Fader", 201);
  check(!strcmp(a, "/Page1/Fader201"), "no prefix: /Page1/Fader201");
  ma3Prefix.s = "gma3";
  ma3Address(a, sizeof(a), "Fader", 201);
  check(!strcmp(a, "/gma3/Page1/Fader201"), "prefix: /gma3/Page1/Fader201 (manual example)");
  params[P_MA3PAGE] = 0;
  ma3Address(a, sizeof(a), "Key", 101);
  check(!strcmp(a, "/gma3/Key101"), "page 0 = current page: /gma3/Key101");

  // float 50.0 to /gma3/Page1/Fader201
  params[P_MA3PAGE] = 1;
  ma3Address(a, sizeof(a), "Fader", 201);
  uint8_t buf[64];
  float v = 50.0f;
  uint32_t bits;
  memcpy(&bits, &v, 4);
  size_t n = oscEncode(buf, a, 'f', bits);
  // "/gma3/Page1/Fader201" = 20 chars -> 24 bytes with padding, ",f\0\0" 4, value 4
  check(n == 32, "packet length 32 (20 + pad to 24, type tag 4, value 4)");
  check(!memcmp(buf, "/gma3/Page1/Fader201\0\0\0\0", 24), "address padded with zeros to a multiple of 4");
  check(!memcmp(buf + 24, ",f\0\0", 4), "type tag ,f");
  check(buf[28] == 0x42 && buf[29] == 0x48 && buf[30] == 0 && buf[31] == 0, "50.0 as big-endian float (42 48 00 00)");
  n = oscEncode(buf, "/Page1/Fader202", 'i', 100);
  check(n == 24 && !memcmp(buf + 16, ",i\0\0", 4) && buf[20] == 0 && buf[23] == 100, "int 100: ,i and big-endian");
  n = oscEncode(buf, "/abc", 'i', 1);
  check(n == 16 && buf[4] == 0 && buf[5] == 0, "address of exactly 4 chars still gets 4 zero bytes");
  printf(fails ? "%d FAILED\n" : "all passed\n", fails);
  return fails ? 1 : 0;
}
