#!/bin/bash
# Publish a signed BanDesk desktop release to https://remotedesk.bans.ir/.
#
#   scripts/bandesk/publish-release.sh v1.0.1-20261215 notes.md ./artifacts
#
# artifacts/ holds the release installers with their build names, e.g.
#   bandesk-win-x64-v1.0.1-20261215.exe, bandesk-linux-amd64-v1.0.1-20261215.deb
# The version must include its release date (YYYYMMDD).
# Each installer is copied to the update site, then version.json is
# rewritten with signed update entries. The signing key never leaves
# /etc/bandesk (root only) and is checked against the public key built
# into clients before anything is signed.
set -euo pipefail
tag=${1:?tag, e.g. v1.0.1}
notes=${2:?release notes file (markdown)}
artifacts=${3:?directory with installers}
WEB=/var/www/bandesk-updates
KEY=/etc/bandesk/update-signing-key.pem
PUB=/etc/bandesk/update-signing-public.hex
repo=$(cd "$(dirname "$0")/../.." && pwd)

[[ $tag == v* ]] || { echo "tag must start with v" >&2; exit 1; }
[ -s "$notes" ] || { echo "notes file is empty: $notes" >&2; exit 1; }
compgen -G "$artifacts/*" >/dev/null || { echo "no artifacts in $artifacts" >&2; exit 1; }

# GPL: publish the matching source before the binaries go live.
"$repo/scripts/bandesk/publish-source.sh"
install -m 644 "$artifacts"/* "$WEB"/
tmp=$(mktemp "$WEB/.version.json.XXXXXX")
trap 'rm -f "$tmp"' EXIT
CROSSDESK_UPDATE_PRIVATE_KEY="$(sudo cat "$KEY")" \
CROSSDESK_UPDATE_PUBLIC_KEY="$(sudo cat "$PUB")" \
python3 "$repo/.github/scripts/update_version_manifest.py" \
  --current "$WEB/version.json" --output "$tmp" --artifacts "$artifacts" \
  --tag "$tag" --name "BanDesk ${tag#v}" --notes "$notes" --verify-downloads
chmod 644 "$tmp"
mv "$tmp" "$WEB/version.json"
trap - EXIT
echo "Published $tag: https://remotedesk.bans.ir/version.json"
