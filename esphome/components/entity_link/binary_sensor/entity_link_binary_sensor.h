#pragma once

#include "esphome/components/binary_sensor/binary_sensor.h"
#include "../entity_link.h"

namespace esphome {
namespace entity_link {

class EntityLinkBinarySensor : public binary_sensor::BinarySensor, public LinkedEntity {
 public:
  bool accepts(const Descriptor &desc) const override { return desc.type == TYPE_BOOL || desc.type == TYPE_INT; }
  void apply(int32_t raw) override { this->publish_state(raw != 0); }
};

}  // namespace entity_link
}  // namespace esphome
