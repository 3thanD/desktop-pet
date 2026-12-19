// See winapi.h. Plain Win32 + COM (UI Automation client). Read-only.
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include "winapi.h"

#include <windows.h>
#include <dwmapi.h>
#include <ole2.h>
#include <oleauto.h>
#include <uiautomation.h>

#include <algorithm>

namespace petwin {

namespace {

Rect fromRECT(const RECT &r)
{
    Rect o;
    o.l = r.left; o.t = r.top; o.r = r.right; o.b = r.bottom;
    return o;
}

// Minimal COM smart pointer (avoid depending on WRL/ATL so mingw can check this file).
template <typename T>
class Com {
public:
    Com() = default;
    ~Com() { reset(); }
    Com(const Com &) = delete;
    Com &operator=(const Com &) = delete;
    T **put() { reset(); return &p_; }
    T *get() const { return p_; }
    T *operator->() const { return p_; }
    explicit operator bool() const { return p_ != nullptr; }
    void reset() { if (p_) { p_->Release(); p_ = nullptr; } }
    void attach(T *p) { reset(); p_ = p; }
    T *detach() { T *p = p_; p_ = nullptr; return p; }
private:
    T *p_ = nullptr;
};

struct ComInit {
    bool uninit = false;
    ComInit()
    {
        const HRESULT hr = CoInitializeEx(nullptr, COINIT_MULTITHREADED);
        // RPC_E_CHANGED_MODE: the thread already has an apartment; that's fine.
        uninit = (hr == S_OK || hr == S_FALSE);
    }
    ~ComInit() { if (uninit) CoUninitialize(); }
};

std::wstring bstrToW(BSTR b)
{
    if (!b) return std::wstring();
    return std::wstring(b, SysStringLen(b));
}

// GetBoundingRectangles returns a SAFEARRAY of doubles: left, top, width, height, ...
std::vector<Rect> rectsFromSafeArray(SAFEARRAY *sa)
{
    std::vector<Rect> out;
    if (!sa) return out;
    LONG lo = 0, hi = -1;
    if (FAILED(SafeArrayGetLBound(sa, 1, &lo)) || FAILED(SafeArrayGetUBound(sa, 1, &hi)))
        return out;
    double *data = nullptr;
    if (FAILED(SafeArrayAccessData(sa, reinterpret_cast<void **>(&data))) || !data)
        return out;
    const LONG n = hi - lo + 1;
    for (LONG i = 0; i + 3 < n; i += 4) {
        Rect r;
        r.l = data[i];
        r.t = data[i + 1];
        r.r = data[i] + data[i + 2];
        r.b = data[i + 1] + data[i + 3];
        out.push_back(r);
    }
    SafeArrayUnaccessData(sa);
    return out;
}

std::vector<Rect> rangeRects(IUIAutomationTextRange *range)
{
    SAFEARRAY *sa = nullptr;
    std::vector<Rect> out;
    if (SUCCEEDED(range->GetBoundingRectangles(&sa)) && sa) {
        out = rectsFromSafeArray(sa);
        SafeArrayDestroy(sa);
    }
    return out;
}

double area(const RECT &r)
{
    return double(std::max<LONG>(0, r.right - r.left)) * double(std::max<LONG>(0, r.bottom - r.top));
}

} // namespace

WindowRects windowRects(std::uintptr_t hwndValue)
{
    WindowRects out;
    HWND hwnd = reinterpret_cast<HWND>(hwndValue);
    if (!hwnd || !IsWindow(hwnd))
        return out;
    RECT outer{};
    if (!GetWindowRect(hwnd, &outer))
        return out;
    out.outer = fromRECT(outer);
    RECT frame{};
    if (SUCCEEDED(DwmGetWindowAttribute(hwnd, DWMWA_EXTENDED_FRAME_BOUNDS, &frame, sizeof(frame))))
        out.frame = fromRECT(frame);
    else
        out.frame = out.outer;
    RECT client{};
    if (GetClientRect(hwnd, &client)) {
        POINT tl{client.left, client.top};
        POINT br{client.right, client.bottom};
        ClientToScreen(hwnd, &tl);
        ClientToScreen(hwnd, &br);
        out.client.l = tl.x; out.client.t = tl.y; out.client.r = br.x; out.client.b = br.y;
    } else {
        out.client = out.frame;
    }
    out.ok = true;
    return out;
}

std::wstring windowClassName(std::uintptr_t hwndValue)
{
    HWND hwnd = reinterpret_cast<HWND>(hwndValue);
    wchar_t buf[256];
    const int n = (hwnd && IsWindow(hwnd)) ? GetClassNameW(hwnd, buf, 256) : 0;
    return n > 0 ? std::wstring(buf, n) : std::wstring();
}

std::wstring processImagePath(unsigned long pid)
{
    std::wstring path;
    HANDLE h = OpenProcess(PROCESS_QUERY_LIMITED_INFORMATION, FALSE, pid);
    if (!h)
        return path;
    wchar_t buf[MAX_PATH * 2];
    DWORD len = DWORD(sizeof(buf) / sizeof(buf[0]));
    if (QueryFullProcessImageNameW(h, 0, buf, &len))
        path.assign(buf, len);
    CloseHandle(h);
    return path;
}

UiaSnapshot uiaSnapshot(std::uintptr_t hwndValue)
{
    UiaSnapshot snap;
    HWND hwnd = reinterpret_cast<HWND>(hwndValue);
    if (!hwnd || !IsWindow(hwnd)) {
        snap.error = "no-window";
        return snap;
    }
    ComInit com;
    Com<IUIAutomation> uia;
    if (FAILED(CoCreateInstance(__uuidof(CUIAutomation), nullptr, CLSCTX_INPROC_SERVER,
                                __uuidof(IUIAutomation), reinterpret_cast<void **>(uia.put())))
        || !uia) {
        snap.error = "no-uia";
        return snap;
    }
    // Short UIA timeouts so a hung terminal fails fast instead of blocking for ~20 s per call.
    {
        IUIAutomation2 *uia2 = nullptr;
        if (SUCCEEDED(uia->QueryInterface(__uuidof(IUIAutomation2), reinterpret_cast<void **>(&uia2))) && uia2) {
            uia2->put_ConnectionTimeout(1500);
            uia2->put_TransactionTimeout(1500);
            uia2->Release();
        }
    }
    Com<IUIAutomationElement> root;
    if (FAILED(uia->ElementFromHandle(hwnd, root.put())) || !root) {
        snap.error = "no-element";
        return snap;
    }

    // 1) conhost: the console window itself has the TextPattern.
    Com<IUIAutomationElement> target;
    Com<IUIAutomationTextPattern> pattern;
    {
        IUIAutomationTextPattern *tp = nullptr;
        if (SUCCEEDED(root->GetCurrentPatternAs(UIA_TextPatternId, __uuidof(IUIAutomationTextPattern),
                                                reinterpret_cast<void **>(&tp))) && tp) {
            pattern.attach(tp);
            root->AddRef();
            target.attach(root.get());
        }
    }

    // 2) Windows Terminal: search descendants for elements with a TextPattern and
    //    prefer a TermControl that has keyboard focus, then the largest one.
    if (!pattern) {
        VARIANT v;
        VariantInit(&v);
        v.vt = VT_BOOL;
        v.boolVal = VARIANT_TRUE;
        Com<IUIAutomationCondition> cond;
        if (FAILED(uia->CreatePropertyCondition(UIA_IsTextPatternAvailablePropertyId, v, cond.put())) || !cond) {
            snap.error = "no-condition";
            return snap;
        }
        Com<IUIAutomationElementArray> found;
        if (FAILED(root->FindAll(TreeScope_Descendants, cond.get(), found.put())) || !found) {
            snap.error = "no-text-pattern";
            return snap;
        }
        int n = 0;
        found->get_Length(&n);
        int best = -1;
        double bestScore = -1;
        for (int i = 0; i < n; ++i) {
            Com<IUIAutomationElement> el;
            if (FAILED(found->GetElement(i, el.put())) || !el)
                continue;
            BSTR cls = nullptr;
            el->get_CurrentClassName(&cls);
            const std::wstring c = bstrToW(cls);
            SysFreeString(cls);
            BOOL focus = FALSE;
            el->get_CurrentHasKeyboardFocus(&focus);
            BOOL offscreen = FALSE;
            el->get_CurrentIsOffscreen(&offscreen);
            RECT r{};
            el->get_CurrentBoundingRectangle(&r);
            if (offscreen || area(r) <= 0)
                continue;
            // Score: TermControl >> focused >> size.
            double score = area(r) / 1e9;
            if (focus) score += 1;
            if (c == L"TermControl") score += 2;
            if (score > bestScore) { bestScore = score; best = i; }
        }
        if (best < 0) {
            snap.error = "no-text-pattern";
            return snap;
        }
        found->GetElement(best, target.put());
        IUIAutomationTextPattern *tp = nullptr;
        if (!target || FAILED(target->GetCurrentPatternAs(UIA_TextPatternId, __uuidof(IUIAutomationTextPattern),
                                                          reinterpret_cast<void **>(&tp))) || !tp) {
            snap.error = "no-text-pattern";
            return snap;
        }
        pattern.attach(tp);
    }

    {
        BSTR cls = nullptr;
        target->get_CurrentClassName(&cls);
        snap.className = bstrToW(cls);
        SysFreeString(cls);
        RECT r{};
        target->get_CurrentBoundingRectangle(&r);
        snap.element = fromRECT(r);
    }

    Com<IUIAutomationTextRangeArray> ranges;
    if (FAILED(pattern->GetVisibleRanges(ranges.put())) || !ranges) {
        snap.error = "no-visible-range";
        return snap;
    }
    int nr = 0;
    ranges->get_Length(&nr);
    if (nr < 1) {
        snap.error = "no-visible-range";
        return snap;
    }
    Com<IUIAutomationTextRange> range;
    if (FAILED(ranges->GetElement(0, range.put())) || !range) {
        snap.error = "no-visible-range";
        return snap;
    }
    // Older conhost builds returned one range per line (microsoft/terminal#4507):
    // stretch the first range to the end of the last one.
    if (nr > 1) {
        Com<IUIAutomationTextRange> last;
        if (SUCCEEDED(ranges->GetElement(nr - 1, last.put())) && last)
            range->MoveEndpointByRange(TextPatternRangeEndpoint_End, last.get(), TextPatternRangeEndpoint_End);
    }

    BSTR text = nullptr;
    if (FAILED(range->GetText(-1, &text))) {
        snap.error = "no-text";
        return snap;
    }
    snap.text = bstrToW(text);
    SysFreeString(text);
    snap.lines = rangeRects(range.get());

    // Exact cell geometry: the first character of the visible range.
    Com<IUIAutomationTextRange> cell;
    if (SUCCEEDED(range->Clone(cell.put())) && cell) {
        cell->MoveEndpointByRange(TextPatternRangeEndpoint_End, cell.get(), TextPatternRangeEndpoint_Start);
        if (SUCCEEDED(cell->ExpandToEnclosingUnit(TextUnit_Character))) {
            const std::vector<Rect> cr = rangeRects(cell.get());
            if (!cr.empty() && cr[0].w() > 0 && cr[0].h() > 0) {
                snap.cell = cr[0];
                snap.haveCell = true;
            }
        }
    }
    snap.ok = true;
    return snap;
}

} // namespace petwin
