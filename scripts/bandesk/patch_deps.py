#!/usr/bin/env python3
"""BanDesk's changes to MiniRTC, which stays a plain upstream submodule.

Run after the submodules are checked out and before building. Running it again
changes nothing; --revert restores the upstream files. It fails if upstream
changed the code it edits, so an update cannot silently drop a change.

Upstream uses a relay over TLS (turns:) only behind a proxy. Some networks drop
every plain relay connection, so use it whenever the server offers one. The
server must then have a certificate for its IP address as well.
"""
import hashlib
import pathlib
import subprocess
import sys

MINIRTC = pathlib.Path(__file__).resolve().parents[2] / "deps/submodules/minirtc"
# A fix for the relay's TLS connection on Windows, added to libnice's patches.
NICE_PATCH = pathlib.Path(__file__).with_name("turn_tls_connect_0.1.24.patch")
NICE_TARGET = MINIRTC / "thirdparty/libnice/patches/bandesk_turn_tls_connect_0.1.24.patch"
NICE_BYTES = NICE_PATCH.read_bytes().replace(b"\r\n", b"\n")
NICE_HASH = hashlib.sha256(NICE_BYTES).hexdigest()
NICE_ANCHOR = '    add_configs("relay_ready_revision",'
EDITS = [
    # Keep the addresses the server sends.
    ("src/pc/peer_connection.cpp", """\
  // Keep TLS hostnames intact for SNI and certificate verification. Only
  // proxied peers advertise this capability to the signaling service.
  if (!network_proxy_)
    config.servers.erase(std::remove_if(config.servers.begin(), config.servers.end(),
        [](const auto& server) { return server.tls; }), config.servers.end());
""", """\
  // BanDesk: relays over TLS are also used without a proxy.
"""),
    # Check their certificates against the system's trusted roots.
    ("src/rtc/minirtc_inner.cpp", """\
  peer_ptr->peer_connection = new PeerConnection();
#endif
""", """\
  nice_turn_tls_set_context_factory(&minirtc::WsClient::CreateTurnTlsContext);
  peer_ptr->peer_connection = new PeerConnection();
#endif
"""),
    ("thirdparty/libnice/xmake.lua", NICE_ANCHOR, f"""\
    add_patches("0.1.24", path.join(os.scriptdir(), "patches", "{NICE_TARGET.name}"),
        "{NICE_HASH}")
    add_configs("bandesk_turn_tls_revision", {{description = "TURN over TLS on Windows", default = "{NICE_HASH[:12]}", type = "string", readonly = true}})
{NICE_ANCHOR}"""),
]


def main():
    if "--revert" in sys.argv[1:]:
        files = [name for name, _, _ in EDITS]
        subprocess.run(["git", "-C", str(MINIRTC), "checkout", "-q", "--", *files], check=True)
        NICE_TARGET.unlink(missing_ok=True)
        return
    changed = {}
    for name, old, new in EDITS:
        data = (MINIRTC / name).read_bytes()
        eol = "\r\n" if b"\r\n" in data else "\n"
        old, new = (text.replace("\n", eol).encode() for text in (old, new))
        if data.count(new) == 1:
            continue
        if data.count(old) != 1:
            sys.exit(f"{name}: MiniRTC changed the code this patch edits; update {__file__}")
        changed[name] = data.replace(old, new)
    NICE_TARGET.write_bytes(NICE_BYTES)
    for name, data in changed.items():
        (MINIRTC / name).write_bytes(data)
    print("MiniRTC patched: " + ", ".join(changed) if changed else "MiniRTC is already patched")


main()
