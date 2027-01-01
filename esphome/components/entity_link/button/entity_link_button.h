#pragma once

#include "esphome/components/button/button.h"
#include "../entity_link.h"

namespace esphome {
namespace entity_link {

class EntityLinkButton : public button::Button, public LinkedEntity {
 public:
  bool accepts(const Descriptor &desc) const override { return desc.type == TYPE_ACTION; }
  void apply(int32_t raw) override {}

 protected:
  void press_action() override { this->write(1); }
};

}  // namespace entity_link
}  // namespace esphome
