#include "runtime/remote_desktop_grant_policy.h"

#include <algorithm>
#include <chrono>
#include <utility>

namespace crossdesk {

std::string RemoteDesktopControllerId(const std::string& user_id) {
  return user_id.size() > 2 && user_id.rfind("C-", 0) == 0
             ? user_id
             : std::string();
}

int64_t RemoteDesktopGrantPolicy::DefaultNow() {
  return std::chrono::duration_cast<std::chrono::seconds>(
             std::chrono::system_clock::now().time_since_epoch())
      .count();
}

RemoteDesktopGrantPolicy::RemoteDesktopGrantPolicy(Clock now)
    : now_(std::move(now)) {
  if (!now_) now_ = DefaultNow;
}

bool RemoteDesktopGrantPolicy::Valid(
    const std::string& controller_id, const Grant& grant) const {
  return !controller_id.empty() && controller_id.size() <= 256 &&
         !grant.session_id.empty() && grant.session_id.size() <= 256 &&
         !grant.connection_id.empty() && grant.connection_id.size() <= 256 &&
         grant.generation >= 0 &&
         (grant.permission == "VIEW" || grant.permission == "CONTROL") &&
         grant.expires_at > 0 &&
         (!grant.lease_expires_at || *grant.lease_expires_at > 0);
}

bool RemoteDesktopGrantPolicy::Active(const Grant& grant) const {
  const int64_t current = now_();
  return grant.expires_at > current &&
         (grant.permission != "CONTROL" ||
          (grant.lease_expires_at && *grant.lease_expires_at > current));
}

bool RemoteDesktopGrantPolicy::Bind(const std::string& controller_id,
                                    Grant grant) {
  std::lock_guard lock(mutex_);
  if (!Valid(controller_id, grant) || !Active(grant)) return false;
  grants_[controller_id] = std::move(grant);
  return true;
}

bool RemoteDesktopGrantPolicy::Update(const std::string& controller_id,
                                      Grant grant) {
  std::lock_guard lock(mutex_);
  if (!Valid(controller_id, grant) || !Active(grant)) return false;
  const auto existing = grants_.find(controller_id);
  if (existing == grants_.end() ||
      existing->second.session_id != grant.session_id ||
      existing->second.connection_id != grant.connection_id ||
      existing->second.generation != grant.generation) {
    return false;
  }
  existing->second = std::move(grant);
  return true;
}

void RemoteDesktopGrantPolicy::Clear(const std::string& controller_id) {
  std::lock_guard lock(mutex_);
  grants_.erase(controller_id);
}

bool RemoteDesktopGrantPolicy::ControlAllowed(
    const std::string& controller_id) {
  std::lock_guard lock(mutex_);
  const auto grant = grants_.find(controller_id);
  if (grant == grants_.end()) return true;
  if (!Active(grant->second)) return false;
  return grant->second.permission == "CONTROL";
}

bool RemoteDesktopGrantPolicy::HasGrant(const std::string& controller_id) {
  std::lock_guard lock(mutex_);
  const auto grant = grants_.find(controller_id);
  if (grant == grants_.end()) return false;
  return Active(grant->second);
}

}  // namespace crossdesk
