#pragma once

// Gateway side of the entity link protocol, see doc/link-protocol.md in the
// accelev repository. Mirrors the entities of a device on a UART as ESPHome
// entities.

#include "esphome/core/component.h"
#include "esphome/components/uart/uart.h"
#include "esphome/components/binary_sensor/binary_sensor.h"

#include <cstdint>
#include <string>
#include <vector>

namespace esphome {
namespace entity_link {

enum EntityType : uint8_t {
  TYPE_INT = 0,
  TYPE_BOOL = 1,
  TYPE_ENUM = 2,
  TYPE_ACTION = 3,
};

static const uint8_t FLAG_WRITABLE = 0x01;

struct Descriptor {
  uint8_t type{0};
  uint8_t flags{0};
  uint8_t decimals{0};
  int32_t min{0};
  int32_t max{0};
  int32_t step{0};
  std::string id;
  std::string unit;
  std::vector<std::string> options;

  float to_float(int32_t raw) const;
  int32_t from_float(float value) const;
  std::string format(int32_t raw) const;
};

class EntityLink;

// Base of the ESPHome entities mirroring a device entity, matched by key
// (the device's entity id).
class LinkedEntity {
 public:
  void set_key(const char *key) { this->key_ = key; }
  const std::string &get_key() const { return this->key_; }

  // Whether this kind of ESPHome entity can mirror a device entity of the
  // given type.
  virtual bool accepts(const Descriptor &desc) const = 0;
  // A new value from the device.
  virtual void apply(int32_t raw) = 0;
  // The link is down: show that the value is unknown, where possible.
  virtual void set_unknown() {}

  void bind(EntityLink *link, int index, const Descriptor *desc) {
    this->link_ = link;
    this->index_ = index;
    this->desc_ = desc;
  }
  void unbind() {
    this->index_ = -1;
    this->desc_ = nullptr;
  }
  int get_index() const { return this->index_; }

 protected:
  // Request a write; the state is published from the device's reply.
  void write(int32_t raw);

  std::string key_;
  EntityLink *link_{nullptr};
  int index_{-1};
  const Descriptor *desc_{nullptr};
};

class EntityLink : public Component, public uart::UARTDevice {
 public:
  void setup() override;
  void loop() override;
  void dump_config() override;
  float get_setup_priority() const override { return setup_priority::DATA; }

  void set_poll_interval(uint32_t ms) { this->poll_interval_ = ms; }
  void set_reply_timeout(uint32_t ms) { this->reply_timeout_ = ms; }
  void set_status_sensor(binary_sensor::BinarySensor *s) { this->status_sensor_ = s; }
  void register_entity(LinkedEntity *e) { this->entities_.push_back(e); }

  // Queue a write of a device entity. A newer write to the same entity
  // replaces a queued one.
  void queue_write(int index, int32_t raw);

 protected:
  enum class State : uint8_t {
    INFO,
    DESCRIBE,
    GET_ALL,
    POLLING,
  };

  void send_request_(uint8_t cmd, const std::vector<uint8_t> &data);
  void start_next_request_();
  void handle_frame_(const std::vector<uint8_t> &frame);
  void handle_reply_(uint8_t cmd, const uint8_t *data, size_t len);
  void handle_timeout_();
  void set_connected_(bool connected);
  void bind_entities_();
  // Publish a value to the entities bound to it. Unless forced, a value
  // equal to the last one published is skipped, so the periodic full read
  // does not republish every entity.
  void apply_value_(int index, int32_t raw, bool force = false);
  void forget_values_();
  bool parse_descriptor_(const uint8_t *data, size_t len, Descriptor *desc);

  uint32_t poll_interval_{50};
  uint32_t reply_timeout_{250};
  binary_sensor::BinarySensor *status_sensor_{nullptr};
  std::vector<LinkedEntity *> entities_;

  State state_{State::INFO};
  bool connected_{false};
  bool have_descriptors_{false};
  uint32_t schema_hash_{0};
  uint8_t entity_count_{0};
  std::vector<Descriptor> descriptors_;
  // Entity index to LinkedEntity, built after DESCRIBE.
  std::vector<std::vector<LinkedEntity *>> bindings_;
  // The last value published per device entity, or VALUE_UNKNOWN.
  static constexpr int64_t VALUE_UNKNOWN = INT64_MIN;
  std::vector<int64_t> values_;
  uint8_t next_index_{0};

  // The request in flight, kept for resends.
  bool waiting_{false};
  std::vector<uint8_t> request_;
  uint8_t request_cmd_{0};
  uint8_t retries_{0};
  uint32_t request_time_{0};
  uint32_t last_poll_{0};
  uint32_t last_full_read_{0};
  uint8_t poll_toggle_{0};

  struct PendingWrite {
    int index;
    int32_t value;
  };
  std::vector<PendingWrite> writes_;

  // Receive state.
  std::vector<uint8_t> rx_;
  bool rx_in_frame_{false};
};

}  // namespace entity_link
}  // namespace esphome
