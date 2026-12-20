#undef NDEBUG
#include <cassert>
#include <algorithm>
#include <cstdio>
#include "../components/timemore_dot/protocol.h"
using namespace timemore;

int main() {
  assert(crc16((const uint8_t *) "123456789", 9) == 0x4B37);  // CRC-16/MODBUS check value

  auto tare = build(OP_WRITE, CMD_TARE);
  assert(tare.size() == 8 && tare[0] == 0xA5 && tare[2] == 3 && tare[3] == 0x0D);

  assert((mode_standard() == std::vector<uint8_t>{0xA5, 0x5A, 3, 8, 0, 2, 1, 0, 0xEB, 0x31}));

  // 123.4 g, 2.5 g/s, 37 s; then -5.0 g
  auto a = build(OP_NOTIFY, CMD_WEIGHT, {0, 0, 0x04, 0xD2, 0, 25, 0, 37, 0});
  auto b = build(OP_NOTIFY, CMD_WEIGHT, {0xFF, 0xFF, 0xFF, 0xCE, 0, 0, 0, 0, 1});
  std::vector<uint8_t> s{0x00, 0xA5, 0x99};  // garbage with a false start
  s.insert(s.end(), a.begin(), a.end());
  s.insert(s.end(), b.begin(), b.end());

  for (size_t chunk : {size_t(1), size_t(7), s.size()}) {
    Parser p;
    std::vector<Weight> got;
    for (size_t i = 0; i < s.size(); i += chunk)
      p.feed(s.data() + i, std::min(chunk, s.size() - i), [&](const Frame &f) {
        assert(f.crc_ok);
        Weight w;
        assert(decode_weight(f, w));
        got.push_back(w);
      });
    assert(got.size() == 2);
    assert(got[0].grams == 123.4f && got[0].flow == 2.5f && got[0].seconds == 37 && !got[0].overload);
    assert(got[1].grams == -5.0f && got[1].overload);
  }

  a[7] ^= 1;
  bool bad = false;
  Parser().feed(a.data(), a.size(), [&](const Frame &f) { bad = !f.crc_ok; });
  assert(bad);
  puts("protocol: all tests passed");
}
