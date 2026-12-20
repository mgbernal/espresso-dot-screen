#pragma once
// Timemore Black Mirror open protocol, without ESPHome dependencies so it can be tested on a PC.
// Frame: A5 5A | opcode | cmd | length (2, BE) | payload | CRC-16/MODBUS (2, BE)
#include <cstddef>
#include <cstdint>
#include <vector>

namespace timemore {

static constexpr uint8_t OP_NOTIFY = 0x01, OP_READ = 0x02, OP_WRITE = 0x03;
static constexpr uint8_t CMD_WEIGHT = 0x01, CMD_BATTERY = 0x05, CMD_UNIT = 0x06, CMD_MODE = 0x08, CMD_TARE = 0x0D, CMD_FIRMWARE = 0x10;
static constexpr size_t HEADER = 6, TRAILER = 2, MAX_PAYLOAD = 64;

inline uint16_t crc16(const uint8_t *data, size_t len) {
  uint16_t crc = 0xFFFF;
  for (size_t i = 0; i < len; i++) {
    crc ^= data[i];
    for (int b = 0; b < 8; b++)
      crc = (crc & 1) ? (crc >> 1) ^ 0xA001 : crc >> 1;
  }
  return crc;
}

inline std::vector<uint8_t> build(uint8_t op, uint8_t cmd, const std::vector<uint8_t> &payload = {}) {
  std::vector<uint8_t> f{0xA5, 0x5A, op, cmd, uint8_t(payload.size() >> 8), uint8_t(payload.size())};
  f.insert(f.end(), payload.begin(), payload.end());
  const uint16_t crc = crc16(f.data(), f.size());
  f.push_back(crc >> 8);
  f.push_back(crc & 0xFF);
  return f;
}

// Not in the official table; Beanconqueror sends it on connect. In the automatic modes the scale zeroes itself
// whenever something is put on it or taken off.
inline std::vector<uint8_t> mode_standard() { return build(OP_WRITE, CMD_MODE, {0x01, 0x00}); }

struct Frame {
  uint8_t op, cmd;
  const uint8_t *payload;
  size_t len;
  bool crc_ok;
};

struct Weight {
  float grams, flow;
  uint16_t seconds;
  bool overload;
};

// The spec leaves the weight unit open; 0.1 g is what the GaggiMate driver uses on real hardware.
inline bool decode_weight(const Frame &f, Weight &w) {
  if (f.cmd != CMD_WEIGHT || f.len < 9)
    return false;
  const uint8_t *p = f.payload;
  w.grams = int32_t(uint32_t(p[0]) << 24 | uint32_t(p[1]) << 16 | uint32_t(p[2]) << 8 | p[3]) / 10.0f;
  w.flow = int16_t(p[4] << 8 | p[5]) / 10.0f;
  w.seconds = uint16_t(p[6] << 8 | p[7]);
  w.overload = p[8] != 0;
  return true;
}

// Notifications are a byte stream: a frame may be split, or share a packet with the next one.
class Parser {
 public:
  void reset() { buf_.clear(); }

  template<typename F> void feed(const uint8_t *data, size_t len, F on_frame) {
    buf_.insert(buf_.end(), data, data + len);
    size_t pos = 0;
    while (buf_.size() - pos >= HEADER + TRAILER) {
      const uint8_t *p = buf_.data() + pos;
      const size_t n = size_t(p[4]) << 8 | p[5];
      if (p[0] != 0xA5 || p[1] != 0x5A || n > MAX_PAYLOAD) {
        pos++;  // resync
        continue;
      }
      const size_t total = HEADER + n + TRAILER;
      if (buf_.size() - pos < total)
        break;
      const uint16_t rx = uint16_t(p[HEADER + n] << 8 | p[HEADER + n + 1]);
      on_frame(Frame{p[2], p[3], p + HEADER, n, rx == crc16(p, HEADER + n)});
      pos += total;
    }
    buf_.erase(buf_.begin(), buf_.begin() + pos);
  }

 private:
  std::vector<uint8_t> buf_;
};

}  // namespace timemore
