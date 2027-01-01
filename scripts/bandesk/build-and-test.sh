#!/bin/bash
# Build the Linux app and run every desktop test. Fails on a build error or on a
# test that is not in known-test-failures.txt. Hold the server's build lock.
set -uo pipefail
cd "$(dirname "$0")/../.."
known=$(grep -v '^#' scripts/bandesk/known-test-failures.txt || true)
jobs=${JOBS:-2} mode=build/linux/x86_64/release bad=0 passed=0
work=$(mktemp -d); trap 'rm -rf -- "$work"; python3 scripts/bandesk/patch_deps.py --revert' EXIT

# The interface tests need a display.
if [ -z "${DISPLAY:-}" ]; then exec xvfb-run -a "$PWD/scripts/bandesk/build-and-test.sh"; fi
python3 scripts/bandesk/patch_deps.py || { echo "FAILED: MiniRTC patch"; exit 1; }
xmake f -y -m release --USE_CUDA=false --USE_WAYLAND=false > "$work/conf" 2>&1 || { tail -40 "$work/conf"; echo "FAILED: configure"; exit 1; }
echo "APP $(date +%T)"
xmake b -j"$jobs" -y bandesk > "$work/app" 2>&1 || { tail -40 "$work/app"; echo "FAILED: app build"; exit 1; }
echo "TESTS $(date +%T)"
targets=$(xmake show -l targets --json 2>/dev/null |
  python3 -c 'import json,sys; print("\n".join(t for t in json.load(sys.stdin) if t.endswith("_test")))')
[ -n "$targets" ] || { echo "FAILED: no test targets found"; exit 1; }
# The tests are not installed next to the Slint library, unlike the app.
slint=$(find ~/.xmake/packages/s/slint -name libslint_cpp.so -printf "%T@ %h\n" 2>/dev/null | sort -rn | head -1 | cut -d" " -f2-)
export LD_LIBRARY_PATH="$slint${LD_LIBRARY_PATH:+:$LD_LIBRARY_PATH}"
for test in $targets; do
  if ! xmake b -j"$jobs" -y "$test" > "$work/log" 2>&1; then why="does not build"
  elif timeout 120 "$mode/$test" > "$work/log" 2>&1; then passed=$((passed + 1)); continue
  else why="fails"; fi
  if grep -qx "$test" <<< "$known"; then echo "KNOWN $test $why"
  else echo "BAD $test $why"; tail -8 "$work/log" | cut -c1-300; bad=$((bad + 1)); fi
done
echo "RESULT passed=$passed bad=$bad $(date +%T)"
[ $bad = 0 ]
