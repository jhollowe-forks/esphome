#include "network_component.h"

#include "esphome/core/defines.h"
#if defined(USE_NETWORK) && defined(USE_ESP32)
#include "esphome/core/log.h"
#include "esp_err.h"
#include "esp_event.h"
#include "esp_netif.h"

#ifdef USE_NETWORK_DEFAULT_ROUTE
#include "esphome/core/application.h"
#include "esphome/core/helpers.h"
#include "esp_netif_net_stack.h"
#include "lwip/netif.h"
#ifdef USE_ETHERNET
#include "esphome/components/ethernet/ethernet_component.h"
#endif
#ifdef USE_WIFI
#include "esphome/components/wifi/wifi_component.h"
#endif
#endif

namespace esphome::network {

static const char *const TAG = "network";

// NOLINTNEXTLINE(cppcoreguidelines-avoid-non-const-global-variables)
NetworkComponent *global_network_component = nullptr;

void NetworkComponent::setup() {
  global_network_component = this;

  // Initialize ESP-IDF network interfaces and ensure the default event loop exists
  esp_err_t err;
  err = esp_netif_init();
  if (err != ESP_OK) {
    ESP_LOGE(TAG, "esp_netif_init failed: (%d) %s", err, esp_err_to_name(err));
    this->mark_failed();
    return;
  }
  err = esp_event_loop_create_default();
  // ESP_ERR_INVALID_STATE is returned if the default loop already exists,
  // which is fine since we just want to make sure it exists
  if (err != ESP_OK && err != ESP_ERR_INVALID_STATE) {
    ESP_LOGE(TAG, "esp_event_loop_create_default failed: (%d) %s", err, esp_err_to_name(err));
    this->mark_failed();
    return;
  }
}

#ifdef USE_NETWORK_DEFAULT_ROUTE
static esp_netif_t *connected_wifi_netif() {
#ifdef USE_WIFI
  auto *wifi = wifi::global_wifi_component;
  if (wifi != nullptr && wifi->is_connected())
    return wifi->get_esp_netif_sta();
#endif
  return nullptr;
}

static esp_netif_t *connected_ethernet_netif() {
#ifdef USE_ETHERNET
  auto *eth = ethernet::global_eth_component;
  if (eth != nullptr && eth->is_connected())
    return eth->get_esp_netif();
#endif
  return nullptr;
}
#endif

#ifdef USE_NETWORK_DEFAULT_ROUTE_LISTENERS
const char *NetworkComponent::get_default_interface_name() {
  this->default_netif_ = esp_netif_get_default_netif();
  if (this->default_netif_ == nullptr) {
    this->default_interface_name_ = "";
    return this->default_interface_name_;
  }

  const char *name = esp_netif_get_desc(this->default_netif_);
  this->default_interface_name_ = name != nullptr ? name : "";
  return this->default_interface_name_;
}

void NetworkComponent::notify_default_route_listeners_() {
  for (auto *listener : this->default_route_listeners_) {
    listener->on_default_interface_changed(this->default_interface_name_);
  }
}
#endif

#if defined(USE_NETWORK_DEFAULT_ROUTE) || defined(USE_NETWORK_DEFAULT_ROUTE_LISTENERS)
void NetworkComponent::loop() {
  esp_netif_t *best;

#ifdef USE_NETWORK_DEFAULT_ROUTE
  // Pin the default route to the first connected interface in the user's priority
  // order; ESP-IDF's own route_prio selection would always favor WiFi.
  // USE_NETWORK_PRIMARY_INTERFACE_WIFI is emitted for a wifi-first priority list;
  // it selects the reported address in util.cpp and doubles as the route-order
  // pivot here - the two uses must stay in sync.
#ifdef USE_NETWORK_PRIMARY_INTERFACE_WIFI
  best = connected_wifi_netif();
  if (best == nullptr)
    best = connected_ethernet_netif();
#else
  best = connected_ethernet_netif();
  if (best == nullptr)
    best = connected_wifi_netif();
#endif
  if (best == nullptr) {
    // Forget the last winner: stopping its netif cleared lwIP's default route and
    // IDF's manual override suppresses re-election, so reconnect must re-assert it.
    if (this->default_netif_ != nullptr) {
      this->default_netif_ = nullptr;
#ifdef USE_NETWORK_DEFAULT_ROUTE_LISTENERS
      this->default_interface_name_ = "";
      this->notify_default_route_listeners_();
#endif
    }
    return;
  }

  if (best == this->default_netif_) {
    // Same winner as the last assert. Still re-assert if lwIP's default route is
    // not the winner's netif: a winner whose netif bounced down and up between two
    // polls would otherwise stay routeless (stopping a netif nulls lwIP's
    // netif_default). Checking lwIP directly keeps this independent of IDF's
    // re-election bookkeeping (esp_netif_get_default_netif() cannot detect it).
    // Throttled: LwIPLock is the global lwIP core mutex, and this branch runs on
    // every pass once the route has settled.
    const uint32_t now = App.get_loop_component_start_time();
    if (now - this->last_route_check_ < ROUTE_CHECK_INTERVAL_MS)
      return;
    this->last_route_check_ = now;
    bool route_is_ours;
    {
      LwIPLock lock;
      route_is_ours = static_cast<void *>(netif_default) == esp_netif_get_netif_impl(best);
    }
    if (route_is_ours)
      return;
  }

  esp_err_t err = esp_netif_set_default_netif(best);
  if (err != ESP_OK) {
    ESP_LOGW(TAG, "Failed to set default interface: (%d) %s", err, esp_err_to_name(err));
    // Cache the intent anyway: subsequent passes take the same-winner branch
    // above, so retries are throttled to ROUTE_CHECK_INTERVAL_MS and the lwIP
    // verification keeps re-attempting until the route is actually ours.
    this->default_netif_ = best;
    this->last_route_check_ = App.get_loop_component_start_time();
    return;
  }

  const bool changed = best != this->default_netif_;
  this->default_netif_ = best;
#ifdef USE_NETWORK_DEFAULT_ROUTE_LISTENERS
  if (changed) {
    const char *name = esp_netif_get_desc(best);
    this->default_interface_name_ = name != nullptr ? name : "";
    this->notify_default_route_listeners_();
  }
#endif
  ESP_LOGI(TAG, "Default interface: %s", esp_netif_get_desc(best));
#else
  best = esp_netif_get_default_netif();
  if (best == this->default_netif_)
    return;

  this->default_netif_ = best;
#ifdef USE_NETWORK_DEFAULT_ROUTE_LISTENERS
  if (best == nullptr) {
    this->default_interface_name_ = "";
    this->notify_default_route_listeners_();
    return;
  }

  const char *name = esp_netif_get_desc(best);
  this->default_interface_name_ = name != nullptr ? name : "";
  this->notify_default_route_listeners_();
  ESP_LOGI(TAG, "Default interface: %s", this->default_interface_name_);
#endif
#endif
}
#endif  // defined(USE_NETWORK_DEFAULT_ROUTE) || defined(USE_NETWORK_DEFAULT_ROUTE_LISTENERS)

}  // namespace esphome::network
#endif
