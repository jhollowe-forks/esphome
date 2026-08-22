#pragma once
#include "esphome/core/defines.h"
#if defined(USE_NETWORK) && defined(USE_ESP32)
#include "esphome/core/component.h"
#ifdef USE_NETWORK_DEFAULT_ROUTE_LISTENERS
#include "esphome/core/helpers.h"
#endif

#if defined(USE_NETWORK_DEFAULT_ROUTE) || defined(USE_NETWORK_DEFAULT_ROUTE_LISTENERS)
// Forward declaration matching esp_netif's own typedef; avoids pulling esp_netif.h
// into this header.
using esp_netif_t = struct esp_netif_obj;
#endif

namespace esphome::network {

#ifdef USE_NETWORK_DEFAULT_ROUTE_LISTENERS
class NetworkDefaultRouteListener {
 public:
  virtual void on_default_interface_changed(const char *name) = 0;
};
#endif

class NetworkComponent final : public Component {
 public:
  void setup() override;
  // AFTER_BLUETOOTH: BLE controller must initialize before esp_netif_init per IDF guidance.
  float get_setup_priority() const override { return setup_priority::AFTER_BLUETOOTH; }

#if defined(USE_NETWORK_DEFAULT_ROUTE) || defined(USE_NETWORK_DEFAULT_ROUTE_LISTENERS)
  void loop() override;
#endif

#ifdef USE_NETWORK_DEFAULT_ROUTE_LISTENERS
  void add_default_route_listener(NetworkDefaultRouteListener *listener) {
    this->default_route_listeners_.push_back(listener);
  }
  const char *get_default_interface_name();
#endif

 protected:
#if defined(USE_NETWORK_DEFAULT_ROUTE) || defined(USE_NETWORK_DEFAULT_ROUTE_LISTENERS)
  // Last observed default netif.
  esp_netif_t *default_netif_{nullptr};
#endif

#ifdef USE_NETWORK_DEFAULT_ROUTE
  // Verify-lwIP-route interval for the settled state; keeps the global lwIP core
  // mutex off the hot loop path.
  static constexpr uint32_t ROUTE_CHECK_INTERVAL_MS = 1000;
  uint32_t last_route_check_{0};
#endif

#ifdef USE_NETWORK_DEFAULT_ROUTE_LISTENERS
  void notify_default_route_listeners_();

  // Pointer to esp-netif's interface descriptor storage.
  const char *default_interface_name_{""};
  StaticVector<NetworkDefaultRouteListener *, ESPHOME_NETWORK_DEFAULT_ROUTE_LISTENERS> default_route_listeners_;
#endif
};

extern NetworkComponent *global_network_component;

}  // namespace esphome::network
#endif
