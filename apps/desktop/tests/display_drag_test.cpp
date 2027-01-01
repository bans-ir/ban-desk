#include <condition_variable>
#include <iostream>
#include <mutex>
#include <tuple>
#include <vector>

#include "features/input/display_drag.h"
#include "features/input/remote_input_dispatcher.h"
#include "features/input/remote_mouse_buttons.h"

namespace {

using namespace crossdesk;
using Hit = DisplayDrag::Hit;
using Route = DisplayDrag::Route;

bool Expect(bool condition, const char* message) {
  if (!condition) std::cerr << message << '\n';
  return condition;
}

bool CheckRouting() {
  const auto frame = ContainedVideoBounds(1280, 720, 1024, 768);
  const auto first = Hit::FromClient(0, {640, 390}, 30, frame, 1);
  const auto portrait = ContainedVideoBounds(800, 800, 900, 1600);
  const auto second = Hit::FromClient(1, {400, 420}, 20, portrait, 1.5f);
  const auto edge = Hit::FromClient(1, {624.5f, 819.5f}, 20, portrait, 1.5f);
  const auto bar = Hit::FromClient(1, {100, 420}, 20, portrait, 1.5f);
  bool ok = Expect(first.point && first.point->x == .5f && first.point->y == .5f &&
                   second.point && second.point->x == .5f && second.point->y == .5f &&
                   edge.point && edge.point->x == 1 && edge.point->y == 1 && !bar.point,
                   "each window must use its own inset, frame and physical pixel size");
  DisplayDrag drag{0, 5};
  ok &= Expect(drag.Current(0, 5) && !drag.Current(1, 5) && !drag.Current(0, 6),
               "changing the input owner or display revision must invalidate the grab");
  ok &= Expect(drag.Resolve(first, false, false) == Route::Source &&
               drag.Resolve({}, false, true) == Route::Hold &&
               drag.Resolve(bar, false, false) == Route::Hold && !drag.crossed,
               "a window gap or a black bar cannot start a transfer or switch displays");
  ok &= Expect(drag.Resolve(second, false, false) == Route::Target && drag.crossed &&
               drag.Resolve({}, false, true) == Route::Hold &&
               drag.Resolve(first, true, false) == Route::Target,
               "returning to the source must keep the whole gesture on the remote desktop");
  DisplayDrag quick{1, 5};
  ok &= Expect(quick.Resolve(first, true, false) == Route::Target && quick.crossed,
               "a release without a preceding move must use the final window");
  for (bool external : {false, true}) {
    DisplayDrag files{0, 5};
    files.Resolve(second, false, false);
    ok &= Expect(files.Resolve(external ? Hit{} : bar, true, external) == Route::Cancel,
                 "an invalid drop must not move files into the last folder or start a download");
  }
  ok &= Expect(DisplayDrag{0, 5}.Resolve({}, true, true) == Route::LocalDrop &&
               DisplayDrag{0, 5}.Resolve(bar, true, false) == Route::Cancel,
               "a quick release on another display's black bar must cancel the drag");
  return ok;
}

// Exercise the actual wire representation, peer input queue and controller
// ownership. Only the native operating system injection is replaced.
bool CheckDelivery(int source, int target) {
  using Event = std::tuple<MouseFlag, int, float, float>;
  std::vector<Event> injected;
  RemoteMouseButtons buttons;
  buttons.SetEnabled(true);
  unsigned released = 0;
  RemoteInputDispatcher input(
      [&](const std::string& id, const RemoteAction& action) {
        return buttons.Apply(id, action.m.flag, [&] {
          injected.emplace_back(action.m.flag, action.mouse_display, action.m.x, action.m.y);
          return InputOutcome::applied;
        });
      },
      [&](const std::string& id) {
        return buttons.ReleaseController(id, [&](unsigned mask) {
          released |= mask;
          return mask;
        }) ? InputOutcome::applied : InputOutcome::failed;
      });
  input.Connect("owner");
  input.Connect("other");
  uint64_t sequence = 0;
  const auto send = [&](const char* id, MouseFlag flag, int display, float x, float y) {
    RemoteAction event{};
    event.type = ControlType::mouse;
    event.m = {};
    event.m.flag = flag;
    event.m.x = x;
    event.m.y = y;
    event.mouse_display = display;
    event.pointer_sequence = ++sequence;
    RemoteAction decoded{};
    return decoded.from_json(event.to_json()) &&
           input.Push(id, decoded) == RemoteInputDispatcher::Result::queued;
  };
  bool ok = send("owner", left_down, source, .25f, .5f) &&
            send("other", left_up, target, .75f, .25f) &&
            send("owner", MouseFlag::move, target, .75f, .25f) &&
            send("owner", left_up, target, .75f, .25f);
  input.WaitIdle();
  ok &= Expect(injected == std::vector<Event>{{left_down, source, .25f, .5f},
                 {MouseFlag::move, target, .75f, .25f}, {left_up, target, .75f, .25f}},
               "only the original controller can release the drag on the new display");
  ok &= send("owner", left_down, source, .25f, .5f) &&
        send("owner", MouseFlag::move, target, .5f, .5f);
  input.WaitIdle();
  input.Disconnect("owner");
  input.WaitIdle();
  ok &= Expect(released == 1 && send("other", left_down, target, .5f, .5f),
               "disconnect must release the held left button");
  input.WaitIdle();
  ok &= Expect(injected.size() == 6 && std::get<0>(injected.back()) == left_down,
               "a new drag must be possible after disconnect");
  return ok;
}

// Scrolling faster than the host can inject must not fill the queue, lose a
// step, or let a click or key run before the scroll that came first.
bool CheckScrollBacklog() {
  std::mutex mutex;
  std::condition_variable changed;
  bool open = false, busy = false;
  std::vector<RemoteAction> injected;
  RemoteInputDispatcher input(
      [&](const std::string&, const RemoteAction& action) {
        std::unique_lock lock(mutex);
        busy = true;
        changed.notify_all();
        changed.wait(lock, [&] { return open; });
        injected.push_back(action);
        return InputOutcome::applied;
      },
      [](const std::string&) { return InputOutcome::applied; });
  input.Connect("viewer");
  uint64_t sequence = 0;
  const auto push = [&](MouseFlag flag, float x, int steps = 0, int delta = 0) {
    RemoteAction event{};
    event.type = ControlType::mouse;
    event.m = {};
    event.m.flag = flag;
    event.m.x = event.m.y = x;
    event.m.s = steps;
    event.m.wheel_delta = delta;
    event.mouse_display = 0;
    event.pointer_sequence = ++sequence;
    return input.Push("viewer", event);
  };
  using Result = RemoteInputDispatcher::Result;
  push(MouseFlag::move, 0);  // Occupies the worker while the rest is queued.
  {
    std::unique_lock lock(mutex);
    changed.wait(lock, [&] { return busy; });
  }
  bool overflow = false;
  for (int i = 1; i <= 1000; ++i) {
    overflow |= push(wheel_vertical, i / 2000.f, 0, 3) == Result::overflow;
    overflow |= push(MouseFlag::move, i / 2000.f) == Result::overflow;
  }
  push(left_down, .5f);
  push(left_up, .5f);
  push(wheel_vertical, .5f, 2);
  push(wheel_vertical, .5f, 3);
  push(wheel_vertical, .5f, -1);      // A reversal stays separate.
  push(wheel_horizontal, .5f, -4);    // So does the other axis,
  push(wheel_horizontal, .5f, 0, -60);  // and the other unit.
  {
    std::lock_guard lock(mutex);
    open = true;
  }
  changed.notify_all();
  input.WaitIdle();
  int precise = 0;
  size_t click = 0;
  std::vector<int> after;
  for (size_t i = 0; i < injected.size(); ++i) {
    const auto& m = injected[i].m;
    if (m.flag == left_down) click = i;
    if (m.flag != wheel_vertical && m.flag != wheel_horizontal) continue;
    if (!click) precise += m.wheel_delta;
    else after.push_back(m.s ? m.s : m.wheel_delta);
  }
  return Expect(!overflow, "scrolling must not overflow the input queue") &
         Expect(precise == 3000, "every scroll step must arrive before the click") &
         Expect(click && click <= 4 && injected[click - 1].m.x == .5f,
                "a scroll backlog must stay short and end at the newest position") &
         Expect(after == std::vector<int>{5, -1, -4, -60},
                "only steps of one axis, unit and direction can be combined");
}

}  // namespace

int main() {
  return CheckRouting() && CheckScrollBacklog() && CheckDelivery(0, 1) && CheckDelivery(1, 0) && CheckDelivery(1, 2) ? 0 : 1;
}
