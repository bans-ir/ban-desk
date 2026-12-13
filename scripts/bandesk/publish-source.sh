#!/bin/bash
# Publish the complete source of a BanDesk build to
# https://remotedesk.bans.ir/source/ (the About panel's "View source" and
# "Build guide" links). BanDesk is GPL-3.0: every released binary must have
# its corresponding source available, so publish-release.sh runs this too.
#
#   scripts/bandesk/publish-source.sh            # source of the checked-out commit
#
# Writes bandesk-source-<commit>.tar.gz (application plus the MiniRTC
# submodule at the exact recorded commits), BUILD.md and an index page.
set -euo pipefail
WEB=${BANDESK_WEB:-/var/www/bandesk-updates}
SRC="$WEB/source"
repo=$(cd "$(dirname "$0")/../.." && pwd)
cd "$repo"

if [ -n "$(git status --porcelain --untracked-files=no)" ]; then
    echo "Commit local changes first: the archive must match a recorded commit." >&2
    exit 1
fi
rev=$(git rev-parse HEAD)
short=${rev:0:12}
name="bandesk-source-$short"
work=$(mktemp -d)
trap 'rm -rf "$work"' EXIT

git archive --format=tar --prefix="$name/" HEAD > "$work/app.tar"
mkdir -p "$work/tree"
tar -xf "$work/app.tar" -C "$work/tree"
git submodule foreach --quiet --recursive 'echo "$displaypath $sha1"' |
while read -r path sha; do
    rm -rf "$work/tree/$name/$path"
    mkdir -p "$work/tree/$name/$path"
    git -C "$path" archive --format=tar "$sha" | tar -xf - -C "$work/tree/$name/$path"
done
echo "$rev" > "$work/tree/$name/SOURCE_REVISION"
tar -C "$work/tree" --sort=name --owner=0 --group=0 --numeric-owner \
    -czf "$work/$name.tar.gz" "$name"

mkdir -p "$SRC"
install -m 644 "$work/$name.tar.gz" "$SRC/$name.tar.gz"
install -m 644 docs/BUILD.md "$SRC/BUILD.md"
install -m 644 LICENSE "$SRC/LICENSE.txt"

{
    cat <<'EOF'
<!doctype html>
<html lang="fa" dir="rtl">
<head>
<meta charset="utf-8">
<meta name="viewport" content="width=device-width, initial-scale=1">
<title>کد منبع BanDesk</title>
<style>
body { font-family: Vazirmatn, Tahoma, sans-serif; max-width: 760px; margin: 40px auto; padding: 0 16px; line-height: 1.8; color: #222; }
code { direction: ltr; unicode-bidi: embed; }
li { margin: 4px 0; }
.en { direction: ltr; text-align: left; color: #555; }
</style>
</head>
<body>
<h1>کد منبع BanDesk</h1>
<p>BanDesk تحت مجوز <a href="LICENSE.txt">GNU GPL نسخهٔ ۳</a> منتشر می‌شود. کد منبع کامل هر نسخه، همراه با کتابخانهٔ MiniRTC، در فایل‌های زیر است. شناسهٔ «نسخهٔ کد منبع» را در برنامه، در «درباره ← کد منبع و دستورالعمل ساخت» ببینید و فایل هم‌نام را بردارید. <a href="BUILD.md">راهنمای ساخت</a></p>
<p class="en">BanDesk is released under the <a href="LICENSE.txt">GNU GPL v3</a>. Each archive below is the complete source of one build, including MiniRTC. Match the source revision shown in the app under About → Source code and build instructions. <a href="BUILD.md">Build guide</a></p>
<ul>
EOF
    for f in $(ls -t "$SRC"/bandesk-source-*.tar.gz); do
        b=$(basename "$f")
        r=${b#bandesk-source-}; r=${r%.tar.gz}
        # The app's Persian font draws digits in Persian; show both forms.
        fa=$(printf '%s' "$r" | sed 's/0/۰/g;s/1/۱/g;s/2/۲/g;s/3/۳/g;s/4/۴/g;s/5/۵/g;s/6/۶/g;s/7/۷/g;s/8/۸/g;s/9/۹/g')
        printf '<li><a href="%s"><code>%s</code></a> — نسخهٔ کد منبع <bdi dir="ltr">%s</bdi> — %s</li>\n' \
            "$b" "$b" "$fa" "$(date -r "$f" +%Y-%m-%d)"
    done
    echo '</ul>'
    echo '</body>'
    echo '</html>'
} > "$work/index.html"
install -m 644 "$work/index.html" "$SRC/index.html"
echo "Published source $short: https://remotedesk.bans.ir/source/$name.tar.gz"
