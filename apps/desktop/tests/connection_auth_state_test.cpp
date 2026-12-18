// Password-less requests must fail safely against servers and hosts that
// do not support them.
#include "gui/runtime/connection_auth_state.h"

#include <cstdio>

namespace {
int failures = 0;
void Check(bool ok, const char* what) {
  if (!ok) {
    std::printf("FAIL: %s\n", what);
    ++failures;
  }
}
}  // namespace

int main() {
  using crossdesk::ConnectionAuthState;
  const nlohmann::json wrong = {{"type", "join_transmission"}, {"status", "failed"},
                                {"error_code", "AUTHENTICATION_FAILED"}};
  {
    // Unpatched server: "approval:" is checked as a password.
    ConnectionAuthState auth;
    Check(auth.Begin("", true), "approval request starts");
    Check(auth.Get().requesting_approval, "requesting approval");
    auth.Rejected(wrong);
    const auto s = auth.Get();
    Check(!s.incorrect_password, "not reported as a wrong password");
    Check(s.approval_unavailable, "reported as unavailable");
    Check(s.password_required, "asks for the password");
  }
  {
    // Patched server, host that does not take requests.
    ConnectionAuthState auth;
    auth.Begin("", true);
    auth.Rejected({{"type", "join_transmission"}, {"status", "failed"},
                   {"error_code", "PASSWORD_REQUIRED"}, {"approval_unavailable", true}});
    const auto s = auth.Get();
    Check(s.approval_unavailable && s.password_required && !s.incorrect_password,
          "host without approval asks for the password");
  }
  {
    // A real wrong password is still reported as one.
    ConnectionAuthState auth;
    Check(auth.Begin("123456"), "password join starts");
    auth.Rejected(wrong);
    const auto s = auth.Get();
    Check(s.incorrect_password && !s.approval_unavailable, "wrong password reported");
  }
  if (failures == 0) std::printf("connection_auth_state_test: all passed\n");
  return failures == 0 ? 0 : 1;
}
