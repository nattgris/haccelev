#pragma once

#include "esphome/components/sensor/sensor.h"
#include "../entity_link.h"

#include <cmath>

namespace esphome {
namespace entity_link {

class EntityLinkSensor : public sensor::Sensor, public LinkedEntity {
 public:
  bool accepts(const Descriptor &desc) const override { return desc.type != TYPE_ACTION; }
  void apply(int32_t raw) override { this->publish_state(this->desc_->to_float(raw)); }
  void set_unknown() override { this->publish_state(NAN); }
};

}  // namespace entity_link
}  // namespace esphome
