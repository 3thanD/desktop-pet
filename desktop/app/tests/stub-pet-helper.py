#!/usr/bin/env python3
"""Stub pet-helper for tests: canned JSON in the shapes of scripts/helper.py.
Logs each call to $STUB_HELPER_LOG. With $STUB_FULLSCREEN set, `monitor` has a
"fullscreen" field: true while the file $HOME/fullscreen exists (else no field);
$STUB_MONITOR overrides the monitor name."""
import json, os, sys

args = sys.argv[1:]
log = os.environ.get("STUB_HELPER_LOG")
if log:
    with open(log, "a") as f:
        f.write(" ".join(args) + "\n")
mon = os.environ.get("STUB_MONITOR", "")
cmd = args[0] if args else ""
if cmd == "monitor":
    out = {"ok": True, "monitor": mon}
    if os.environ.get("STUB_FULLSCREEN") is not None:
        out["fullscreen"] = os.path.exists(os.path.join(os.environ.get("HOME", ""), "fullscreen"))
elif cmd == "scan":
    out = {"ok": False, "reason": "unsupported-terminal", "monitor": mon, "terminals": ["notepad"]}
elif cmd == "cursor":
    out = {"ok": True, "x": 300, "y": 200, "monitor": mon}
elif cmd == "geom":
    out = {"ok": True, "exists": False}
elif cmd == "dock-info":
    out = {"ok": True, "installed": False, "pinned": []}
elif cmd in ("dock-steal", "dock-restore"):
    out = {"ok": True}
elif cmd == "talk":
    out = {"text": "hello from the stub", "source": "canned"}
else:
    out = {"ok": False}
print(json.dumps(out))
