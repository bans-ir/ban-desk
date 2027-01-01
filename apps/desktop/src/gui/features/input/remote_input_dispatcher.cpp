#include "remote_input_dispatcher.h"

#include <algorithm>
#include <utility>

namespace crossdesk {
namespace {

// Completions can re-enter the dispatcher or acquire the connection lock.
void RejectDiscarded(const std::vector<RemoteInputDispatcher::Completion>& discarded) {
  for (const auto& complete : discarded) {
    try { complete(InputOutcome::failed); } catch (...) {}
  }
}

}  // namespace

RemoteInputDispatcher::RemoteInputDispatcher(Apply apply, Release release,
                                             Report report,
                                             ResetDisplay reset_display,
                                             ReleaseMouse release_mouse)
    : apply_(std::move(apply)),
      release_(std::move(release)),
      report_(std::move(report)),
      reset_display_(std::move(reset_display)),
      release_mouse_(std::move(release_mouse)),
      worker_([this] { Run(); }) {}

RemoteInputDispatcher::~RemoteInputDispatcher() { Stop(); }

bool RemoteInputDispatcher::Accepts(const RemoteAction& action) {
  return action.type == ControlType::touch_frame ||
         (action.type == ControlType::mouse && ValidWheelSteps(action.m.s)) ||
         action.type == ControlType::keyboard ||
         action.type == ControlType::keyboard_state ||
         action.type == ControlType::text_input ||
         action.type == ControlType::display_id ||
         action.type == ControlType::service_command;
}

void RemoteInputDispatcher::Connect(const std::string& id) {
  if (id.empty()) return;
  std::lock_guard lock(mutex_);
  if (stopping_ || !connected_.insert(id).second) return;
  logs_.erase(id);  // A new session must get its first diagnostic.
  // In-flight resets finish before this session's input; queued old resets
  // must not change the new session's display. Failed releases are retained.
  RemoveResetsLocked();
  ready_.notify_one();
}

RemoteInputDispatcher::Result RemoteInputDispatcher::Push(
    const std::string& id, const RemoteAction& action, Completion completion,
    std::string* discarded_kinds) {
  // HostInfo owns raw arrays; it must never enter this value-copy queue.
  if (!Accepts(action)) return Result::rejected;
  std::unique_lock lock(mutex_);
  if (stopping_ || !connected_.count(id)) return Result::rejected;
  bool restore_position = false;
  if (action.type == ControlType::mouse && action.pointer_sequence) {
    auto& latest = last_pointer_sequence_[id];
    // Reliable button edges must run even if a later hover arrived first.
    if (IsMove(action) && action.pointer_sequence <= latest) return Result::rejected;
    // A hover from after the drop can overtake both reliable packets, or
    // arrive between them and replace the pending endpoint. The release
    // carries the same absolute position, including the display binding.
    restore_position = action.m.flag == MouseFlag::left_up && !action.m.relative &&
                       action.mouse_display >= 0 && action.pointer_sequence < latest;
    latest = std::max(latest, action.pointer_sequence);
  }
  // An absolute position supersedes an earlier position. Each relative delta
  // contributes to the movement and must be delivered in order.
  if (!completion && IsMove(action) && !action.m.relative && !pending_.empty()) {
    auto& last = pending_.back();
    if (!last.completion && last.id == id && last.IsInput() &&
        IsMove(*last.action) && !last.action->m.relative) {
      last.action = Input{action};
      last.queued_at = Clock::now();
      return Result::coalesced;
    }
  }
  // A trackpad sends scroll steps faster than a busy host can inject them.
  if (!completion && MergeWheelLocked(id, action)) return Result::coalesced;
  // Replace only a matching set of moves. A finger entering or leaving the
  // surface must be delivered in order even if the native injector is busy.
  if (!completion && action.type == ControlType::touch_frame && !action.contacts.empty() &&
      !pending_.empty()) {
    auto& tail = pending_.back();
    if (tail.IsInput() && !tail.completion && tail.id == id &&
        tail.action->type == ControlType::touch_frame && tail.action->touch_display == action.touch_display &&
        std::equal(action.contacts.begin(), action.contacts.end(),
                   tail.action->contacts.begin(), tail.action->contacts.end(), [](const auto& a, const auto& b) {
                     return !a.pen && !b.pen && a.id == b.id &&
                            a.phase == TouchPhase::move && b.phase == TouchPhase::move;
                   })) {
      tail.action = Input{action};
      return Result::coalesced;
    }
  }
  if (pending_counts_[id] >= kMaxPendingPerController) {
    if (discarded_kinds) *discarded_kinds = DescribePendingLocked(id);
    auto discarded = QueueReleaseLocked(id);
    lock.unlock();
    RejectDiscarded(discarded);
    return Result::overflow;
  }
  pending_.push_back({id, Input{action, restore_position}, Clock::now(),
                      ItemKind::input, 0, std::move(completion)});
  ++pending_counts_[id];
  ready_.notify_one();
  return Result::queued;
}

void RemoteInputDispatcher::Disconnect(const std::string& id, bool reset_display) {
  std::lock_guard lock(mutex_);
  if (stopping_ || !connected_.erase(id)) return;
  last_pointer_sequence_.erase(id);
  QueueReleaseLocked(id);
  if (reset_display && connected_.empty() && reset_display_) {
    RemoveResetsLocked();
    pending_.push_back(
        {{}, std::nullopt, Clock::now(), ItemKind::reset_display});
  }
  ready_.notify_one();
}

bool RemoteInputDispatcher::CanContinueInput(const std::string& id) {
  std::lock_guard lock(mutex_);
  // A disconnect/overflow stays blocked until this worker runs cleanup, even
  // if a new session with the same id connects before the current call returns.
  return !stopping_ && connected_.count(id) && !blocked_.count(id);
}

void RemoteInputDispatcher::WaitIdle() {
  std::unique_lock lock(mutex_);
  idle_.wait(lock, [this] { return pending_.empty() && !executing_; });
}

bool RemoteInputDispatcher::HasPendingWork() {
  std::lock_guard lock(mutex_);
  return executing_ || !pending_.empty() || !blocked_.empty();
}

void RemoteInputDispatcher::Stop() {
  std::call_once(stop_once_, [this] {
    {
      std::lock_guard lock(mutex_);
      stopping_ = true;
      auto ids = std::move(connected_);
      connected_.clear();
      ids.insert(blocked_.begin(), blocked_.end());
      for (const auto& item : pending_)
        if (!item.IsReset()) ids.insert(item.id);
      pending_.clear();
      pending_counts_.clear();
      retries_.clear();
      for (const auto& id : ids) {
        pending_.push_back({id, std::nullopt, Clock::now()});
        pending_counts_[id] = 1;
      }
    }
    ready_.notify_one();
    worker_.join();
  });
}

bool RemoteInputDispatcher::IsMove(const RemoteAction& action) {
  return action.type == ControlType::mouse && action.m.flag == MouseFlag::move;
}

// Adds a scroll step to the one still waiting at the end of the queue. Hovering
// while scrolling alternates both kinds, so one absolute move may lie between
// them. It then runs first and the whole scroll lands at the newer position.
bool RemoteInputDispatcher::MergeWheelLocked(const std::string& id,
                                             const RemoteAction& action) {
  const auto is_wheel = [](const RemoteAction& a) {
    return a.type == ControlType::mouse && (a.m.flag == MouseFlag::wheel_vertical ||
                                            a.m.flag == MouseFlag::wheel_horizontal);
  };
  const auto is_hover = [&](const Item& item) {
    return item.id == id && item.IsInput() && !item.completion &&
           IsMove(*item.action) && !item.action->m.relative;
  };
  if (!is_wheel(action) || pending_.empty()) return false;
  const bool hovered = is_hover(pending_.back());
  if (hovered && pending_.size() < 2) return false;
  auto wheel = pending_.end() - (hovered ? 2 : 1);
  if (wheel->id != id || !wheel->IsInput() || wheel->completion || !is_wheel(*wheel->action))
    return false;
  const auto& old = *wheel->action;
  const auto same_direction = [](int a, int b) { return (a > 0 && b > 0) || (a < 0 && b < 0); };
  // Precise and legacy steps use different units; a pair of either must match.
  const bool precise = action.m.wheel_delta != 0;
  if (old.m.flag != action.m.flag || old.m.relative != action.m.relative ||
      old.mouse_display != action.mouse_display || old.binding != action.binding ||
      old.display_revision != action.display_revision || old.view_epoch != action.view_epoch ||
      old.focus_request || action.focus_request || precise != (old.m.wheel_delta != 0) ||
      !(precise ? same_direction(old.m.wheel_delta, action.m.wheel_delta)
                : same_direction(old.m.s, action.m.s)))
    return false;
  Input merged{action};
  merged.m.s += old.m.s;
  merged.m.wheel_delta += old.m.wheel_delta;
  if (!ValidWheelSteps(merged.m.s) || merged.m.wheel_delta > INT16_MAX ||
      merged.m.wheel_delta < INT16_MIN)
    return false;
  const auto queued_at = wheel->queued_at;
  if (hovered) {
    wheel = pending_.erase(wheel);
    // Removing the step can leave two moves side by side: keep the newer.
    if (wheel != pending_.begin() && is_hover(*(wheel - 1))) {
      pending_.erase(wheel - 1);
      --pending_counts_.at(id);
    }
    pending_.push_back({id, std::move(merged), queued_at, ItemKind::input, 0, {}});
  } else {
    wheel->action = std::move(merged);
  }
  return true;
}

std::string RemoteInputDispatcher::DescribePendingLocked(const std::string& id) const {
  size_t moves = 0, wheels = 0, buttons = 0, touches = 0, keys = 0, other = 0;
  for (const auto& item : pending_) {
    if (item.id != id) continue;
    if (!item.IsInput()) { ++other; continue; }
    const auto& action = *item.action;
    if (action.type == ControlType::mouse) {
      if (IsMove(action)) ++moves;
      else if (MouseButtonIndex(action.m.flag) >= 0) ++buttons;
      else ++wheels;
    } else if (action.type == ControlType::touch_frame) ++touches;
    else if (action.type == ControlType::keyboard ||
             action.type == ControlType::keyboard_state) ++keys;
    else ++other;
  }
  return "moves=" + std::to_string(moves) + " wheels=" + std::to_string(wheels) +
         " buttons=" + std::to_string(buttons) + " touches=" + std::to_string(touches) +
         " keys=" + std::to_string(keys) + " other=" + std::to_string(other);
}

unsigned RemoteInputDispatcher::MouseUpMask(const RemoteAction& action) {
  if (action.type != ControlType::mouse || !IsMouseButtonUp(action.m.flag)) return 0;
  return 1u << MouseButtonIndex(action.m.flag);
}

void RemoteInputDispatcher::RemoveResetsLocked() {
  pending_.erase(
      std::remove_if(pending_.begin(), pending_.end(),
                     [](const Item& item) { return item.IsReset(); }),
      pending_.end());
  if (pending_.empty() && !executing_) idle_.notify_all();
}

std::vector<RemoteInputDispatcher::Completion>
RemoteInputDispatcher::QueueReleaseLocked(const std::string& id) {
  std::vector<Completion> discarded;
  pending_.erase(std::remove_if(pending_.begin(), pending_.end(), [&](Item& item) {
    if (item.id != id) return false;
    if (item.completion) discarded.push_back(std::move(item.completion));
    return true;
  }), pending_.end());
  pending_counts_.erase(id);
  blocked_.insert(id);
  // Repeated overflow/disconnect must not defeat the retry backoff.
  if (auto retry = retries_.find(id); retry != retries_.end()) {
    retry->second.mouse_mask = 0;  // Escalate a button repair on disconnect.
  } else {
    pending_.push_back({id, std::nullopt, Clock::now()});
    pending_counts_[id] = 1;
  }
  ready_.notify_one();
  return discarded;
}

void RemoteInputDispatcher::QueueMouseReleaseLocked(const std::string& id,
                                                    unsigned mask) {
  // A concurrent disconnect/overflow already requested the broader cleanup.
  if (!blocked_.insert(id).second) return;
  // Keep subsequent clicks/keys queued, but don't apply them until the old
  // button is confirmed up. Never replay a timed-out down/click operation.
  pending_.push_front(
      {id, std::nullopt, Clock::now(), ItemKind::cleanup, mask});
  ++pending_counts_[id];
  ready_.notify_one();
}

std::optional<RemoteInputDispatcher::Item> RemoteInputDispatcher::NextLocked() {
  const auto now = Clock::now();
  auto next = retries_.end();
  for (auto it = retries_.begin(); it != retries_.end(); ++it)
    if (next == retries_.end() || it->second.due < next->second.due) next = it;
  auto it =
      std::find_if(pending_.begin(), pending_.end(), [&](const Item& item) {
        return !item.IsInput() || !blocked_.count(item.id);
      });
  // Alternate due retries with runnable queued work. Multiple slow cleanup
  // calls must not monopolize this worker; continuous input must not starve
  // recovery either. Input for the recovering controller remains blocked.
  if (next != retries_.end() && next->second.due <= now &&
      (it == pending_.end() || !last_was_retry_)) {
    last_was_retry_ = true;
    return Item{next->first, std::nullopt, next->second.due, ItemKind::cleanup,
                next->second.mouse_mask};
  }
  if (it == pending_.end()) return std::nullopt;
  last_was_retry_ = false;
  Item item = std::move(*it);
  pending_.erase(it);
  if (!item.IsReset() && --pending_counts_.at(item.id) == 0)
    pending_counts_.erase(item.id);
  return item;
}

bool RemoteInputDispatcher::ShouldReportLocked(const Item& item,
                                               Clock::time_point now,
                                               int64_t queued_ms,
                                               int64_t execution_ms,
                                               InputOutcome outcome) {
  if (!report_) return false;
  auto& state = logs_[item.id];
  auto& last = outcome == InputOutcome::failed
                   ? state.failure[item.IsInput() ? 0 : 1]
                   : state.slow;
  if (outcome != InputOutcome::failed && queued_ms < 50 && execution_ms < 50)
    return false;
  if (last != Clock::time_point{} && now - last < std::chrono::seconds(2))
    return false;
  last = now;
  return true;
}

void RemoteInputDispatcher::RemoveQueuedCleanupLocked(const std::string& id) {
  // Cleanup queued during the running call covers the same old state. Merge
  // duplicates so they cannot bypass backoff or release a later session twice.
  const size_t before = pending_.size();
  pending_.erase(std::remove_if(pending_.begin(), pending_.end(),
                                [&](const Item& queued) {
                                  return queued.id == id && queued.IsCleanup();
                                }),
                 pending_.end());
  const size_t removed = before - pending_.size();
  if (removed && (pending_counts_.at(id) -= removed) == 0)
    pending_counts_.erase(id);
}

void RemoteInputDispatcher::ScheduleRetryLocked(const std::string& id,
                                                unsigned mouse_mask,
                                                Clock::time_point finished) {
  auto [retry, inserted] = retries_.try_emplace(id);
  retry->second.mouse_mask = mouse_mask;
  if (!inserted)
    retry->second.delay =
        std::min(retry->second.delay * 2, std::chrono::milliseconds(1000));
  retry->second.due = finished + retry->second.delay;
  blocked_.insert(id);
}

void RemoteInputDispatcher::CompleteCleanupLocked(const Item& item,
                                                  InputOutcome outcome,
                                                  Clock::time_point finished) {
  if (stopping_) {
    retries_.erase(item.id);
    blocked_.erase(item.id);
    return;
  }
  // A successful button repair cannot discharge a concurrent request to
  // release all keyboard/mouse state after disconnect or queue overflow.
  const bool queued_full_cleanup =
      item.mouse_mask &&
      std::any_of(pending_.begin(), pending_.end(), [&](const Item& queued) {
        return queued.id == item.id && queued.IsCleanup() && !queued.mouse_mask;
      });
  if (queued_full_cleanup) {
    retries_.erase(item.id);  // The queued full cleanup owns recovery now.
    return;
  }
  auto retry = retries_.find(item.id);
  if (item.mouse_mask && retry != retries_.end() && !retry->second.mouse_mask) {
    if (outcome == InputOutcome::failed)
      ScheduleRetryLocked(item.id, 0, finished);
    else
      retry->second.due = finished;
    return;
  }
  RemoveQueuedCleanupLocked(item.id);
  if (outcome == InputOutcome::failed) {
    ScheduleRetryLocked(item.id, item.mouse_mask, finished);
  } else {
    retries_.erase(item.id);
    blocked_.erase(item.id);
  }
}

InputOutcome RemoteInputDispatcher::Execute(const Item& item) {
  if (item.IsReset()) return reset_display_();
  if (item.IsInput()) return apply_(item.id, *item.action);
  if (item.mouse_mask && release_mouse_)
    return release_mouse_(item.id, item.mouse_mask);
  return release_(item.id);
}

void RemoteInputDispatcher::Run() {
  std::unique_lock lock(mutex_);
  for (;;) {
    auto next = NextLocked();
    if (!next) {
      if (stopping_) return;
      auto due = Clock::time_point::max();
      for (const auto& [_, retry] : retries_) due = std::min(due, retry.due);
      if (due == Clock::time_point::max())
        ready_.wait(lock);
      else
        ready_.wait_until(lock, due);
      continue;
    }
    Item item = std::move(*next);
    executing_ = true;
    lock.unlock();
    const auto started = Clock::now();
    InputOutcome outcome = InputOutcome::failed;
    bool threw = false;
    try {
      outcome = Execute(item);
    } catch (...) {
      threw = true;
    }
    const auto finished = Clock::now();
    const auto queued_ms =
        std::chrono::duration_cast<std::chrono::milliseconds>(started -
                                                              item.queued_at)
            .count();
    const auto execution_ms =
        std::chrono::duration_cast<std::chrono::milliseconds>(finished -
                                                              started)
            .count();
    std::vector<Completion> discarded;
    lock.lock();
    if (item.IsCleanup()) {
      CompleteCleanupLocked(item, outcome, finished);
    } else if (item.IsInput() && !stopping_) {
      if (threw && connected_.count(item.id)) {
        discarded = QueueReleaseLocked(item.id);
      } else if (outcome == InputOutcome::failed) {
        if (item.action->type == ControlType::touch_frame)
          discarded = QueueReleaseLocked(item.id);
        else if (const unsigned mask = MouseUpMask(*item.action))
          QueueMouseReleaseLocked(item.id, mask);
      }
    }
    const bool report =
        ShouldReportLocked(item, finished, queued_ms, execution_ms, outcome);
    if (!connected_.count(item.id) && !blocked_.count(item.id) &&
        !pending_counts_.count(item.id))
      logs_.erase(item.id);
    lock.unlock();
    RejectDiscarded(discarded);
    if (item.completion) {
      try { item.completion(outcome); } catch (...) {}
    }
    if (report) {
      try {
        report_(item.id, queued_ms, execution_ms, outcome);
      } catch (...) {
      }  // Diagnostics must not terminate the input worker.
    }
    lock.lock();
    executing_ = false;
    if (pending_.empty()) idle_.notify_all();
  }
}

}  // namespace crossdesk
