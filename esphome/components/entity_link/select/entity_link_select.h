#pragma once

#include "esphome/components/select/select.h"
#include "esphome/core/log.h"
#include "../entity_link.h"

namespace esphome {
namespace entity_link {

// The options configured in YAML are matched to the device's enum options
// by name.
class EntityLinkSelect : public select::Select, public LinkedEntity {
 public:
  bool accepts(const Descriptor &desc) const override {
    return desc.type == TYPE_ENUM && (desc.flags & FLAG_WRITABLE);
  }
  void apply(int32_t raw) override {
    if (raw < 0 || (size_t) raw >= this->desc_->options.size())
      return;
    const std::string &option = this->desc_->options[raw];
    if (this->index_of(option).has_value()) {
      this->publish_state(option);
    } else {
      ESP_LOGW("entity_link", "'%s' is not among the options of '%s'", option.c_str(), this->key_.c_str());
    }
  }

 protected:
  void control(size_t index) override {
    if (this->desc_ == nullptr)
      return;
    std::string option = this->option_at(index);
    for (size_t i = 0; i < this->desc_->options.size(); i++) {
      if (this->desc_->options[i] == option) {
        this->write(i);
        return;
      }
    }
    ESP_LOGW("entity_link", "The device has no option '%s' for '%s'", option.c_str(), this->key_.c_str());
  }
};

}  // namespace entity_link
}  // namespace esphome
