#!/usr/bin/env bash
set -euo pipefail
root="$(cd -- "$(dirname -- "${BASH_SOURCE[0]}")/.." && pwd)"
cd "$root"
# The old grep test required unconditional deployment after synchronization.
# Exercise the real Windows service/Rime/IPC with disposable data instead.
python3 tools/test_sync_device_identity.py
python3 tools/test_safe_sync_runtime.py
