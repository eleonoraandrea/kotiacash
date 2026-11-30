# Prebuilt binaries — Kotia Cash v2.4 (UI update 2026-12-01)

All packages include the CoinJoin audit fixes (RPC deadlock, data races,
dust outputs, fee estimation, splitter) plus the 2026-12-01 UI update
(splash logo fix, overview staking card, CoinJoin/TX management improvements).

| System | File | SHA256 |
|---|---|---|
| windows | `kotia-windows-coinjoin.zip` | `c6d008f068f497012701601449f1af29eafb9e76aa866a316258cb9b26f4722e` |
| linux | `kotia-linux-portable.tar.gz` | `fb9c37438b6f6b5614144741d5e11fcabd1ef45ac6fa4c83d57d96b05759e412` |
| linux | `kotia-wallet-coinjoin-v24.AppImage` | `34fc7124c1c939fa2bdc6c64d08a9e2b9505df0a39da1fcfa5a5bef313d3c27e` |
| linux | `kotia-qt-linux-v24.tar.gz` | `e84d67f30ebfe4d5a57306278dd8e678f7c2da6ef776bdc55b2c8dac7532d148` |
| linux | `kotia-daemon-linux-v24.tar.gz` | `b399f8f19709248dc58e237d50ba5b84228fbf645f9a043146aa0ff9e82fa9b4` |
| macos | `kotia-wallet-macos-x86_64.tar.gz` | `dd424cab5cb0c338ea5e3e9be72a57741a62319c75e7c9ad9e30f0dd8047034b` |
| macos | `kotia-wallet-macos-arm64.tar.gz` | `6cff1e1a93b0c49b06ab5cf280e82f0cd1241c7e6478e39221aaac6343832c08` |

## Contents

- **windows/**: `kotia-qt.exe` (GUI), `kotiad.exe` (node), `kotia-cli.exe`,
  `kotia-tx.exe` — x86_64
- **linux/**: portable package — launch with `./kotia-qt.sh` (GUI) or
  `./kotiad.sh` (node); Qt libraries are bundled, no installation required
- **linux/**: AppImage (`kotia-wallet-coinjoin-v24.AppImage`) — same build,
  single-file, `chmod +x` and run (forces X11/xcb, bundles known sync nodes)
- **linux/**: `kotia-qt-linux-v24.tar.gz` (GUI + cli + tx) and
  `kotia-daemon-linux-v24.tar.gz` (headless node only), for distro-packaged
  Qt systems
- **macos/**: `kotia-qt` (static GUI, Qt included), `kotiad`, `kotia-cli`,
  `kotia-tx` — x86_64 build for macOS 10.12+, arm64 build (Apple Silicon,
  M1/M2/M3/M4) for macOS 11+

## Quick start (Linux)

```bash
tar xf kotia-linux-portable.tar.gz
./kotia-linux-portable/kotia-qt.sh        # GUI wallet
# or headless:
./kotia-linux-portable/kotiad.sh -daemon  # node
./kotia-linux-portable/bin/kotia-cli help
```

Or, for the AppImage:

```bash
chmod +x kotia-wallet-coinjoin-v24.AppImage
./kotia-wallet-coinjoin-v24.AppImage      # GUI wallet
```

## Quick start (Windows)

Unzip the archive and run `kotia-qt.exe` (GUI) or `kotiad.exe` (headless
node) from a command prompt.

## Quick start (macOS)

```bash
tar xf kotia-wallet-macos-arm64.tar.gz    # Apple Silicon (M1/M2/M3/M4)
# or kotia-wallet-macos-x86_64.tar.gz for Intel Macs
./kotia-qt          # GUI (right-click -> Open on first launch)
./kotiad -daemon    # headless node
```
