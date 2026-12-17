#include "runtime/remote_desktop_grant_policy.h"

#include <iostream>
#include <string>

int main() {
  using crossdesk::RemoteDesktopGrantPolicy;
  int failures = 0;
  int64_t now = 1'800'000'000;
  const auto expect = [&failures](bool condition, const std::string& name) {
    if (!condition) {
      std::cerr << "FAIL: " << name << std::endl;
      ++failures;
    }
  };

  RemoteDesktopGrantPolicy policy([&now] { return now; });
  expect(crossdesk::RemoteDesktopControllerId("C-controller") == "C-controller",
         "controller grant keeps the exact wire id");
  expect(crossdesk::RemoteDesktopControllerId("controller").empty(),
         "controller grant rejects an unprefixed identity");
  RemoteDesktopGrantPolicy::Grant view;
  view.session_id = "screen-session";
  view.connection_id = "device-123";
  view.generation = 4;
  view.permission = "VIEW";
  view.expires_at = now + 300;
  expect(policy.ControlAllowed("legacy-controller"),
         "controllers without a product grant retain legacy behavior");
  expect(policy.Bind("C-controller", view),
         "valid VIEW grant binds to the controller");
  expect(!policy.ControlAllowed("C-controller"),
         "VIEW grant uses the exact C-prefixed controller id");
  expect(policy.HasGrant("C-controller"),
         "bound grant is visible to the host");
  expect(!policy.ControlAllowed("C-controller"),
         "VIEW grant cannot inject input");

  auto control = view;
  control.permission = "CONTROL";
  control.expires_at = now + 60;
  control.lease_expires_at = now + 30;
  expect(policy.Update("C-controller", control),
         "same generation can receive a CONTROL grant");
  expect(policy.ControlAllowed("C-controller"),
         "CONTROL grant allows input until its lease expires");

  auto cross_generation = control;
  cross_generation.generation = 5;
  expect(!policy.Update("C-controller", cross_generation),
         "cross-generation grant update is rejected");
  auto cross_connection = control;
  cross_connection.connection_id = "other-device";
  expect(!policy.Update("C-controller", cross_connection),
         "cross-connection grant update is rejected");
  auto cross_session = control;
  cross_session.session_id = "other-screen";
  expect(!policy.Update("C-controller", cross_session),
         "cross-session grant update is rejected");

  now += 30;
  expect(!policy.ControlAllowed("C-controller"),
         "expired takeover lease revokes input");
  expect(!policy.ControlAllowed("C-controller"),
         "expired takeover lease cannot fall back to legacy full control");
  expect(policy.HasGrant("C-controller") == false,
         "expired CONTROL grant is removed");

  now = 1'800'000'000;
  expect(policy.Bind("C-controller-2", view),
         "second controller receives its own grant");
  now += 300;
  expect(!policy.ControlAllowed("C-controller-2"),
         "expired screen grant revokes access");

  now = 1'800'000'000;
  expect(policy.Bind("C-controller-3", view),
         "third controller receives a grant");
  policy.Clear("C-controller-3");
  expect(policy.ControlAllowed("C-controller-3"),
         "clearing a grant returns the identity to legacy absence");

  auto invalid_permission = view;
  invalid_permission.permission = "ADMIN";
  expect(!policy.Bind("C-invalid", invalid_permission),
         "unknown permission is rejected");
  auto invalid_generation = view;
  invalid_generation.generation = -1;
  expect(!policy.Bind("C-invalid-generation", invalid_generation),
         "negative generation is rejected");

  if (failures > 0) {
    std::cerr << failures << " failure(s)" << std::endl;
    return 1;
  }
  std::cout << "remote desktop grant policy tests passed" << std::endl;
  return 0;
}
