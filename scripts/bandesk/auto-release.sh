#!/bin/bash
# Follow CrossDesk releases without anyone having to start it:
#
#   new CrossDesk release -> merge -> build and test -> tag -> GitHub builds the
#   installers -> sign and publish them -> installed apps update themselves
#
# Run by bandesk-auto-release.timer from a checkout used for nothing else. Each
# run first publishes a tagged BanDesk release that is not on the update site
# yet, then looks for a newer CrossDesk release. A merge conflict, build error or
# new test failure stops it before anything is pushed. The outcome is kept in
# $STATE/status.txt; details are in the journal:
#
#   journalctl -u bandesk-auto-release
#
#   --check   only say what would happen
set -euo pipefail
repo=$(cd "$(dirname "$0")/../.." && pwd)
STATE=${BANDESK_AUTO_STATE:-/srv/projects/bandesk-ci/auto}
LOCK=${BANDESK_BUILD_LOCK:-/srv/projects/loom-build.lock}
SITE=https://remotedesk.bans.ir/version.json
API=https://api.github.com/repos/bans-ir/ban-desk/releases/tags
UPSTREAM=https://github.com/kunkundi/crossdesk.git
# CrossDesk often follows a release with a fix a day later. Let it settle.
SETTLE_DAYS=${BANDESK_SETTLE_DAYS:-2}
MIN_FREE_GB=4
check=0; [ "${1:-}" = --check ] && check=1

mkdir -p "$STATE"
exec 8>"$STATE/run.lock"; flock -n 8 || { echo "Another run is active."; exit 0; }
cd "$repo"

report() { echo "$*"; echo "$(date '+%F %T') $*" > "$STATE/status.txt"; }
fail() { report "STOPPED: $*"; trap - ERR; exit 1; }
trap 'report "STOPPED: line $LINENO failed; see journalctl -u bandesk-auto-release"' ERR

own_version() { git show origin/main:apps/desktop/xmake/options.lua | grep -oP 'set_default\("\K\d+\.\d+\.\d+' | head -1; }
published() { curl -fsS -m 30 --retry 3 "$SITE" | python3 -c 'import json,sys; print(json.load(sys.stdin)["version"])'; }

# Prints the asset URLs once the installers for Linux and Windows are there.
release_assets() {
  curl -sS -m 30 "$API/$1" | python3 -c '
import json, sys
try: assets = json.load(sys.stdin).get("assets") or []
except ValueError: assets = []
done = [a for a in assets if a["state"] == "uploaded"]
names = " ".join(a["name"] for a in done)
if "bandesk-win-x64-v" in names and "bandesk-linux-amd64-v" in names:
    print("\n".join(a["browser_download_url"] for a in done))'
}

publish() {
  local tag=$1 urls="" previous="" dir
  echo "Waiting for the GitHub build of $tag"
  for _ in $(seq 1 90); do
    urls=$(release_assets "$tag" || true)
    # Assets are uploaded one by one; take them when the list stops growing.
    [ -n "$urls" ] && [ "$urls" = "$previous" ] && break
    previous=$urls; urls=""; sleep 120
  done
  [ -n "$urls" ] || fail "GitHub has no finished release for $tag. Check its Actions page."
  dir=$(mktemp -d "$STATE/release.XXXXXX")
  mkdir "$dir/files"
  while read -r url; do
    curl -fsSL --retry 5 --retry-all-errors -m 1200 -o "$dir/files/${url##*/}" "$url"
  done <<< "$urls"
  git show "$tag:apps/desktop/resources/release-notes.json" | python3 -c '
import json, sys
notes = json.load(sys.stdin)
for language in ("fa", "en-US"):
    title, *items = notes[language]
    print(f"## {title}\n")
    for item in items: print(f"- {item}")
    print()' > "$dir/notes.md"
  scripts/bandesk/login-check.sh "$dir/files/bandesk-linux-amd64-$tag.deb" ||
    fail "$tag cannot log in to the signaling server; not published. Files: $dir"
  scripts/bandesk/publish-release.sh "$tag" "$dir/notes.md" "$dir/files"
  rm -rf -- "$dir"
  [ "v$(published)" = "$tag" ] || fail "$tag was published, but version.json does not show it."
  report "PUBLISHED: $tag"
}

[ -z "$(git status --porcelain --untracked-files=no)" ] || fail "$repo has uncommitted changes."
git fetch -q --no-tags origin main

# 1. A tagged release that is not on the update site yet.
version=$(own_version)
tag=$(git ls-remote --tags --refs origin "v$version-*" | sed 's|.*refs/tags/||' | sort | tail -1)
if [ -n "$tag" ] && [ "v$(published)" != "$tag" ]; then
  if [ $check = 1 ]; then echo "Would publish $tag."; exit 0; fi
  git fetch -q origin "refs/tags/$tag:refs/tags/$tag"
  publish "$tag"
fi

# 2. The newest CrossDesk release that has settled.
latest=$(git ls-remote --tags --refs "$UPSTREAM" 'v*' | SETTLE=$SETTLE_DAYS python3 -c '
import datetime, os, re, sys
limit = (datetime.date.today() - datetime.timedelta(days=int(os.environ["SETTLE"]))).strftime("%Y%m%d")
found = []
for line in sys.stdin:
    m = re.search(r"refs/tags/(v(\d+)\.(\d+)\.(\d+)(?:-(\d+))?-(\d{8}))$", line)
    if m and m[6] <= limit:
        found.append((m[6], int(m[2]), int(m[3]), int(m[4]), int(m[5] or 0), m[1]))
print(max(found)[-1] if found else "")')
[ -n "$latest" ] || fail "Could not read the CrossDesk releases."
git fetch -q --no-tags "$UPSTREAM" "refs/tags/$latest"
commit=$(git rev-parse 'FETCH_HEAD^{commit}')
if git merge-base --is-ancestor "$commit" origin/main; then
  report "UP TO DATE: BanDesk $version includes CrossDesk $latest"
  exit 0
fi
if [ $check = 1 ]; then echo "Would merge CrossDesk $latest into BanDesk $version."; exit 0; fi
if [ -f "$STATE/failed" ] && [ "$(cat "$STATE/failed")" = "$commit $(git rev-parse origin/main)" ]; then
  echo "CrossDesk $latest already failed on this version of main; waiting for a fix."; exit 0
fi
free=$(df --output=avail -BG "$repo" | tail -1 | tr -dc 0-9)
[ "$free" -ge $MIN_FREE_GB ] || fail "Only $free GB free on the server; $MIN_FREE_GB GB needed."
# Do not repeat a failing merge every few hours; a new commit on main retries it.
stop() { echo "$commit $(git rev-parse origin/main)" > "$STATE/failed"; fail "CrossDesk $latest: $*"; }

git checkout -q -B auto-sync origin/main
git submodule update -q --init --recursive
echo "Merging CrossDesk $latest"
code=0; python3 -B scripts/bandesk/sync_upstream.py "$commit" > "$STATE/sync.log" 2>&1 || code=$?
if [ $code != 0 ]; then
  tail -40 "$STATE/sync.log"
  git reset -q --hard origin/main
  stop "needs a person to merge it. See $STATE/sync.log"
fi

# Release number, notes and commit.
IFS=. read -r major minor patch <<< "$version"
next="$major.$minor.$((patch + 1))"
sed -i "s/set_default(\"$version\")/set_default(\"$next\")/" apps/desktop/xmake/options.lua
grep -q "set_default(\"$next\")" apps/desktop/xmake/options.lua || stop "could not set the version."
NEXT=$next python3 - <<'PY'
import json, os
version = os.environ["NEXT"]
notes = {
    "fa": [f"تازه‌های BanDesk {version}",
           "بهبود کیفیت تصویر، پایداری اتصال و رفع اشکال‌ها."],
    "en-US": [f"What's New in BanDesk {version}",
              "Improvements to picture quality and connection stability, and bug fixes."],
}
with open("apps/desktop/resources/release-notes.json", "w", encoding="utf-8") as f:
    f.write(json.dumps(notes, ensure_ascii=False, indent=2) + "\n")
PY
git add -A
! git grep -qE '^(<<<<<<<|>>>>>>>) ' -- apps libs localization .github scripts || stop "conflict markers are left."
git commit -q -m "Merge CrossDesk $latest and release BanDesk $next"
git submodule update -q --init --recursive

# Build and test exactly what will be tagged.
echo "Building and testing BanDesk $next"
if ! flock -o "$LOCK" scripts/bandesk/build-and-test.sh > "$STATE/build.log" 2>&1; then
  tail -40 "$STATE/build.log"
  git checkout -q --detach origin/main
  stop "the build or a test failed. See $STATE/build.log"
fi
tail -5 "$STATE/build.log"

tag="v$next-$(TZ=Asia/Tehran date +%Y%m%d)"
git tag -a "$tag" -m "BanDesk $next"
# Atomic: refused as a whole if someone pushed to main in the meantime.
git push -q --atomic origin "HEAD:refs/heads/main" "refs/tags/$tag"
rm -f "$STATE/failed"
report "TAGGED: $tag from CrossDesk $latest"
publish "$tag"
