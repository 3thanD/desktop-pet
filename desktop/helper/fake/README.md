# Fake compositor (tests)

`PET_FAKE_COMPOSITOR=/path/fixture.json pet-helper <cmd>` replaces the platform adapter
with one that reads the fixture (any OS). Field names match the Python adapter dicts in
`scripts/adapters/__init__.py`, so the same fixture drives helper.py in
`fake/tests/test_helper_parity.py`.

```jsonc
{
  "available": true,                       // false -> "unsupported-compositor"
  "monitors": [{"name": "DP-1", "x": 0, "y": 0, "w": 1920, "h": 1080, "scale": 1.0,
                "focused": true, "workspace": "1", "overlay_open": false}],
  "windows": [{"id": "0xa", "app": "kitty", "title": "zsh", "pid": 42,
               "x": 10, "y": 20, "w": 800, "h": 600, "workspace": "1",
               "floating": true, "fullscreen": false, "focus_rank": 0}],   // or null (= failure)
  "active": {"app": "kitty", "title": "zsh"},     // or null
  "cursor": [640, 480],                           // or null
  "foreground_fullscreen": false,                 // optional; else derived from windows
  "terminals": {                                  // optional fake terminal adapter "fake"
    "apps": ["kitty"],                            // windows whose app matches are terminals
    "known_unsupported": ["windowsterminal"],
    "windows": {"0xa": {"priority": 10,
                        "grid": {"cols": 80, "rows": 24, "cw": 9, "ch": 18, "ox": 0, "oy": 0,
                                 "font": "Cascadia Mono", "fontPx": 14},   // or "no-remote-control"
                        "lines": ["visible text, one string per row"]}}   // or null
  },
  "cases": [["scan"], ["geom", "0xa"], ["monitor"], ["cursor"]],   // parity test only
  "repeat": 3                                                      // extra random draws
}
```

When `terminals` is present it replaces `terminalAdapters()` / `knownUnsupportedTerminals()`
(agent C's real adapters), so scan logic is testable without a real terminal.
