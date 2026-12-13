#!/bin/bash
# Build the BanDesk signaling server image.
# The source is CrossDesk Server v1.1.52 with server/*.patch applied
# (branch "bandesk" in /srv/projects/bandesk-server). The image uses this
# machine's Ubuntu release, the one the binary is built on.
# Usage: build-server-image.sh [source-dir] [image-tag]
# Then set CROSSDESK_IMAGE in the server's .env and run: docker compose up -d
set -euo pipefail
SRC=${1:-/srv/projects/bandesk-server}
cd "$SRC"
TAG=${2:-bandesk/signal-server:$(git rev-parse --short HEAD)}
flock /srv/projects/loom-build.lock bash -c 'xmake f -m release -y && xmake -j2 -y crossdesk_server'
mkdir -p dist
cp build/linux/x86_64/release/crossdesk_server dist/crossdesk_server
cp /etc/apt/sources.list.d/ubuntu.sources docker/apt.sources
docker build -f docker/bandesk.dockerfile -t "$TAG" .
echo "$TAG"
