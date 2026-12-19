#!/usr/bin/env python3
"""Regenerate parity.json from scripts/helper.py (the reference implementation).
Run: python3 desktop/helper/features/tests/gen_parity.py > desktop/helper/features/tests/parity.json
The C++ port must produce the same clean_text output and the same prompts (with
"Linux desktop" -> "Windows desktop" and "Omarchy theme" -> "Windows theme")."""
import json, os, sys, time
sys.dont_write_bytecode = True
sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)), "../../../../scripts"))
import helper  # noqa: E402

clean = ["\x1b[31mHello\x1b[0m **world**", '  "Quoted line"  ', "a_b`c#d>e|f", "line1\nline2\ttab",
         "word " * 40, "x" * 130, "Hello, there; friend: " + "y" * 110, "h\u00e9llo w\u00f6rld \u00fcn\u00efcode " * 8,
         "\x1b]0;title\x07ok", "", '""'] 
NOW = 1000000.0
time.time = lambda: NOW
time.localtime = lambda *a: time.struct_time((2026, 12, 19, 14, 5, 0, 5, 353, 0))
prompts = [
    dict(p={"pet": "goblin", "name": "Grub", "stage": "teen", "theme": "windows-dark", "hunger": 80, "happiness": 55,
            "energy": 12, "mood": "sleepy", "ageDays": 3, "accessory": "bow", "trigger": "heist", "event": 'stole "Firefox"'},
         cfg={"persona": {"cat": "x"}},
         mem={"events": [{"t": NOW - 600, "text": 'ate "ls"'}, {"t": NOW - 30, "text": "got petted"}],
              "lines": [{"t": 1, "text": "Heh"}, {"t": 2, "text": "Mine!"}]},
         msg="", history=None),
    dict(p={"trigger": "chat"}, cfg={"pet": "cat", "names": {"cat": "Tom"}}, mem={}, msg="hi there",
         history=[{"who": "user", "text": "yo"}, {"who": "pet", "text": "meh"}]),
    dict(p={"trigger": "buddy-push", "pet": "dragon", "context": "focused window: wezterm - vim"},
         cfg={"persona": {"dragon": "You are a custom dragon."}}, mem={"events": [{"t": NOW - 7200, "text": "x"}] * 12}, msg="", history=None),
]
res = {"now": NOW, "hour": 14, "minute": 5,
       "clean": [[c, helper.clean_text(c)] for c in clean] + [["word " * 100, helper.clean_text("word " * 100, 400), 400]],
       "prompts": []}
for c in prompts:
    s, pr = helper.build_prompt(c["p"], c["cfg"], c["mem"], c["msg"], c["history"])
    res["prompts"].append({"in": c, "system": s, "prompt": pr})
print(json.dumps(res, indent=1))
