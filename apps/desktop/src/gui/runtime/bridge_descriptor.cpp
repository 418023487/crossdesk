#include "runtime/bridge_descriptor.h"

#include <algorithm>
#include <chrono>
#include <cctype>
#include <cstdlib>
#include <filesystem>
#include <nlohmann/json.hpp>
#include <string>

#ifdef _WIN32
#include <windows.h>
#else
#include <unistd.h>
#endif

#include "common/private_file.h"
#include "config_center.h"
#include "rd_log.h"

namespace crossdesk {
namespace {

bool ValidDeviceId(const std::string& device_id) {
  if (device_id.empty() || device_id.size() > 128) return false;
  return std::all_of(device_id.begin(), device_id.end(), [](unsigned char ch) {
    return std::isalnum(ch) || ch == '-' || ch == '_';
  });
}

bool LoopbackHost(const std::string& host) {
  const auto lower = [&] {
    std::string value = host;
    std::transform(value.begin(), value.end(), value.begin(),
                   [](unsigned char ch) {
                     return static_cast<char>(std::tolower(ch));
                   });
    return value;
  }();
  return lower == "127.0.0.1" || lower == "localhost" ||
         lower == "::1" || lower == "[::1]";
}

}  // namespace

std::string BridgeSignalUrl(const ConfigCenter& config) {
  std::string host = config.GetSignalServerHost();
  const int port = config.GetSignalServerPort();
  if (host.empty() || port <= 0 || port > 65535) return {};
  if (host.rfind("wss://", 0) == 0) return host;
  if (host.rfind("https://", 0) == 0) {
    host.replace(0, 8, "wss://");
    return host;
  }
  if (host.rfind("ws://", 0) == 0) return host;
  if (host.rfind("http://", 0) == 0) {
    host.replace(0, 7, "ws://");
    return host;
  }
  if (host.rfind("ws:/", 0) == 0 || host.rfind("wss:/", 0) == 0 ||
      host.rfind("http:/", 0) == 0 || host.rfind("https:/", 0) == 0) {
    return {};
  }
  const std::string scheme = LoopbackHost(host) ? "ws://" : "wss://";
  return scheme + host + ":" + std::to_string(port);
}

bool WriteBridgeDescriptor(const ConfigCenter& config,
                           const std::string& device_id, bool online) {
  const char* configured_path = std::getenv("LINGCHAO_CROSSDESK_DESCRIPTOR");
  if (!configured_path || !*configured_path || !config.IsSelfHosted()) {
    return false;
  }
  if (!ValidDeviceId(device_id)) return false;
  const std::string signal_url = BridgeSignalUrl(config);
  if (signal_url.empty()) return false;

  try {
    const std::filesystem::path path(configured_path);
    private_file::EnsureDirectory(path.parent_path());
    const auto updated_at_ms =
        std::chrono::duration_cast<std::chrono::milliseconds>(
            std::chrono::system_clock::now().time_since_epoch())
            .count();
    const nlohmann::json descriptor = {
        {"version", 1},
        {"transport", "WEBRTC"},
        {"deviceId", device_id},
        {"connectionId", device_id},
        {"signalUrl", signal_url},
        {"online", online},
        {"pid",
#ifdef _WIN32
         static_cast<int64_t>(GetCurrentProcessId())
#else
         static_cast<int64_t>(getpid())
#endif
        },
        {"updatedAtMs", updated_at_ms},
    };
    private_file::Write(path, descriptor.dump());
    return true;
  } catch (const std::exception& error) {
    LOG_WARN("Could not publish CrossDesk bridge descriptor: {}", error.what());
    return false;
  }
}

}  // namespace crossdesk
