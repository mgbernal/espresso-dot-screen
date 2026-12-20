#include "timemore_dot.h"
#include <cmath>
#include <cstdio>
#include <cstring>
#include "esphome/core/log.h"

namespace esphome::timemore_dot {

static const char *const TAG = "timemore_dot";

// On the heap: the static RAM of this board must not grow
struct Radio {
  timemore::Llegadas llegadas;
  timemore::Ritmo ritmo;
  esp_gattc_cb_t esphome{nullptr};
};
static Radio *radio = nullptr;

// Bluetooth task. ESPHome queues the event until its loop is free, up to a frame of the display later: note the time now.
static void al_llegar(esp_gattc_cb_event_t event, esp_gatt_if_t gattc_if, esp_ble_gattc_cb_param_t *param) {
  if (event == ESP_GATTC_NOTIFY_EVT)
    radio->llegadas.llega(param->notify.value, param->notify.value_len, millis());
  radio->esphome(event, gattc_if, param);
}

void TimemoreDot::dump_config() { ESP_LOGCONFIG(TAG, "Timemore Black Mirror Dot (auto-discovery)"); }

void TimemoreDot::set_status_(const char *status) {
  ESP_LOGI(TAG, "== %s", status);
  this->status_->publish_state(status);
}

// Runs before the BLE client sees the same advertisement, so handing it the address is enough to make it connect.
bool TimemoreDot::parse_device(const espbt::ESPBTDevice &device) {
  bool match = strncmp(device.get_name().c_str(), "TIMEMORE_Dot", 12) == 0;
  // Passive scans carry no name: FF FF <01|02 broadcast type> <01 = Dot>.
  for (const auto &m : device.get_manufacturer_datas()) {
    if (m.uuid == espbt::ESPBTUUID::from_uint16(0xFFFF) && m.data.size() == 2 &&
        (m.data[0] == 0x01 || m.data[0] == 0x02) && m.data[1] == 0x01)
      match = true;
  }
  if (!match || this->parent()->state() != espbt::ClientState::IDLE)
    return false;
  if (this->parent()->get_address() != device.address_uint64()) {
    this->parent()->set_address(device.address_uint64());
    ESP_LOGI(TAG, "Dot found: %s (RSSI %d)", this->parent()->address_str(), device.get_rssi());
  }
  this->set_status_("Conectando");
  return false;
}

void TimemoreDot::gattc_event_handler(esp_gattc_cb_event_t event, esp_gatt_if_t gattc_if,
                                      esp_ble_gattc_cb_param_t *param) {
  switch (event) {
    case ESP_GATTC_SEARCH_CMPL_EVT: {
      auto *tx = this->parent()->get_characteristic(0xFFF0, 0xFFF1);
      auto *rx = this->parent()->get_characteristic(0xFFF0, 0xFFF2);
      if (tx == nullptr || rx == nullptr) {
        ESP_LOGE(TAG, "Service FFF0 (FFF1/FFF2) not found");
        this->parent()->disconnect();
        break;
      }
      this->notify_handle_ = tx->handle;
      this->write_handle_ = rx->handle;
      // The Dot only streams over an encrypted link, so pair before subscribing.
      this->set_status_("Cifrando enlace");
      const esp_err_t err = this->parent()->pair();
      if (err != ESP_OK) {
        ESP_LOGE(TAG, "Could not start encryption: %d", err);
        this->parent()->disconnect();
      }
      break;
    }
    case ESP_GATTC_REG_FOR_NOTIFY_EVT:
      if (param->reg_for_notify.handle != this->notify_handle_)
        break;
      if (param->reg_for_notify.status != ESP_GATT_OK) {
        ESP_LOGE(TAG, "Subscribing to FFF1 failed: %d", param->reg_for_notify.status);
        this->parent()->disconnect();
        break;
      }
      this->node_state = espbt::ClientState::ESTABLISHED;
      this->ready_ = true;
      this->set_status_("Conectada");
      if (this->listener_ != nullptr)
        this->listener_->on_connection(true);
      this->enlace_rapido_();
      this->set_timeout("init", 500, [this]() {
        this->send_(timemore::OP_WRITE, timemore::CMD_UNIT, {0x00});  // grams
        this->send_frame_(timemore::mode_standard());
        this->send_(timemore::OP_READ, timemore::CMD_BATTERY);
        this->send_(timemore::OP_READ, timemore::CMD_FIRMWARE);
      });
      break;
    case ESP_GATTC_NOTIFY_EVT:
      if (param->notify.handle == this->notify_handle_) {
        const uint32_t ms = radio == nullptr ? millis()
                                             : radio->llegadas.de(param->notify.value, param->notify.value_len, millis());
        this->parser_.feed(param->notify.value, param->notify.value_len,
                           [this, ms](const timemore::Frame &f) { this->on_frame_(f, ms); });
      }
      break;
    case ESP_GATTC_CLOSE_EVT:
    case ESP_GATTC_DISCONNECT_EVT:
      this->cancel_timeout("init");
      this->cancel_timeout("enlace");
      espbt::global_esp32_ble_tracker->set_scan_continuous(true);  // it starts again as soon as the client is idle
      this->ready_ = false;
      this->notify_handle_ = this->write_handle_ = 0;
      this->frames_ = 0;
      this->parser_.reset();
      this->set_status_("Buscando báscula");
      if (this->listener_ != nullptr)
        this->listener_->on_connection(false);
      break;
    default:
      break;
  }
}

void TimemoreDot::gap_event_handler(esp_gap_ble_cb_event_t event, esp_ble_gap_cb_param_t *param) {
  if (event != ESP_GAP_BLE_AUTH_CMPL_EVT || this->notify_handle_ == 0 || this->ready_)
    return;
  auto &auth = param->ble_security.auth_cmpl;
  if (!this->parent()->check_addr(auth.bd_addr))
    return;
  if (!auth.success) {
    ESP_LOGE(TAG, "Pairing failed (0x%02X); clearing the bond and retrying", auth.fail_reason);
    esp_ble_remove_bond_device(auth.bd_addr);
    this->parent()->disconnect();
    return;
  }
  const esp_err_t err = this->parent()->register_for_notify(this->notify_handle_);
  if (err != ESP_OK) {
    ESP_LOGE(TAG, "register_for_notify: %d", err);
    this->parent()->disconnect();
  }
}

bool TimemoreDot::send_frame_(std::vector<uint8_t> frame) {
  if (!this->ready_)
    return false;
  const esp_err_t err =
      esp_ble_gattc_write_char(this->parent()->get_gattc_if(), this->parent()->get_conn_id(), this->write_handle_,
                               frame.size(), frame.data(), ESP_GATT_WRITE_TYPE_NO_RSP, ESP_GATT_AUTH_REQ_NONE);
  if (err != ESP_OK)
    ESP_LOGW(TAG, "Writing command 0x%02X failed: %d", frame[3], err);
  return err == ESP_OK;
}

// Once connected, the radio is for the scale: no more scanning, and a short interval (by default, 30 to 50 ms).
void TimemoreDot::enlace_rapido_() {
  if (radio == nullptr)
    radio = new Radio();  // NOLINT(cppcoreguidelines-owning-memory)
  radio->ritmo = {};
  const esp_gattc_cb_t cb = esp_ble_gattc_get_callback();
  if (cb != nullptr && cb != al_llegar) {
    radio->esphome = cb;
    esp_ble_gattc_register_callback(al_llegar);
  }
  espbt::global_esp32_ble_tracker->stop_scan();
  esp_ble_conn_update_params_t p = {};
  memcpy(p.bda, this->parent()->get_remote_bda(), sizeof(esp_bd_addr_t));
  p.min_int = 8;   // x 1.25 = 10 ms
  p.max_int = 12;  // 15 ms
  p.latency = 0;
  p.timeout = 400;  // x 10 = 4 s
  const esp_err_t err = esp_ble_gap_update_conn_params(&p);
  if (err != ESP_OK)
    ESP_LOGW(TAG, "update_conn_params: %d", err);
  this->set_timeout("enlace", 3000, [this]() {
    esp_gap_conn_params_t c = {};
    if (esp_ble_get_current_conn_params(this->parent()->get_remote_bda(), &c) == ESP_OK)
      ESP_LOGI(TAG, "Link: every %.2f ms, latency %u, timeout %u ms", c.interval * 1.25f, c.latency, c.timeout * 10);
  });
}

void TimemoreDot::ritmo_(uint32_t ms) {
  if (radio == nullptr)
    return;
  auto &r = radio->ritmo;
  r.peso(ms, millis());
  if (ms - r.desde < 10000)
    return;
  ESP_LOGI(TAG, "Rhythm: %u weights, every %.1f ms (longest gap %u); waited %.1f ms (longest %u)", (unsigned) r.n,
           r.media(), (unsigned) r.hueco_max, r.espera(), (unsigned) r.espera_max);
  r = {};
  r.peso(ms, ms);
}

void TimemoreDot::on_frame_(const timemore::Frame &f, uint32_t ms) {
  if (!f.crc_ok && !this->crc_warned_) {
    this->crc_warned_ = true;
    ESP_LOGW(TAG, "CRC mismatch in a received frame (cmd 0x%02X); accepting frames anyway", f.cmd);
  }
  if (this->frames_++ == 0)
    ESP_LOGI(TAG, "First frame: op=%u cmd=0x%02X len=%u crc=%s", f.op, f.cmd, (unsigned) f.len,
             f.crc_ok ? "ok" : "BAD");

  // Raw samples while the proof of concept is being validated: the first frames in hex, then one weight per second.
  if (this->frames_ <= 5) {
    char hex[3 * (timemore::HEADER + timemore::MAX_PAYLOAD + timemore::TRAILER) + 1] = {};
    const uint8_t *raw = f.payload - timemore::HEADER;
    const size_t total = timemore::HEADER + f.len + timemore::TRAILER;
    for (size_t i = 0; i < total; i++)
      snprintf(hex + 3 * i, 4, "%02X ", raw[i]);
    ESP_LOGI(TAG, "RX %s(crc calc %04X)", hex, timemore::crc16(raw, total - timemore::TRAILER));
  }

  if (f.op == timemore::OP_WRITE) {
    ESP_LOGI(TAG, "Command 0x%02X: %s", f.cmd, f.len && f.payload[0] == 1 ? "ok" : "failed");
    return;
  }
  timemore::Weight w;
  if (timemore::decode_weight(f, w)) {
    this->ritmo_(ms);
    // It zeroed itself (or everything was lifted at once): if its mode was changed on the scale, put it back
    const float antes = this->weight_->get_raw_state();
    if (w.grams == 0.0f && std::fabs(antes) > 5.0f && uint16_t(millis() / 100 - this->tare_ds_) > 15) {
      ESP_LOGW(TAG, "Zeroed by itself from %.1f g; asking for the standard mode", antes);
      this->send_frame_(timemore::mode_standard());
    }
    this->weight_->publish_state(w.grams);
    this->flow_->publish_state(w.flow);
    this->timer_->publish_state(w.seconds);
    if (this->listener_ != nullptr)
      this->listener_->on_weight(w.grams, w.flow, ms);
    if (millis() - this->last_log_ >= 1000) {
      this->last_log_ = millis();
      ESP_LOGI(TAG, "%.1f g  %.1f g/s  %u s", w.grams, w.flow, w.seconds);
    }
    if (w.overload)
      ESP_LOGW(TAG, "Overload");
  } else if (f.cmd == timemore::CMD_BATTERY && f.len >= 2) {
    this->battery_->publish_state(f.payload[1]);
    if (this->listener_ != nullptr)
      this->listener_->on_battery(f.payload[1]);
    ESP_LOGI(TAG, "Battery: %u %%", f.payload[1]);
  } else if (f.cmd == timemore::CMD_FIRMWARE) {
    ESP_LOGI(TAG, "Scale firmware: %.*s", (int) f.len, (const char *) f.payload);
  }
}

}  // namespace esphome::timemore_dot
