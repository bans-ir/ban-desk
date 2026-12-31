#!/bin/bash
# login-check.sh <linux .deb>: start the packaged app on an empty profile and
# fail unless the signaling server accepts its login. A release that cannot log
# in would cut off every installed copy that updates to it.
set -uo pipefail
work=$(mktemp -d); app=""
trap '[ -z "$app" ] || kill -- "-$app" 2>/dev/null; sleep 1; rm -rf -- "$work"' EXIT
dpkg-deb -x "$1" "$work/pkg" || exit 1
lib="$work/pkg/usr/lib/bandesk"; mkdir -p "$work/home"
HOME="$work/home" XDG_CONFIG_HOME="" XDG_CACHE_HOME="" XDG_DATA_HOME="" LD_LIBRARY_PATH="$lib" \
  FONTCONFIG_FILE=/etc/fonts/fonts.conf FONTCONFIG_PATH=/etc/fonts \
  setsid xvfb-run -a "$lib/bandesk-bin" > "$work/log" 2>&1 &
app=$!
for _ in $(seq 1 30); do
  sleep 2
  if grep -q "Connected to signal server" "$work/log"; then echo "LOGIN OK: ${1##*/}"; exit 0; fi
  if grep -q "Signaling login failed" "$work/log"; then break; fi
done
echo "LOGIN FAILED: ${1##*/}"
grep -E "login|ignal|error" "$work/log" | tail -5 | cut -c1-250
exit 1
