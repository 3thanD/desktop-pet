#!/usr/bin/env python3
"""End-to-end test of DesktopPet (offscreen): strict QML load, client-mode IPC
round trips, single instance, full-screen hiding, `off`, quit.

usage: test_app.py <DesktopPet binary> <stub pet-helper>
"""
import json
import os
import subprocess
import sys
import tempfile
import time

APP, STUB = sys.argv[1], sys.argv[2]
home = tempfile.mkdtemp(prefix="dp-app-")
env = dict(os.environ, HOME=home, XDG_RUNTIME_DIR=home, QT_QPA_PLATFORM="offscreen",
           DESKTOP_PET_HELPER=STUB, DESKTOP_PET_IPC_NAME="dp-test-%d" % os.getpid(),
           DESKTOP_PET_STRICT_QML="1", DESKTOP_PET_FULLSCREEN="helper",
           DESKTOP_PET_FULLSCREEN_MS="300", STUB_FULLSCREEN="0")
env.pop("WAYLAND_DISPLAY", None)
failures = []


def check(cond, what):
    print(("ok   " if cond else "FAIL ") + what)
    if not cond:
        failures.append(what)


def client(*args, extra=None):
    e = dict(env, **(extra or {}))
    r = subprocess.run([APP] + list(args), env=e, capture_output=True, text=True, timeout=30)
    return r.returncode, r.stdout.strip(), r.stderr.strip()


# not running: status must not launch the app
code, out, err = client("status")
check(code == 1 and "not running" in err, "status without a running pet fails cleanly")

app = subprocess.Popen([APP], env=env, stdout=subprocess.PIPE, stderr=subprocess.STDOUT, text=True)
deadline = time.time() + 15
while time.time() < deadline and client("ping")[1] != "ok":
    time.sleep(0.2)
check(client("ping") == (0, "ok", ""), "ping round trip")

code, out, _ = client("status")
st = json.loads(out) if code == 0 else {}
check(st.get("pet") == "slime" and "hunger" in st, "status returns PetCore's status JSON")
check(client("feed")[1] == "ok", "feed")
check(client("bubble", "hello there")[1] == "ok", "bubble with an argument")
check(client("nosuchmethod")[0] == 1, "unknown method is an error")

# second plain launch: exits at once, the first instance keeps running
r = subprocess.run([APP], env=env, capture_output=True, text=True, timeout=15)
check(r.returncode == 0 and app.poll() is None, "single instance")

# full screen on the pet's monitor hides every pet window
check(client("visible")[1] == "true", "pet visible")
flag = os.path.join(home, "fullscreen")
open(flag, "w").close()
deadline = time.time() + 5
while time.time() < deadline and client("visible")[1] != "false":
    time.sleep(0.2)
check(client("visible")[1] == "false", "a full-screen app hides the pet")
os.remove(flag)
deadline = time.time() + 5
while time.time() < deadline and client("visible")[1] != "true":
    time.sleep(0.2)
check(client("visible")[1] == "true", "the pet comes back after full screen ends")

code, _, _ = client("off")
check(code == 0 and client("visible")[1] == "false", "off hides the pet")
check(client("on")[1] == "ok" and client("visible")[1] == "true", "on shows it again")

check(client("quit")[1] == "ok", "quit")
try:
    rc = app.wait(timeout=10)
except subprocess.TimeoutExpired:
    app.kill()
    rc = -1
log = app.stdout.read()
check(rc == 0, "app exits with 0 (got %s)" % rc)
check("STRICT-QML" not in log, "no QML warnings")
state = os.path.join(home, ".local/state/desktop-pet/state.json")
check(os.path.exists(state), "state.json saved")

if failures:
    print("\n--- app output\n" + log)
    sys.exit(1)
