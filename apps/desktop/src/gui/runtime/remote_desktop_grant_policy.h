#ifndef _REMOTE_DESKTOP_GRANT_POLICY_H_
#define _REMOTE_DESKTOP_GRANT_POLICY_H_

#include <cstdint>
#include <functional>
#include <map>
#include <mutex>
#include <optional>
#include <string>

namespace crossdesk {

std::string RemoteDesktopControllerId(const std::string& user_id);

class RemoteDesktopGrantPolicy {
 public:
  using Clock = std::function<int64_t()>;

  struct Grant {
    std::string session_id;
    std::string connection_id;
    int64_t generation = 0;
    std::string permission;
    int64_t expires_at = 0;
    std::optional<int64_t> lease_expires_at;
  };

  explicit RemoteDesktopGrantPolicy(Clock now = {});

  bool Bind(const std::string& controller_id, Grant grant);
  bool Update(const std::string& controller_id, Grant grant);
  void Clear(const std::string& controller_id);
  bool ControlAllowed(const std::string& controller_id);
  bool HasGrant(const std::string& controller_id);

 private:
  static int64_t DefaultNow();
  bool Valid(const std::string& controller_id, const Grant& grant) const;
  bool Active(const Grant& grant) const;
  Clock now_;
  mutable std::mutex mutex_;
  std::map<std::string, Grant> grants_;
};

}  // namespace crossdesk

#endif
