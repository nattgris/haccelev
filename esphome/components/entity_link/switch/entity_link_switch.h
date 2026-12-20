#pragma once

#include "esphome/components/switch/switch.h"
#include "../entity_link.h"

namespace esphome {
namespace entity_link {

class EntityLinkSwitch : public switch_::Switch, public LinkedEntity {
 public:
  bool accepts(const Descriptor &desc) const override {
    return desc.type == TYPE_BOOL && (desc.flags & FLAG_WRITABLE);
  }
  void apply(int32_t raw) override { this->publish_state(raw != 0); }

 protected:
  // The state is published when the device confirms the write.
  void write_state(bool state) override { this->write(state ? 1 : 0); }
};

}  // namespace entity_link
}  // namespace esphome
