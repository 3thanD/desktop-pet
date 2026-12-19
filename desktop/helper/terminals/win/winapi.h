// Plain Win32 / COM helpers for the terminal adapters (no Qt, so this file can be
// syntax-checked with mingw on Linux). Only compiled on Windows.
// Everything here is READ-ONLY: it never sends input to, focuses, moves or resizes
// any window.
#pragma once
#include <cstdint>
#include <string>
#include <vector>

namespace petwin {

struct Rect {             // physical (device) pixels, screen coordinates
    double l = 0, t = 0, r = 0, b = 0;
    double w() const { return r - l; }
    double h() const { return b - t; }
};

struct WindowRects {
    bool ok = false;
    Rect outer;           // GetWindowRect (includes invisible resize borders on Win10/11)
    Rect frame;           // DWMWA_EXTENDED_FRAME_BOUNDS (visible frame); == outer if DWM fails
    Rect client;          // client area in screen coordinates
};

// hwnd is the numeric value of the HWND (Window::id is "0x..." hex).
WindowRects windowRects(std::uintptr_t hwnd);

// Window class name, e.g. "CASCADIA_HOSTING_WINDOW_CLASS" (Windows Terminal) or
// "ConsoleWindowClass" (conhost). "" on failure.
std::wstring windowClassName(std::uintptr_t hwnd);

// Full path of a process's executable ("" on failure).
std::wstring processImagePath(unsigned long pid);

// Snapshot of a terminal's visible text via UI Automation TextPattern.
struct UiaSnapshot {
    bool ok = false;
    std::string error;          // "no-uia", "no-text-pattern", "no-visible-range", ...
    std::wstring text;          // visible range text, rows separated by \r\n or \n
    std::vector<Rect> lines;    // GetBoundingRectangles of the visible range (one per line)
    bool haveCell = false;
    Rect cell;                  // bounding rect of the first character cell of the visible range
    Rect element;               // bounding rect of the element that owns the TextPattern
    std::wstring className;     // e.g. "TermControl", "ConsoleWindowClass"
};

// Finds the text-pattern element inside the top-level window `hwnd` (the window itself
// for conhost, the focused/largest TermControl for Windows Terminal) and reads it.
UiaSnapshot uiaSnapshot(std::uintptr_t hwnd);

} // namespace petwin
