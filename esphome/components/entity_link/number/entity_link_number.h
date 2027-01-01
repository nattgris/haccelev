#pragma once

#include "esphome/components/number/number.h"
#include "../entity_link.h"

#include <cmath>

namespace esphome {
namespace entity_link {

class EntityLinkNumber : public number::Number, public LinkedEntity {
 public:
  bool accepts(const Descriptor &desc) const override {
    return desc.type == TYPE_INT && (desc.flags & FLAG_WRITABLE);
  }
  void apply(int32_t raw) override { this->publish_state(this->desc_->to_float(raw)); }
  void set_unknown() override { this->publish_state(NAN); }

 protected:
  void control(float value) override {
    if (this->desc_ != nullptr)
      this->write(this->desc_->from_float(value));
  }
};

}  // namespace entity_link
}  // namespace esphome
