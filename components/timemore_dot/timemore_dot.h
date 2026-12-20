#pragma once
#include "esphome/components/ble_client/ble_client.h"
#include "esphome/components/esp32_ble_tracker/esp32_ble_tracker.h"
#include "esphome/components/sensor/sensor.h"
#include "esphome/components/text_sensor/text_sensor.h"
#include "esphome/core/component.h"
#include "llegadas.h"
#include "protocol.h"

namespace esphome::timemore_dot {

namespace espbt = esphome::esp32_ble_tracker;

// Quien quiera los datos sin pasar por los sensores (el componente espresso). Se llama desde el loop de ESPHome.
class DotListener {
 public:
  virtual void on_weight(float grams, float flow, uint32_t ms) = 0;  // ms = millis() when it reached the board
  virtual void on_battery(int percent) = 0;
  virtual void on_connection(bool connected) = 0;
};

class TimemoreDot : public Component, public ble_client::BLEClientNode, public espbt::ESPBTDeviceListener {
 public:
  void setup() override { this->set_status_("Buscando báscula"); }
  void loop() override {}
  void dump_config() override;
  float get_setup_priority() const override { return setup_priority::DATA; }

  bool parse_device(const espbt::ESPBTDevice &device) override;
  void gattc_event_handler(esp_gattc_cb_event_t event, esp_gatt_if_t gattc_if,
                           esp_ble_gattc_cb_param_t *param) override;
  void gap_event_handler(esp_gap_ble_cb_event_t event, esp_ble_gap_cb_param_t *param) override;

  void set_listener(DotListener *l) { this->listener_ = l; }
  bool tare() {
    this->tare_ds_ = uint16_t(millis() / 100);
    return this->send_(timemore::OP_WRITE, timemore::CMD_TARE);
  }

  void set_weight_sensor(sensor::Sensor *s) { this->weight_ = s; }
  void set_flow_sensor(sensor::Sensor *s) { this->flow_ = s; }
  void set_timer_sensor(sensor::Sensor *s) { this->timer_ = s; }
  void set_battery_sensor(sensor::Sensor *s) { this->battery_ = s; }
  void set_status_sensor(text_sensor::TextSensor *s) { this->status_ = s; }

 protected:
  void set_status_(const char *status);
  bool send_(uint8_t op, uint8_t cmd, const std::vector<uint8_t> &payload = {}) {
    return this->send_frame_(timemore::build(op, cmd, payload));
  }
  bool send_frame_(std::vector<uint8_t> frame);
  void on_frame_(const timemore::Frame &frame, uint32_t ms);
  void enlace_rapido_();
  void ritmo_(uint32_t ms);

  sensor::Sensor *weight_{nullptr}, *flow_{nullptr}, *timer_{nullptr}, *battery_{nullptr};
  text_sensor::TextSensor *status_{nullptr};
  DotListener *listener_{nullptr};
  timemore::Parser parser_;
  uint16_t notify_handle_{0}, write_handle_{0};
  bool ready_{false}, crc_warned_{false};
  uint16_t tare_ds_{0};  // tenths of a second, in the padding: the static RAM of this board must not grow
  uint32_t frames_{0}, last_log_{0};
};

}  // namespace esphome::timemore_dot
