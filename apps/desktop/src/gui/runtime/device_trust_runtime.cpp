#include "runtime/gui_runtime.h"

#include <string_view>

#ifdef _WIN32
#include "platform/windows/unlock/windows_unlock.h"
#elif defined(__linux__) && !defined(__OHOS__)
#include "platform/linux/linux_unlock.h"
#endif
#include "platform.h"
#include "rd_log.h"

namespace crossdesk {
void GuiRuntime::InitializeTrustedDevices(const std::filesystem::path& directory) {
  try {
    trusted_devices_ = std::make_unique<TrustedDevices>(
        directory, cache_path_, config_center_ && config_center_->IsTrustedDevicesOnly());
  } catch (const std::exception& error) {
    LOG_ERROR("Cannot load trusted devices: {}", error.what());
    // The independent persisted switch stays enabled on identity/store failure.
  }
}

void GuiRuntime::InitializeSupportKey(const std::filesystem::path& file) {
  support_key_file_ = file;
  if (support_key::Signer::Encrypted(file)) {
    support_key_locked_ = true;
    LOG_INFO("Signing identity is locked");
    return;
  }
  support_signer_ = support_key::Signer::Load(file);
  if (support_signer_) LOG_INFO("Signing identity loaded");
}

bool GuiRuntime::UnlockSupportKey(const std::string& passphrase) {
  auto signer = support_key::Signer::Load(support_key_file_, passphrase);
  if (!signer) {
    LOG_WARN("Signing identity: wrong passphrase");
    return false;
  }
  support_signer_ = std::move(signer);
  support_key_locked_ = false;
  LOG_INFO("Signing identity unlocked");
  return true;
}

void GuiRuntime::ResumeSupportConnect(bool skip_key) {
  auto pending = std::exchange(support_unlock_pending_, std::nullopt);
  if (!pending) return;
  support_key_skip_once_ = skip_key;
  ConnectTo(pending->remote_id, "", pending->remember_password,
            pending->bypass_presence_check, pending->mode);
  support_key_skip_once_ = false;
}

bool GuiRuntime::TrustedControllerAllowed(const std::string& id) {
#ifdef _WIN32
  if (UsesHostMirror(id)) {
    std::lock_guard lock(local_host_state_mutex_);
    return mirrored_controllers_.contains(id);
  }
#endif
  if (!config_center_ || !config_center_->IsTrustedDevicesOnly()) return true;
  std::lock_guard lock(controller_trust_mutex_);
  const auto it = controller_trust_.find(id);
  return it != controller_trust_.end() && it->second.IsTrusted(trusted_devices_.get());
}

bool GuiRuntime::BeginControllerTrust(const std::string& id, PeerEventHandler* events) {
  if (UsesHostMirror(id)) return TrustedControllerAllowed(id);
  const bool required = config_center_->IsTrustedDevicesOnly();
  std::lock_guard lock(controller_trust_mutex_);
  const auto previous = controller_trust_.find(id);
  // Non-connected statuses clear this state. Duplicate Connected notifications
  // in the same application session must not restart the challenge or timeout.
  if (previous != controller_trust_.end() && previous->second.events == events) {
    auto& state = previous->second;
    const bool allowed = (!required || state.IsTrusted(trusted_devices_.get())) &&
        state.approval != ControllerTrust::Approval::waiting &&
        state.approval != ControllerTrust::Approval::denied;
    state.pending = !allowed;
    return allowed;
  }
  ControllerTrust state;
  state.events = events;
#ifdef _WIN32
  state.locked_on_connect = windows_unlock::ConsoleLocked();
#elif defined(__linux__) && !defined(__OHOS__)
  state.locked_session = linux_unlock::CurrentLock().session;
  state.locked_on_connect = !state.locked_session.empty();
#endif
  // Only controllers that gave no password ask the user. One that did is
  // admitted as before. A request that arrives after the setting was turned
  // off is refused.
  bool approval = false, support = false;
  {
    std::lock_guard lock(approval_guests_mutex_);
    approval = approval_guests_.erase(id) > 0;
    support = support_guests_.erase(id) > 0;
  }
  state.pending = required || approval;
  state.deadline = std::chrono::steady_clock::now() + std::chrono::seconds(10);
  if (approval) {
    state.approval = config_center_->IsConnectionApprovalRequired()
        ? ControllerTrust::Approval::waiting : ControllerTrust::Approval::denied;
    state.approval_deadline = std::chrono::steady_clock::now() + std::chrono::seconds(30);
    state.support_deadline = std::chrono::steady_clock::now() + std::chrono::seconds(5);
    // Only a request the server marked as support may use the support key.
    if (!support) state.support_done = true;
    else try { state.support_nonce = TrustedDevices::Nonce(); }
    catch (...) { state.support_done = true; }
  }
  try {
    if (!trusted_devices_) {
      state.invalid = true;
      state.failure_reason = "identity_unavailable";
    } else {
      state.nonce = TrustedDevices::Nonce();
    }
  } catch (...) {
    state.invalid = true;
    state.failure_reason = "challenge_generation_failed";
  }
  controller_trust_[id] = std::move(state);
  return !required && !approval;
}

std::vector<GuiRuntime::PendingApproval> GuiRuntime::PendingApprovals() {
  std::vector<PendingApproval> pending;
  const auto now = std::chrono::steady_clock::now();
  std::lock_guard lock(controller_trust_mutex_);
  for (const auto& [id, state] : controller_trust_) {
    if (state.approval != ControllerTrust::Approval::waiting || state.closing) continue;
    // Support staff are let in without asking; wait for their answer first.
    if (!state.support_done && now < state.support_deadline) continue;
    const auto left = std::chrono::duration_cast<std::chrono::seconds>(
        state.approval_deadline - now).count() + 1;
    pending.push_back({id, static_cast<int>(std::max<long long>(left, 0))});
  }
  return pending;
}

void GuiRuntime::ResolveApproval(const std::string& remote_id, bool allow) {
  {
    std::lock_guard lock(controller_trust_mutex_);
    const auto it = controller_trust_.find(remote_id);
    if (it == controller_trust_.end() ||
        it->second.approval != ControllerTrust::Approval::waiting) return;
    it->second.approval = allow ? ControllerTrust::Approval::allowed
                                : ControllerTrust::Approval::denied;
  }
  LOG_INFO("Connection request from {} {}", remote_id, allow ? "allowed" : "denied");
  TickControllerTrust();
}

void GuiRuntime::ForgetControllerTrust(const std::string& id, PeerEventHandler* events) {
  std::lock_guard lock(controller_trust_mutex_);
  const auto it = controller_trust_.find(id);
  if (it != controller_trust_.end() && it->second.events == events)
    controller_trust_.erase(it);
}

int GuiRuntime::SendTrustMessage(const std::string& id, const nlohmann::json& message) {
  const auto text = message.dump();
  return WithController(id, [&](MiniRtcPeerPtr* peer, const std::string& wire) {
    return PeerSendReliableDataFrameToPeer(peer, text.data(), text.size(),
        control_data_label_.c_str(), wire.data(), wire.size());
  }, false);
}

nlohmann::json GuiRuntime::ParseLargeHostInfo(const char* data, size_t size) {
  // HostInfo carries trust and unlock capabilities alongside up to 32 displays
  // with 256 modes each. Keep unrelated control frames out of the larger budget.
  constexpr size_t kMaxHostInfoBytes = 512 * 1024;
  if (!data || size > kMaxHostInfoBytes ||
      std::string_view(data, size).find("\"host_info\"") == std::string_view::npos)
    return {};
  auto message = nlohmann::json::parse(data, data + size, nullptr, false);
  if (!message.is_object() ||
      message.value("type", nlohmann::json{}) != static_cast<int>(ControlType::host_infomation) ||
      !message.contains("host_info") || !message["host_info"].is_object())
    return {};
  return message;
}

bool GuiRuntime::HandleDeviceTrustMessage(const std::string& id, PeerEventHandler* events,
                                         const char* data, size_t size) {
  if (!data) return false;
  constexpr size_t kMaxTrustMessageBytes = 4096;
  const auto message = size > kMaxTrustMessageBytes
      ? ParseLargeHostInfo(data, size)
      : nlohmann::json::parse(data, data + size, nullptr, false);
  if (!message.is_object()) return false;
  const auto type_it = message.find("type");
  if (type_it == message.end()) return false;
  if (*type_it == static_cast<int>(ControlType::host_infomation)) {
    const bool linux_probe = message.value("linux_unlock_probe", nlohmann::json{}) == true;
    if (linux_probe || message.value("windows_unlock_probe", nlohmann::json{}) == true) {
      const auto session = FindRemoteSession(id);
      if (session && session->peer_events_.get() == events && session->CanPromptForSessionUnlock()) {
        // The first controller HostInfo may have arrived before the host's Connected callback.
        const auto hello = nlohmann::json{{"type", linux_probe ? unlock::kLinuxType : unlock::kWindowsType},
                                          {"op", "hello"}}.dump();
        const auto wire = events->WireId(id);
        PeerSendReliableDataFrameToPeer(session->peer_, hello.data(), hello.size(),
            control_data_label_.c_str(), wire.data(), wire.size());
      }
    }
    // Advertise through an existing message so disabled restrictions send no
    // unfamiliar protocol messages to legacy clients. Retain only bounded,
    // inert metadata until the connection's proof has been accepted.
    std::lock_guard lock(controller_trust_mutex_);
    const auto it = controller_trust_.find(id);
    if (it != controller_trust_.end() && it->second.events == events) {
      const auto capability = message.find("device_trust_version");
      if (capability != message.end() && *capability == 1) it->second.capable = true;
      if (it->second.pending) {
        it->second.early_host_info.assign(data, size);
        return true;
      }
    }
    return false;
  }
  if (!type_it->is_string()) return false;
  const auto type = type_it->get<std::string>();
  if (type.rfind("device_trust_", 0) != 0) return false;
  if (type == unlock::kWindowsType || type == unlock::kLinuxType) {
    try { HandleSessionUnlockMessage(id, events, message); }
    catch (const std::exception&) { /* Malformed or obsolete exchange. */ }
    return true;
  }
  if (type == "device_trust_approval") {
    const auto props = FindRemoteSession(id);
    const auto state = message.find("state");
    if (props && !props->closing_ && props->peer_events_.get() == events &&
        state != message.end() && state->is_string()) {
      if (*state == "waiting") {
        props->approval_waiting_ = true;
      } else {
        props->approval_waiting_ = false;
        props->approval_rejection_ = *state == "denied" ? 1 : 2;
        props->remote_close_pending_ = true;
      }
    }
    return true;
  }
  if (type == "device_trust_rejected") {
    const auto props = FindRemoteSession(id);
    if (props && !props->closing_ && props->peer_events_.get() == events &&
        message.contains("reason") && message["reason"] == "public_key_not_trusted") {
      props->remote_trust_rejected_ = true;
      props->remote_close_pending_ = true;
    }
    return true;
  }
  if (type == "device_trust_attest" || type == "device_trust_attest_reply") {
    try { HandleSupportKeyMessage(id, events, type, message); }
    catch (const std::exception&) { /* Malformed: grants nothing. */ }
    return true;
  }
  if (!trusted_devices_) return true;
  try {
    if (type == "device_trust_challenge") {
      const auto props = FindRemoteSession(id);
      if (!props || props->closing_ || props->peer_events_.get() != events ||
          message.at("version") != 1) return true;
      const auto wire = events->WireId(id);
      auto response = trusted_devices_->Prove(message.at("nonce"),
          props->local_id_, GetHostName());
      response["supports_rejection_notice"] = true;
      if (props->CanPromptForSessionUnlock()) {
        std::lock_guard lock(props->unlock_.mutex);
        if (props->unlock_.step == unlock::Step::idle) {
          props->unlock_.expected_nonce = message.at("nonce").get<std::string>();
          response["windows_unlock_version"] = 2;
          response["windows_blank_password"] = true;
          response["linux_unlock_version"] = 1;
        }
      }
      const auto proof = response.dump();
      PeerSendReliableDataFrameToPeer(props->peer_, proof.data(), proof.size(),
          control_data_label_.c_str(), wire.data(), wire.size());
    } else if (type == "device_trust_proof") {
      std::lock_guard lock(controller_trust_mutex_);
      const auto it = controller_trust_.find(id);
      if (it == controller_trust_.end() || it->second.events != events) return true;
      auto& state = it->second;
      if (state.invalid || state.verified || std::chrono::steady_clock::now() >= state.deadline)
        return true;
      // Accept once per fresh challenge; malformed/replayed proofs grant nothing.
      TrustedDevices::ProofFailure failure;
      state.verified = TrustedDevices::Verify(message, state.nonce, &failure);
      state.supports_rejection_notice = state.verified &&
          message.contains("supports_rejection_notice") && message["supports_rejection_notice"] == true;
#ifdef _WIN32
      state.unlock_requested = state.locked_on_connect && state.verified && message.value("windows_unlock_version", 0) == 2;
      state.supports_blank_password = state.unlock_requested &&
          message.value("windows_blank_password", nlohmann::json{}) == true;
#elif defined(__linux__) && !defined(__OHOS__)
      state.unlock_requested = state.locked_on_connect && state.verified && message.value("linux_unlock_version", 0) == 1;
#endif
      if (!state.verified) {
        state.invalid = true;
        state.failure_reason = TrustedDevices::ProofFailureReason(failure);
      }
    }
  } catch (const std::exception&) {
    // Untrusted protocol input never escapes the transport callback.
  }
  return true;
}

void GuiRuntime::HandleSupportKeyMessage(const std::string& id, PeerEventHandler* events,
                                         const std::string& type, const nlohmann::json& message) {
  const auto nonce = message.find("nonce");
  if (nonce == message.end() || !nonce->is_string()) return;
  if (type == "device_trust_attest") {
    // Controller: answer only for a password-less request this app made.
    const auto props = FindRemoteSession(id);
    if (!props || props->closing_ || props->peer_events_.get() != events ||
        !props->approval_request_.load()) return;
    nlohmann::json proof{{"type", "device_trust_attest_reply"}, {"nonce", *nonce}};
    if (support_signer_) {
      const auto signature = support_signer_->Sign(props->remote_id_, nonce->get<std::string>());
      if (!signature.empty()) proof["signature"] = signature;
    }
    const auto text = proof.dump();
    const auto wire = events->WireId(id);
    PeerSendReliableDataFrameToPeer(props->peer_, text.data(), text.size(),
        control_data_label_.c_str(), wire.data(), wire.size());
    return;
  }
  // Host: one answer per connection, bound to this host and its fresh nonce.
  std::lock_guard lock(controller_trust_mutex_);
  const auto it = controller_trust_.find(id);
  if (it == controller_trust_.end() || it->second.events != events) return;
  auto& state = it->second;
  if (state.support_done || state.closing ||
      state.approval != ControllerTrust::Approval::waiting ||
      state.support_nonce.empty() || *nonce != state.support_nonce) return;
  state.support_done = true;
  const auto signature = message.find("signature");
  if (signature == message.end()) return;
  if (signature->is_string() &&
      support_key::Verify(client_id_, state.support_nonce, signature->get<std::string>())) {
    state.support = true;
    state.approval = ControllerTrust::Approval::allowed;
    LOG_INFO("Controller {} admitted (attested)", id);
  } else {
    LOG_WARN("Attestation from {} rejected", id);
  }
}

void GuiRuntime::AnnounceApprovalRequests() {
  // Password-less requests are always offered: support staff with the
  // support key need no one at the host. Others still need approval.
  const int want = 1;
  if (managed_host_frontend_ || !peer_ || !signal_connected_.load() ||
      approval_announced_.load() == want) return;
  const auto wire = nlohmann::json{{"type", "approval_requests"}, {"enabled", want == 1}}.dump();
  if (PeerSendSignalMessage(peer_, wire.data(), wire.size()) == 0) approval_announced_ = want;
}

void GuiRuntime::TickControllerTrust() {
  AnnounceApprovalRequests();
  enum class Kind { Challenge, Admit, Reject, NotifyRejection, Close,
                    ApprovalWaiting, ApprovalRejected, SupportChallenge };
  struct Action {
    std::string id;
    PeerEventHandler* events;
    std::string nonce;
    Kind kind;
    std::string host_info;
    const char* rejection_reason = nullptr;
  };
  std::vector<Action> actions;
  const auto now = std::chrono::steady_clock::now();
  const bool required = config_center_->IsTrustedDevicesOnly();
  {
    std::lock_guard lock(controller_trust_mutex_);
    for (auto& [id, state] : controller_trust_) {
      if (UsesHostMirror(id) && state.events == peer_events_.get()) continue;
      if (state.closing) {
        if (state.rejection_close_at && now >= *state.rejection_close_at) {
          state.rejection_close_at.reset();
          actions.push_back({id, state.events, {}, Kind::Close, {}});
        }
        continue;
      }
      const bool trusted = state.IsTrusted(trusted_devices_.get());
      using Approval = ControllerTrust::Approval;
      // Without anyone to ask, only the support key can let a request in.
      const bool support_over = state.support_done || now >= state.support_deadline;
      const bool approval_failed = state.approval == Approval::denied ||
          (state.approval == Approval::waiting &&
           (now >= state.approval_deadline ||
            (support_over && !approval_ui_available_.load())));
      if (approval_failed && !state.invalid) {
        // The host's notice lets the controller explain the refusal; the
        // close follows shortly in case the controller does not leave itself.
        state.invalid = true;
        state.closing = true;
        state.rejection_close_at = now + std::chrono::seconds(2);
        actions.push_back({id, state.events, {}, Kind::ApprovalRejected, {},
                           state.approval == Approval::denied ? "denied" : "timeout"});
        continue;
      }
      if (state.approval == Approval::waiting && !state.approval_announced) {
        state.approval_announced = true;
        actions.push_back({id, state.events, {}, Kind::ApprovalWaiting});
      }
      if (state.approval == Approval::waiting && !support_over &&
          now >= state.next_support_challenge) {
        state.next_support_challenge = now + std::chrono::seconds(1);
        actions.push_back({id, state.events, state.support_nonce, Kind::SupportChallenge});
      }
      if (required && (state.invalid || (state.verified && !trusted) ||
                       (!state.verified && now >= state.deadline))) {
        const char* reason = state.invalid
            ? (state.failure_reason ? state.failure_reason : "invalid_proof")
            : (state.verified ? "public_key_not_trusted" : "proof_timeout");
        state.invalid = true;
        state.closing = true;
        // An unadmitted viewer that understands the notice will leave on receipt.
        // Bound the wait if the reliable frame or the viewer's close is lost.
        const bool notify = state.pending && state.verified && state.supports_rejection_notice;
        if (notify) state.rejection_close_at = now + std::chrono::seconds(2);
        actions.push_back({id, state.events, {}, notify ? Kind::NotifyRejection : Kind::Reject,
                           {}, reason});
      } else if (state.pending && (!required || trusted) &&
                 state.approval != Approval::waiting) {
        state.pending = false;
        actions.push_back({id, state.events, {}, Kind::Admit, std::exchange(state.early_host_info, {})});
      }
      if ((required || state.capable) && !state.invalid && !state.verified &&
          now < state.deadline && now >= state.next_challenge) {
        state.next_challenge = now + std::chrono::seconds(1);
        actions.push_back({id, state.events, state.nonce, Kind::Challenge});
      }
    }
  }
  for (const auto& action : actions) {
    const auto events = ControllerEvents(action.id);
    if (!events || events.get() != action.events) continue;
    auto callback = events->EnterCallback();
    if (!callback) continue;
    if (action.kind == Kind::Close) {
      CloseServerController(action.id);
    } else if (action.kind == Kind::NotifyRejection || action.kind == Kind::Reject) {
      LOG_WARN("Reject controller: trusted device verification required; reason={}",
               action.rejection_reason);
      transfers_.Cancel(events.get(), action.id);
      remote_input_.Disconnect(action.id);
      if (action.kind == Kind::NotifyRejection) {
        SendTrustMessage(action.id, {{"type", "device_trust_rejected"},
                                     {"reason", action.rejection_reason}});
      } else {
        CloseServerController(action.id);
      }
    } else if (action.kind == Kind::ApprovalWaiting) {
      SendTrustMessage(action.id, {{"type", "device_trust_approval"}, {"state", "waiting"}});
    } else if (action.kind == Kind::ApprovalRejected) {
      LOG_WARN("Reject controller {}: connection request {}", action.id, action.rejection_reason);
      transfers_.Cancel(events.get(), action.id);
      remote_input_.Disconnect(action.id);
      SendTrustMessage(action.id, {{"type", "device_trust_approval"},
                                   {"state", action.rejection_reason}});
    } else if (action.kind == Kind::SupportChallenge) {
      SendTrustMessage(action.id, {{"type", "device_trust_attest"},
                                   {"nonce", action.nonce}});
    } else if (action.kind == Kind::Admit) {
      events->ApplyConnectionStatus(MiniRtcConnectionConnected, action.id);
      if (!action.host_info.empty()) {
        const auto wire = events->WireId(action.id);
        PeerEventHandler::OnReceiveDataBuffer(action.host_info.data(), action.host_info.size(),
            wire.data(), wire.size(), control_data_label_.data(), control_data_label_.size(), events.get());
      }
    } else {
      SendTrustMessage(action.id, {{"type", "device_trust_challenge"},
          {"version", 1}, {"nonce", action.nonce}});
    }
  }
#if defined(_WIN32) || (defined(__linux__) && !defined(__OHOS__))
  TickSessionUnlock();
#endif
}

std::optional<TrustedDevices::Device> GuiRuntime::VerifiedController(const std::string& id) {
  std::lock_guard lock(controller_trust_mutex_);
  const auto it = controller_trust_.find(id);
  return it == controller_trust_.end() || it->second.invalid
      ? std::nullopt : it->second.verified;
}
GuiRuntime::TrustUpdateResult GuiRuntime::AddTrustedDevice(const TrustedDevices::Device& device) {
  if (managed_host_frontend_ || !trusted_devices_) return TrustUpdateResult::StorageError;
  // Only the owner can decide whether a pairing already exists. Preserve its
  // labels and retry publication if the previous shared snapshot write failed.
  const bool existing = trusted_devices_->Contains(device.public_key);
  try {
    if (!existing) trusted_devices_->Add(device);
  } catch (const std::exception& error) {
    LOG_ERROR("Cannot trust device: {}", error.what());
    return TrustUpdateResult::StorageError;
  }
  // Local persistence completes before publishing. A shared-store failure
  // must not leave the in-memory trust list behind its own on-disk state.
  if (!PublishSharedIdentity()) return TrustUpdateResult::SyncError;
  return existing ? TrustUpdateResult::Existing : TrustUpdateResult::Saved;
}
GuiRuntime::TrustUpdateResult GuiRuntime::RemoveTrustedDevice(const std::string& public_key) {
  if (managed_host_frontend_ || !trusted_devices_) return TrustUpdateResult::StorageError;
  try {
    trusted_devices_->Remove(public_key);
  } catch (const std::exception& error) {
    LOG_ERROR("Cannot remove trusted device: {}", error.what());
    return TrustUpdateResult::StorageError;
  }
  TickControllerTrust();
  return PublishSharedIdentity() ? TrustUpdateResult::Saved : TrustUpdateResult::SyncError;
}
}  // namespace crossdesk
