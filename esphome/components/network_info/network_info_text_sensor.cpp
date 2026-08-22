#include "network_info_text_sensor.h"

#include "esphome/core/defines.h"
#if defined(USE_NETWORK) && defined(USE_ESP32)

#include "esphome/core/log.h"

namespace esphome::network_info {

static const char *const TAG = "network_info";

#ifdef USE_NETWORK_DEFAULT_ROUTE_LISTENERS
void DefaultInterfaceNetworkInfo::setup() { network::global_network_component->add_default_route_listener(this); }

void DefaultInterfaceNetworkInfo::dump_config() { LOG_TEXT_SENSOR(TAG, "NetworkInfo Default Interface", this); }

void DefaultInterfaceNetworkInfo::on_default_interface_changed(const char *name) { this->publish_state(name); }
#endif  // USE_NETWORK_DEFAULT_ROUTE_LISTENERS

}  // namespace esphome::network_info

#endif  // defined(USE_NETWORK) && defined(USE_ESP32)
