# Building BanDesk from source

BanDesk is free software under the [GNU GPL v3](../LICENSE). The complete
source of every released build, including the bundled MiniRTC library, is
published at <https://remotedesk.bans.ir/source/>. Each archive is named after
the source revision it contains; the app shows its revision under
**About → Source code and build instructions**.

```sh
tar -xzf bandesk-source-<revision>.tar.gz
cd bandesk-source-<revision>
```

All commands below run from that folder. They are the commands the project's
build workflow (`.github/workflows/build.yml`) runs.

## Requirements

- [xmake](https://xmake.io) 3.1.1 or newer. xmake downloads the remaining
  C/C++ libraries (Slint, SDL, FFmpeg and others) on the first build.
- Rust (stable), used to build the Slint user interface.
- Disk space: about 25 GB for the build folder and the xmake package cache,
  more with CUDA. The first build takes a long time; later builds are
  incremental.

`--CROSSDESK_VERSION` sets the app version. The examples use `1.0.0`.

## Linux (amd64)

Tested on Ubuntu 24.04. Install a C++ toolchain and the system libraries:

```sh
sudo apt install build-essential git pkg-config \
  libdbus-1-dev libsystemd-dev libfribidi-dev libdrm-dev libfuse-dev libfuse3-dev \
  libwayland-dev libxkbcommon-dev libatspi2.0-dev
```

Build and run:

```sh
xmake f -m release --CROSSDESK_VERSION=1.0.0 --USE_CUDA=false -y
xmake b -vy bandesk
xmake r bandesk
```

The binary is written to `build/linux/x86_64/release/bandesk`. To make the
Debian packages `bandesk-linux-amd64-1.0.0.deb` and
`bandesk-virtual-desktop-xfce-linux-amd64-1.0.0.deb`:

```sh
./apps/desktop/scripts/linux/pkg_amd64.sh 1.0.0
```

The packages install to `/usr/lib/bandesk` with a `/usr/bin/bandesk`
launcher. `--USE_CUDA=true` enables NVIDIA hardware encoding and needs a
CUDA 12 toolkit (direct NVENC 13.0 encoding needs NVIDIA driver 570 or newer
at runtime); `--USE_WAYLAND=true` adds Wayland screen capture through
PipeWire.

## Windows (x64)

Needs Windows 10 or newer, Visual Studio 2022 with the **Desktop development
with C++** workload, and [NSIS](https://nsis.sourceforge.io) 3 for the
installer. In PowerShell:

```powershell
xmake f -p windows -a x64 -m release --CROSSDESK_VERSION=1.0.0 --CROSSDESK_PORTABLE=false --USE_CUDA=false -y
xmake b -vy bandesk
xmake r bandesk
```

To make the installer `apps/desktop/scripts/windows/bandesk-win-x64-1.0.0.exe`:

```powershell
./apps/desktop/scripts/windows/pkg.ps1 -Version 1.0.0 -Arch x64
```

For a portable ZIP, build with `--CROSSDESK_PORTABLE=true` and add
`-Portable` to `pkg.ps1`. When copying a build by hand, keep the runtime
libraries, both service helpers and the `usbmmidd_v2` driver folder that
xmake places next to `BanDesk.exe`.

## macOS (Apple Silicon or Intel)

Needs macOS 13 or newer and Xcode.

```sh
xmake f --target_minver=13.0 --CROSSDESK_VERSION=1.0.0 --USE_CUDA=false -y
xmake b -vy bandesk
```

Make an unsigned installer with the script for your Mac (`pkg_arm64.sh` for
Apple Silicon, `pkg_x64.sh` for Intel):

```sh
./apps/desktop/scripts/macos/pkg_arm64.sh 1.0.0
```

This writes `bandesk-macos-arm64-1.0.0.pkg`, which installs
`/Applications/BanDesk.app`. Unsigned apps need the usual macOS approval on
first launch. Grant screen recording, accessibility and microphone access in
System Settings.

## Build options

```
--CROSSDESK_VERSION=x.y.z        App version shown in About and used by the updater
--CROSSDESK_PORTABLE=true/false  Portable variant (Windows), off by default
--USE_CUDA=true/false            NVIDIA hardware video encoding (NVENC 13.0 needs driver 570 or newer)
--USE_WAYLAND=true/false         Wayland screen capture (Linux)
--CROSSDESK_UPDATE_PUBLIC_KEY=   Ed25519 key (64 hex characters) that update packages must be signed with
```

The default update key is BanDesk's own, so your build can install official
BanDesk updates. With a different key, it only installs updates signed with
that key.

## Workflow action lockfile

`.github/workflows/actions.lock` records the commit of every action the
build workflow uses, and every action it uses must have an entry there. After
adding or changing a `uses:` line, regenerate it from the repository root with
the GitHub CLI extension and commit it with the change:

```sh
gh extension install github/gh-actions-lock   # once
gh actions-lock
```

## Help

For questions, visit <https://bans.ir>.
