#ifndef _BRIDGE_DESCRIPTOR_H_
#define _BRIDGE_DESCRIPTOR_H_

#include <string>

namespace crossdesk {
class ConfigCenter;

std::string BridgeSignalUrl(const ConfigCenter& config);
bool WriteBridgeDescriptor(const ConfigCenter& config,
                           const std::string& device_id,
                           bool online);

}  // namespace crossdesk

#endif
