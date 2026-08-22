#pragma once

#include "esphome/core/defines.h"
#if defined(USE_NETWORK) && defined(USE_ESP32)

#include "esphome/components/network/network_component.h"
#include "esphome/components/text_sensor/text_sensor.h"
#include "esphome/core/component.h"

namespace esphome::network_info {

#ifdef USE_NETWORK_DEFAULT_ROUTE_LISTENERS
class DefaultInterfaceNetworkInfo final : public Component,
                                          public text_sensor::TextSensor,
                                          public network::NetworkDefaultRouteListener {
 public:
  float get_setup_priority() const override { return setup_priority::AFTER_WIFI; }
  void setup() override;
  void dump_config() override;

  // NetworkDefaultRouteListener interface
  void on_default_interface_changed(const char *name) override;
};
#endif  // USE_NETWORK_DEFAULT_ROUTE_LISTENERS

}  // namespace esphome::network_info

#endif  // defined(USE_NETWORK) && defined(USE_ESP32)
