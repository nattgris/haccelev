#include "entity_link.h"
#include "esphome/core/log.h"

#include <cmath>
#include <cstdio>
#include <cstring>

namespace esphome {
namespace entity_link {

static const char *const TAG = "entity_link";

static const uint8_t PREAMBLE = 0x55;
static const uint8_t FLAG_REPLY = 0x80;
static const uint8_t FLAG_ERROR = 0x40;

static const uint8_t CMD_INFO = 0x10;
static const uint8_t CMD_DESCRIBE = 0x11;
static const uint8_t CMD_POLL0 = 0x12;
static const uint8_t CMD_GET_ALL = 0x14;
static const uint8_t CMD_SET = 0x15;

static const uint8_t ERR_CHECKSUM = 0x0d;

static const uint8_t MAX_RESENDS = 3;
// Retry interval for INFO while the device does not answer.
static const uint32_t CONNECT_INTERVAL = 1000;
static const uint32_t FULL_READ_INTERVAL = 30000;
static const size_t MAX_FRAME = 1024 + 3;

static uint16_t crc16_modbus(const uint8_t *data, size_t len) {
  uint16_t crc = 0xffff;
  while (len--) {
    crc ^= *data++;
    for (int i = 0; i < 8; i++)
      crc = (crc & 1) ? (crc >> 1) ^ 0xa001 : crc >> 1;
  }
  return crc;
}

static std::vector<uint8_t> cobs_encode(const std::vector<uint8_t> &in) {
  std::vector<uint8_t> out;
  out.reserve(in.size() + in.size() / 254 + 2);
  size_t code_pos = 0;
  uint8_t code = 1;
  out.push_back(0);
  for (uint8_t b : in) {
    if (b == 0) {
      out[code_pos] = code;
      code_pos = out.size();
      out.push_back(0);
      code = 1;
    } else {
      out.push_back(b);
      if (++code == 0xff) {
        out[code_pos] = code;
        code_pos = out.size();
        out.push_back(0);
        code = 1;
      }
    }
  }
  out[code_pos] = code;
  return out;
}

static bool cobs_decode(const std::vector<uint8_t> &in, std::vector<uint8_t> *out) {
  out->clear();
  size_t i = 0;
  while (i < in.size()) {
    uint8_t code = in[i];
    if (code == 0)
      return false;
    size_t end = i + code;
    size_t avail = std::min(end, in.size());
    out->insert(out->end(), in.begin() + i + 1, in.begin() + avail);
    if (end > in.size()) {
      // COBS/R: the code byte doubles as the last data byte.
      out->push_back(code);
    } else if (code < 0xff && end < in.size()) {
      out->push_back(0);
    }
    i = end;
  }
  return true;
}

static int32_t get_i32(const uint8_t *p) {
  return (int32_t) ((uint32_t) p[0] | (uint32_t) p[1] << 8 | (uint32_t) p[2] << 16 | (uint32_t) p[3] << 24);
}

static void put_i32(std::vector<uint8_t> *v, int32_t x) {
  for (int i = 0; i < 4; i++)
    v->push_back((uint32_t) x >> (8 * i));
}

float Descriptor::to_float(int32_t raw) const { return raw / std::pow(10.0f, this->decimals); }

int32_t Descriptor::from_float(float value) const { return (int32_t) lroundf(value * std::pow(10.0f, this->decimals)); }

std::string Descriptor::format(int32_t raw) const {
  char buf[24];
  switch (this->type) {
    case TYPE_ENUM:
      if (raw >= 0 && (size_t) raw < this->options.size())
        return this->options[raw];
      snprintf(buf, sizeof(buf), "?%d", (int) raw);
      return buf;
    case TYPE_BOOL:
      return raw ? "on" : "off";
    case TYPE_INT: {
      snprintf(buf, sizeof(buf), "%.*f", (int) this->decimals, this->to_float(raw));
      return this->unit.empty() ? std::string(buf) : std::string(buf) + " " + this->unit;
    }
    default:
      return "";
  }
}

void LinkedEntity::write(int32_t raw) {
  if (this->link_ == nullptr || this->index_ < 0) {
    ESP_LOGW(TAG, "'%s' is not connected to a device entity", this->key_.c_str());
    return;
  }
  this->link_->queue_write(this->index_, raw);
}

void EntityLink::setup() {
  for (auto *e : this->entities_)
    e->set_unknown();
  if (this->status_sensor_ != nullptr)
    this->status_sensor_->publish_initial_state(false);
}

void EntityLink::dump_config() {
  ESP_LOGCONFIG(TAG, "Entity link:");
  ESP_LOGCONFIG(TAG, "  Poll interval: %u ms", (unsigned) this->poll_interval_);
  ESP_LOGCONFIG(TAG, "  Reply timeout: %u ms", (unsigned) this->reply_timeout_);
  ESP_LOGCONFIG(TAG, "  Entities: %u", (unsigned) this->entities_.size());
}

void EntityLink::queue_write(int index, int32_t raw) {
  for (auto &w : this->writes_) {
    if (w.index == index) {
      w.value = raw;
      return;
    }
  }
  this->writes_.push_back({index, raw});
}

void EntityLink::send_request_(uint8_t cmd, const std::vector<uint8_t> &data) {
  std::vector<uint8_t> frame;
  frame.reserve(data.size() + 3);
  frame.push_back(cmd);
  frame.insert(frame.end(), data.begin(), data.end());
  uint16_t crc = crc16_modbus(frame.data(), frame.size());
  frame.push_back(crc & 0xff);
  frame.push_back(crc >> 8);

  std::vector<uint8_t> out = cobs_encode(frame);
  out.insert(out.begin(), PREAMBLE);
  out.push_back(0);

  this->request_ = std::move(out);
  this->request_cmd_ = cmd;
  this->retries_ = 0;
  this->waiting_ = true;
  this->request_time_ = millis();
  this->write_array(this->request_);
}

void EntityLink::start_next_request_() {
  uint32_t now = millis();

  switch (this->state_) {
    case State::INFO:
      // While disconnected, try once a second.
      if (!this->connected_ && now - this->request_time_ < CONNECT_INTERVAL && this->request_time_ != 0)
        return;
      this->send_request_(CMD_INFO, {});
      return;

    case State::DESCRIBE:
      this->send_request_(CMD_DESCRIBE, {this->next_index_});
      return;

    case State::GET_ALL:
      this->send_request_(CMD_GET_ALL, {this->next_index_});
      return;

    case State::POLLING:
      if (!this->writes_.empty()) {
        std::vector<uint8_t> data{(uint8_t) this->writes_.front().index};
        put_i32(&data, this->writes_.front().value);
        this->writes_.erase(this->writes_.begin());
        this->send_request_(CMD_SET, data);
        return;
      }
      if (now - this->last_full_read_ >= FULL_READ_INTERVAL) {
        this->next_index_ = 0;
        this->state_ = State::GET_ALL;
        this->send_request_(CMD_GET_ALL, {0});
        return;
      }
      if (now - this->last_poll_ >= this->poll_interval_) {
        this->last_poll_ = now;
        this->send_request_(CMD_POLL0 + this->poll_toggle_, {});
      }
      return;
  }
}

void EntityLink::loop() {
  // Receive.
  uint8_t b;
  while (this->available() && this->read_byte(&b)) {
    if (b == 0) {
      if (!this->rx_.empty()) {
        std::vector<uint8_t> frame;
        if (cobs_decode(this->rx_, &frame))
          this->handle_frame_(frame);
      }
      this->rx_.clear();
      this->rx_in_frame_ = false;
    } else if (!this->rx_in_frame_ && b == PREAMBLE) {
      this->rx_in_frame_ = true;
    } else {
      this->rx_in_frame_ = true;
      if (this->rx_.size() < MAX_FRAME + MAX_FRAME / 254 + 2)
        this->rx_.push_back(b);
    }
  }

  if (this->waiting_) {
    if (millis() - this->request_time_ >= this->reply_timeout_)
      this->handle_timeout_();
    return;
  }
  this->start_next_request_();
}

void EntityLink::handle_timeout_() {
  if (this->retries_ < MAX_RESENDS) {
    this->retries_++;
    this->request_time_ = millis();
    this->write_array(this->request_);
    return;
  }
  this->waiting_ = false;
  if (this->connected_)
    ESP_LOGW(TAG, "Device not responding");
  this->set_connected_(false);
  this->state_ = State::INFO;
}

void EntityLink::set_connected_(bool connected) {
  if (connected == this->connected_)
    return;
  this->connected_ = connected;
  if (this->status_sensor_ != nullptr)
    this->status_sensor_->publish_state(connected);
  if (!connected) {
    for (auto *e : this->entities_)
      e->set_unknown();
    this->forget_values_();
  }
}

void EntityLink::handle_frame_(const std::vector<uint8_t> &frame) {
  if (frame.size() < 3 || crc16_modbus(frame.data(), frame.size()) != 0) {
    ESP_LOGD(TAG, "Dropped a bad frame");
    return;
  }
  if (!this->waiting_)
    return;

  uint8_t reply = frame[0];
  const uint8_t *data = frame.data() + 1;
  size_t len = frame.size() - 3;

  if (reply & FLAG_ERROR) {
    uint8_t code = len > 0 ? data[0] : 0;
    if (code == ERR_CHECKSUM) {
      // The device received a damaged request: resend.
      this->handle_timeout_();
      return;
    }
    if ((reply & ~(FLAG_REPLY | FLAG_ERROR)) != this->request_cmd_)
      return;
    this->waiting_ = false;
    ESP_LOGW(TAG, "Request 0x%02x failed with error 0x%02x", this->request_cmd_, code);
    if (this->request_cmd_ != CMD_SET) {
      // Unexpected for anything but a write: start over.
      this->state_ = State::INFO;
    }
    return;
  }

  if (reply != (this->request_cmd_ | FLAG_REPLY))
    return;
  this->waiting_ = false;
  this->handle_reply_(this->request_cmd_, data, len);
}

void EntityLink::handle_reply_(uint8_t cmd, const uint8_t *data, size_t len) {
  switch (cmd) {
    case CMD_INFO: {
      if (len < 8) {
        ESP_LOGW(TAG, "Short INFO reply");
        return;
      }
      uint8_t version = data[0];
      uint8_t count = data[3];
      uint32_t hash = (uint32_t) get_i32(data + 4);
      std::string firmware((const char *) data + 8, len - 8);
      if (version != 1) {
        ESP_LOGE(TAG, "Unsupported protocol version %u", version);
        return;
      }
      ESP_LOGI(TAG, "Connected to '%s', %u entities", firmware.c_str(), count);
      if (!this->have_descriptors_ || hash != this->schema_hash_ || count != this->entity_count_) {
        // The entities point into descriptors_: unbind them first.
        for (auto *e : this->entities_)
          e->unbind();
        this->bindings_.clear();
        this->schema_hash_ = hash;
        this->entity_count_ = count;
        this->descriptors_.assign(count, Descriptor());
        this->have_descriptors_ = false;
        this->next_index_ = 0;
        this->state_ = count > 0 ? State::DESCRIBE : State::POLLING;
      } else {
        this->next_index_ = 0;
        this->state_ = State::GET_ALL;
      }
      return;
    }

    case CMD_DESCRIBE: {
      if (len < 1 || data[0] != this->next_index_ ||
          !this->parse_descriptor_(data + 1, len - 1, &this->descriptors_[this->next_index_])) {
        ESP_LOGW(TAG, "Bad DESCRIBE reply");
        this->state_ = State::INFO;
        return;
      }
      if (++this->next_index_ >= this->entity_count_) {
        this->have_descriptors_ = true;
        this->bind_entities_();
        this->next_index_ = 0;
        this->state_ = State::GET_ALL;
      }
      return;
    }

    case CMD_GET_ALL: {
      if (len < 1)
        return;
      unsigned start = data[0];
      size_t n = (len - 1) / 4;
      for (size_t i = 0; i < n; i++)
        this->apply_value_(start + i, get_i32(data + 1 + 4 * i));
      this->next_index_ = start + n;
      if (n == 0 || this->next_index_ >= this->entity_count_) {
        this->set_connected_(true);
        this->last_full_read_ = millis();
        this->state_ = State::POLLING;
      }
      return;
    }

    case CMD_POLL0:
    case CMD_POLL0 + 1:
      this->poll_toggle_ ^= 1;
      for (size_t i = 0; i + 5 <= len; i += 5)
        this->apply_value_(data[i], get_i32(data + i + 1));
      return;

    case CMD_SET:
      // Always published: if the device clamped the value back to the one
      // it had, Home Assistant must still drop the value it sent.
      if (len >= 5)
        this->apply_value_(data[0], get_i32(data + 1), true);
      return;
  }
}

bool EntityLink::parse_descriptor_(const uint8_t *data, size_t len, Descriptor *desc) {
  size_t pos = 0;
  auto get_str = [&](std::string *s) {
    if (pos >= len || pos + 1 + data[pos] > len)
      return false;
    s->assign((const char *) data + pos + 1, data[pos]);
    pos += 1 + data[pos];
    return true;
  };

  if (len < 15)
    return false;
  desc->type = data[0];
  desc->flags = data[1];
  desc->decimals = data[2];
  desc->min = get_i32(data + 3);
  desc->max = get_i32(data + 7);
  desc->step = get_i32(data + 11);
  pos = 15;
  if (!get_str(&desc->id) || !get_str(&desc->unit) || pos >= len)
    return false;
  uint8_t count = data[pos++];
  desc->options.assign(count, std::string());
  for (auto &option : desc->options) {
    if (!get_str(&option))
      return false;
  }
  return true;
}

void EntityLink::bind_entities_() {
  this->bindings_.assign(this->entity_count_, {});
  this->forget_values_();
  for (auto *e : this->entities_) {
    e->unbind();
    bool found = false;
    for (size_t i = 0; i < this->descriptors_.size(); i++) {
      const Descriptor &d = this->descriptors_[i];
      if (d.id != e->get_key())
        continue;
      found = true;
      if (!e->accepts(d)) {
        ESP_LOGE(TAG, "'%s' has a type this kind of entity cannot show", d.id.c_str());
        break;
      }
      e->bind(this, i, &d);
      this->bindings_[i].push_back(e);
      break;
    }
    if (!found)
      ESP_LOGE(TAG, "The device has no entity '%s'", e->get_key().c_str());
  }
}

void EntityLink::forget_values_() { this->values_.assign(this->bindings_.size(), VALUE_UNKNOWN); }

void EntityLink::apply_value_(int index, int32_t raw, bool force) {
  if (index < 0 || (size_t) index >= this->bindings_.size())
    return;
  if (!force && this->values_[index] == raw)
    return;
  this->values_[index] = raw;
  for (auto *e : this->bindings_[index])
    e->apply(raw);
}

}  // namespace entity_link
}  // namespace esphome
