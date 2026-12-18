#ifndef CROSSDESK_CONNECTION_AUTH_STATE_H_
#define CROSSDESK_CONNECTION_AUTH_STATE_H_

#include <chrono>
#include <mutex>
#include <string_view>

#include <minirtc.h>
#include <nlohmann/json.hpp>

namespace crossdesk {

// One remote session's password prompt and server-requested retry delay.
// Signaling callbacks and the UI access a single synchronized snapshot.
class ConnectionAuthState {
 public:
  using Clock = std::chrono::steady_clock;
  struct Snapshot {
    bool password_required = false;
    bool validating = false;
    bool checking_delivery = false, received = false, unresponsive = false;
    bool incorrect_password = false;
    // Asking the host's user instead of giving a password, and the host's
    // answer that it does not take such requests.
    bool requesting_approval = false, approval_unavailable = false;
    MiniRtcJoinFailureKind error = MiniRtcJoinFailureKind::Unknown;
    int retry_after = 0;
  };

  bool Begin(std::string_view password, bool approval = false,
             Clock::time_point now = Clock::now()) {
    std::lock_guard lock(mutex_);
    if (retry_at_ > now) return false;
    state_ = {};
    retry_at_ = {};
    state_.requesting_approval = approval;
    state_.password_required = !approval && password.empty();
    state_.validating = approval || !password.empty();
    return state_.validating;
  }

  void Rejected(const nlohmann::json& reply,
                Clock::time_point now = Clock::now()) {
    const auto message = reply.dump();
    const auto failure = MiniRtcParseJoinFailure(message.data(), message.size());
    std::lock_guard lock(mutex_);
    const bool asked = state_.requesting_approval;
    state_ = {};
    state_.error = failure.kind;
    state_.unresponsive = reply.value("error_code", "") == "REMOTE_UNRESPONSIVE";
    state_.incorrect_password =
        failure.kind == MiniRtcJoinFailureKind::AuthenticationFailed;
    const auto unavailable = reply.find("approval_unavailable");
    state_.approval_unavailable = unavailable != reply.end() && *unavailable == true;
    // A server without password-less requests checks "approval:" as a
    // password. That is not a wrong password: ask for the real one instead.
    if (asked && state_.incorrect_password) {
      state_.incorrect_password = false;
      state_.approval_unavailable = true;
    }
    state_.password_required =
        state_.incorrect_password || state_.approval_unavailable ||
        failure.kind == MiniRtcJoinFailureKind::PasswordRequired;
    retry_at_ = now + std::chrono::seconds(failure.retry_after);
  }

  void Delivery(bool received) {
    std::lock_guard lock(mutex_);
    state_.checking_delivery = !received;
    state_.received = received;
  }

  void Complete() {
    std::lock_guard lock(mutex_);
    state_.validating = false;
  }

  Snapshot Get(Clock::time_point now = Clock::now()) const {
    std::lock_guard lock(mutex_);
    auto snapshot = state_;
    if (retry_at_ > now) {
      snapshot.retry_after = static_cast<int>(
          std::chrono::ceil<std::chrono::seconds>(retry_at_ - now).count());
    }
    return snapshot;
  }

 private:
  mutable std::mutex mutex_;
  Snapshot state_;
  Clock::time_point retry_at_{};
};

}  // namespace crossdesk

#endif
