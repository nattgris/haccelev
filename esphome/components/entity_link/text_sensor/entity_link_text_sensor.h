#pragma once

#include "esphome/components/text_sensor/text_sensor.h"
#include "../entity_link.h"

namespace esphome {
namespace entity_link {

class EntityLinkTextSensor : public text_sensor::TextSensor, public LinkedEntity {
 public:
  bool accepts(const Descriptor &desc) const override { return desc.type != TYPE_ACTION; }
  void apply(int32_t raw) override { this->publish_state(this->desc_->format(raw)); }
};

}  // namespace entity_link
}  // namespace esphome
