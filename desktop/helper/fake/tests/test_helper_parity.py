#!/usr/bin/env python3
"""Parity test: pet-helper (C++) vs scripts/helper.py on the same fake compositor fixtures.

usage: test_helper_parity.py PET_HELPER_EXE SCRIPTS_DIR FIXTURES_DIR

Each fixture (fake/fixtures/*.json, format in fake/README.md) lists "cases" (argv lists).
For every case we run the native helper with PET_FAKE_COMPOSITOR=<fixture> and run
helper.py in-process with its compositor/terminal adapters monkeypatched to read the same
fixture, then compare the parsed JSON. Random parts (letter runs) are compared
structurally: same number of runs drawn from the same alphanumeric words, each a valid
2..5 character slice at the reported row/column (columns in code points).
"""
import contextlib
import glob
import io
import json
import os
import re
import subprocess
import sys

ALNUM = re.compile(r"[A-Za-z0-9]+")


class FakeCompositor:
    NAME = "fake"

    def __init__(self, fx):
        self.fx = fx

    def available(self):
        return self.fx.get("available", True)

    def monitors(self):
        return [dict(m) for m in self.fx.get("monitors", [])]

    def focused_monitor(self):
        mons = self.monitors()
        return next((m for m in mons if m["focused"]), mons[0] if mons else None)

    def list_windows(self):
        wins = self.fx.get("windows")
        return None if wins is None else [dict(w) for w in wins]

    def active_window(self):
        return self.fx.get("active")

    def cursor_pos(self):
        c = self.fx.get("cursor")
        return tuple(c) if c else None


class FakeTerminal:
    NAME = "fake"

    def __init__(self, section):
        self.s = section

    def _entry(self, w):
        return self.s.get("windows", {}).get(w["id"], {})

    def matches(self, w):
        return w["app"] in self.s.get("apps", [])

    def priority(self, w):
        return self._entry(w).get("priority", 10)

    def grid_info(self, w, scale):
        g = self._entry(w).get("grid")
        if isinstance(g, str):
            return g
        if not isinstance(g, dict):
            return "no-remote-control"
        return dict(g)

    def read_cells(self, w, info):
        lines = self._entry(w).get("lines")
        return None if lines is None else list(lines)


def python_helper(helper, fx, argv):
    comp = FakeCompositor(fx)
    helper.adapters.detect = lambda: comp if comp.available() else None
    term_section = fx.get("terminals")
    if term_section is not None:
        fake = FakeTerminal(term_section)
        helper.terminals.adapter_for = lambda w: fake if fake.matches(w) else None
        helper.terminals.KNOWN_UNSUPPORTED = tuple(a.lower() for a in term_section.get("known_unsupported", []))
    else:
        helper.terminals.adapter_for = lambda w: None
        helper.terminals.KNOWN_UNSUPPORTED = ()
    buf = io.StringIO()
    with contextlib.redirect_stdout(buf):
        helper.main(list(argv))
    return json.loads(buf.getvalue())


def native_helper(exe, fixture_path, argv):
    env = dict(os.environ, PET_FAKE_COMPOSITOR=fixture_path)
    r = subprocess.run([exe] + list(argv), capture_output=True, env=env, timeout=20)
    out = r.stdout.decode("utf-8")
    assert r.returncode == 0, "exit %d, stderr=%r" % (r.returncode, r.stderr)
    assert out.endswith("\n") and out.count("\n") == 1, "stdout must be one JSON line: %r" % out
    return json.loads(out)


def word_of(lines, row, col):
    """Start column of the alphanumeric word (>= 2 chars) containing `col`, or None."""
    for m in ALNUM.finditer(lines[row]):
        if m.start() <= col < m.end() and m.end() - m.start() >= 2:
            return m.start(), m.end()
    return None


def check_runs(runs, fx, address, cols, rows, who):
    lines = fx["terminals"]["windows"][address]["lines"]
    lines = [l[:cols] for l in lines[:rows]]
    words = []
    for run in runs:
        r, c, t = run["row"], run["col"], run["text"]
        assert 0 <= r < len(lines), "%s: bad row %r" % (who, run)
        assert 2 <= len(t) <= 5, "%s: bad length %r" % (who, run)
        assert lines[r][c:c + len(t)] == t, "%s: text mismatch %r vs %r" % (who, run, lines[r][c:c + len(t)])
        w = word_of(lines, r, c)
        assert w and c + len(t) <= w[1], "%s: run not inside one word %r" % (who, run)
        words.append((r, w[0]))
    assert len(set(words)) == len(words), "%s: two runs from one word" % who
    return sorted(words)


def expected_fullscreen(fx):
    if isinstance(fx.get("foreground_fullscreen"), bool):
        return fx["foreground_fullscreen"]
    comp = FakeCompositor(fx)
    mon, wins = comp.focused_monitor(), comp.list_windows()
    if not mon or wins is None:
        return False
    peers = [w for w in wins if w["workspace"] == mon["workspace"]]
    if not peers:
        return False
    return bool(min(peers, key=lambda w: w["focus_rank"])["fullscreen"])


def compare(fx, argv, py, cc):
    if argv[0] == "monitor" and py.get("reason") != "unsupported-compositor":
        assert "fullscreen" in cc, "monitor must report fullscreen"
        exp_fs = expected_fullscreen(fx) if py.get("ok") else False
        assert cc["fullscreen"] == exp_fs, "fullscreen %r != %r" % (cc["fullscreen"], exp_fs)
        cc = {k: v for k, v in cc.items() if k != "fullscreen"}
    if py.get("reason") == "unsupported-compositor":
        assert cc.get("reason") == "unsupported-compositor" and cc.get("ok") is False
        assert isinstance(cc.get("message"), str) and cc["message"]
        return
    if argv[0] == "scan" and py.get("ok"):
        pr, cr = py.pop("runs"), cc.pop("runs")
        a = check_runs(pr, fx, py["address"], py["cols"], py["rows"], "python")
        b = check_runs(cr, fx, cc["address"], cc["cols"], cc["rows"], "native")
        assert len(pr) == len(cr), "run count %d != %d" % (len(pr), len(cr))
        if len(pr) < 40:
            assert a == b, "runs come from different words:\n%r\n%r" % (a, b)
    assert py == cc, "JSON differs:\n python: %s\n native: %s" % (json.dumps(py, sort_keys=True),
                                                                  json.dumps(cc, sort_keys=True))


def main():
    exe, scripts, fixtures = sys.argv[1:4]
    sys.dont_write_bytecode = True
    sys.path.insert(0, os.path.abspath(scripts))
    import helper  # noqa: E402

    failures, total = 0, 0
    for path in sorted(glob.glob(os.path.join(fixtures, "*.json"))):
        with open(path, encoding="utf-8") as f:
            fx = json.load(f)
        for argv in fx.get("cases", []):
            total += 1
            label = "%s %s" % (os.path.basename(path), " ".join(argv))
            try:
                py = python_helper(helper, fx, argv)
                cc = native_helper(exe, path, argv)
                for _ in range(int(fx.get("repeat", 1)) - 1):   # random parts: try a few draws
                    compare(fx, argv, python_helper(helper, fx, argv), native_helper(exe, path, argv))
                compare(fx, argv, py, cc)
                print("ok    " + label)
            except AssertionError as e:
                failures += 1
                print("FAIL  %s: %s" % (label, e))

    # usage errors: exit 2, nothing on stdout
    for argv in ([], ["geom"], ["bogus"]):
        total += 1
        r = subprocess.run([exe] + argv, capture_output=True, timeout=20)
        if r.returncode != 2 or r.stdout:
            failures += 1
            print("FAIL  usage %r: exit %d stdout %r" % (argv, r.returncode, r.stdout))
        else:
            print("ok    usage %r" % (argv,))

    # no adapter at all (Linux without PET_FAKE_COMPOSITOR; macOS always has its native one)
    if sys.platform.startswith("linux"):
        total += 1
        env = {k: v for k, v in os.environ.items() if k != "PET_FAKE_COMPOSITOR"}
        r = subprocess.run([exe, "monitor"], capture_output=True, env=env, timeout=20)
        o = json.loads(r.stdout)
        if o.get("ok") is not False or o.get("reason") != "unsupported-compositor":
            failures += 1
            print("FAIL  no adapter: %r" % o)
        else:
            print("ok    no adapter -> unsupported-compositor")

    print("%d/%d passed" % (total - failures, total))
    return 1 if failures else 0


if __name__ == "__main__":
    sys.exit(main())
