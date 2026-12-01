// WebView2-backed settings panel.
//
// The four groups that used to live in the tray menu (battery history, charge alert, polling and
// display style) plus position and device options are rendered as a small HTML page in a borderless
// WebView2 window. The page is embedded in the exe as RCDATA, so there is no file to ship next to it.
//
// The native side owns the data: main.cpp fills a SettingsData snapshot and supplies callbacks, and
// this file turns every change the page reports into exactly one callback. Nothing here reaches into
// main's globals.
//
// WebView2 needs its loader DLL. It is only ~190 KB and has no CRT dependency, so it is embedded as a
// resource too and unpacked to %LOCALAPPDATA%\BatteryHub on first use; the app still ships as one exe.
#include "settings_panel.h"

#include <windows.h>

#include <algorithm>
#include <dwmapi.h>
#include <objbase.h>

#include <algorithm>
#include <atomic>
#include <cstdio>
#include <cstdlib>
#include <functional>
#include <map>
#include <string>
#include <vector>

#include "WebView2.h"
#include "alert_rules.h"
#include "i18n.h"

namespace {


constexpr wchar_t kClassName[] = L"BatteryHubSettings";
// Only one settings window at a time: a second tray-menu command raises the open one instead of
// stacking another modal loop on top of it.
HWND g_openPanel = nullptr;
constexpr int kDesignW = 1000, kDesignH = 700;
constexpr UINT_PTR kLoadingTimer = 1;   // dot animation while the page loads
constexpr UINT_PTR kWatchdogTimer = 2;  // never sit on "Loading..." for longer than this

// ---- tiny COM helpers -------------------------------------------------------------------------

template <class T>
class Com {
public:
    Com() = default;
    ~Com() { reset(); }
    Com(const Com&) = delete;
    Com& operator=(const Com&) = delete;
    T* operator->() const { return p_; }
    T* get() const { return p_; }
    T** put() { reset(); return &p_; }
    void reset() { if (p_) { p_->Release(); p_ = nullptr; } }
    explicit operator bool() const { return p_ != nullptr; }

private:
    T* p_ = nullptr;
};

#define IMPL_UNKNOWN(Iface, IID_NAME)                                                       \
    HRESULT STDMETHODCALLTYPE QueryInterface(REFIID riid, void** ppv) override {             \
        if (!ppv) return E_POINTER;                                                          \
        if (riid == IID_IUnknown || riid == IID_NAME) {                                      \
            *ppv = static_cast<Iface*>(this);                                                \
            AddRef();                                                                        \
            return S_OK;                                                                     \
        }                                                                                    \
        *ppv = nullptr;                                                                      \
        return E_NOINTERFACE;                                                                \
    }                                                                                        \
    ULONG STDMETHODCALLTYPE AddRef() override { return ++refs_; }                            \
    ULONG STDMETHODCALLTYPE Release() override {                                             \
        ULONG n = --refs_;                                                                   \
        if (!n) delete this;                                                                 \
        return n;                                                                            \
    }

class EnvHandler : public ICoreWebView2CreateCoreWebView2EnvironmentCompletedHandler {
public:
    using Fn = std::function<void(HRESULT, ICoreWebView2Environment*)>;
    explicit EnvHandler(Fn fn) : fn_(std::move(fn)) {}
    virtual ~EnvHandler() = default;
    IMPL_UNKNOWN(ICoreWebView2CreateCoreWebView2EnvironmentCompletedHandler,
                 IID_ICoreWebView2CreateCoreWebView2EnvironmentCompletedHandler)
    HRESULT STDMETHODCALLTYPE Invoke(HRESULT hr, ICoreWebView2Environment* env) override {
        if (fn_) fn_(hr, env);
        return S_OK;
    }

private:
    std::atomic<ULONG> refs_{1};
    Fn fn_;
};

class ControllerHandler : public ICoreWebView2CreateCoreWebView2ControllerCompletedHandler {
public:
    using Fn = std::function<void(HRESULT, ICoreWebView2Controller*)>;
    explicit ControllerHandler(Fn fn) : fn_(std::move(fn)) {}
    virtual ~ControllerHandler() = default;
    IMPL_UNKNOWN(ICoreWebView2CreateCoreWebView2ControllerCompletedHandler,
                 IID_ICoreWebView2CreateCoreWebView2ControllerCompletedHandler)
    HRESULT STDMETHODCALLTYPE Invoke(HRESULT hr, ICoreWebView2Controller* c) override {
        if (fn_) fn_(hr, c);
        return S_OK;
    }

private:
    std::atomic<ULONG> refs_{1};
    Fn fn_;
};

class NavHandler : public ICoreWebView2NavigationCompletedEventHandler {
public:
    using Fn = std::function<void(ICoreWebView2NavigationCompletedEventArgs*)>;
    explicit NavHandler(Fn fn) : fn_(std::move(fn)) {}
    virtual ~NavHandler() = default;
    IMPL_UNKNOWN(ICoreWebView2NavigationCompletedEventHandler, IID_ICoreWebView2NavigationCompletedEventHandler)
    HRESULT STDMETHODCALLTYPE Invoke(ICoreWebView2*, ICoreWebView2NavigationCompletedEventArgs* args) override {
        if (fn_) fn_(args);
        return S_OK;
    }

private:
    std::atomic<ULONG> refs_{1};
    Fn fn_;
};

class MessageHandler : public ICoreWebView2WebMessageReceivedEventHandler {
public:
    using Fn = std::function<void(ICoreWebView2WebMessageReceivedEventArgs*)>;
    explicit MessageHandler(Fn fn) : fn_(std::move(fn)) {}
    virtual ~MessageHandler() = default;
    IMPL_UNKNOWN(ICoreWebView2WebMessageReceivedEventHandler, IID_ICoreWebView2WebMessageReceivedEventHandler)
    HRESULT STDMETHODCALLTYPE Invoke(ICoreWebView2*, ICoreWebView2WebMessageReceivedEventArgs* args) override {
        if (fn_) fn_(args);
        return S_OK;
    }

private:
    std::atomic<ULONG> refs_{1};
    Fn fn_;
};

#undef IMPL_UNKNOWN

// ---- small helpers ----------------------------------------------------------------------------

std::wstring LocalAppDataFolder() {
    wchar_t buf[MAX_PATH]{};
    DWORD n = GetEnvironmentVariableW(L"LOCALAPPDATA", buf, MAX_PATH);
    return n && n < MAX_PATH ? std::wstring(buf, n) : std::wstring();
}

std::wstring AppDataDir() {
    std::wstring base = LocalAppDataFolder();
    if (base.empty()) return L".";
    std::wstring dir = base + L"\\BatteryHub";
    CreateDirectoryW(dir.c_str(), nullptr);
    return dir;
}

bool AppsLightTheme() {
    DWORD v = 1, sz = sizeof(v);
    RegGetValueW(HKEY_CURRENT_USER, L"Software\\Microsoft\\Windows\\CurrentVersion\\Themes\\Personalize",
                 L"AppsUseLightTheme", RRF_RT_REG_DWORD, nullptr, &v, &sz);
    return v != 0;
}

// Writes an RCDATA blob to `path` once; returns false when the resource is missing or unwritable.
bool ExtractResourceOnce(HMODULE mod, LPCWSTR name, const std::wstring& path) {
    WIN32_FILE_ATTRIBUTE_DATA fad{};
    if (GetFileAttributesExW(path.c_str(), GetFileExInfoStandard, &fad) && fad.nFileSizeHigh == 0 &&
        fad.nFileSizeLow > 0)
        return true;
    HRSRC res = FindResourceW(mod, name, RT_RCDATA);
    if (!res) return false;
    const DWORD size = SizeofResource(mod, res);
    HGLOBAL glob = LoadResource(mod, res);
    if (!glob || !size) return false;
    const void* data = LockResource(glob);
    if (!data) return false;
    HANDLE f = CreateFileW(path.c_str(), GENERIC_WRITE, 0, nullptr, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, nullptr);
    if (f == INVALID_HANDLE_VALUE) return false;
    DWORD written = 0;
    const bool ok = WriteFile(f, data, size, &written, nullptr) && written == size;
    CloseHandle(f);
    if (!ok) DeleteFileW(path.c_str());
    return ok;
}

std::wstring LoadHtmlResource() {
    HRSRC res = FindResourceW(GetModuleHandleW(nullptr), L"SETTINGS_HTML", RT_RCDATA);
    if (!res) return {};
    const DWORD size = SizeofResource(GetModuleHandleW(nullptr), res);
    HGLOBAL glob = LoadResource(GetModuleHandleW(nullptr), res);
    if (!glob || !size) return {};
    const char* utf8 = static_cast<const char*>(LockResource(glob));
    if (!utf8) return {};
    int wide = MultiByteToWideChar(CP_UTF8, 0, utf8, (int)size, nullptr, 0);
    if (wide <= 0) return {};
    std::wstring out((size_t)wide, L'\0');
    MultiByteToWideChar(CP_UTF8, 0, utf8, (int)size, out.data(), wide);
    return out;
}

std::wstring JsonEscape(const std::wstring& in) {
    std::wstring out;
    out.reserve(in.size() + 8);
    for (wchar_t c : in) {
        switch (c) {
            case L'"': out += L"\\\""; break;
            case L'\\': out += L"\\\\"; break;
            case L'\n': out += L"\\n"; break;
            case L'\r': out += L"\\r"; break;
            case L'\t': out += L"\\t"; break;
            default:
                if (c < 0x20 || c == L'<' || c == L'>' || c == L'&') {
                    wchar_t buf[8];
                    swprintf_s(buf, L"\\u%04x", (unsigned)c);
                    out += buf;
                } else {
                    out += c;
                }
        }
    }
    return out;
}

std::wstring FmtNum(float v) {
    wchar_t buf[32];
    swprintf_s(buf, L"%.1f", v);
    std::wstring out(buf);
    if (out.size() > 2 && out.compare(out.size() - 2, 2, L".0") == 0) out.resize(out.size() - 2);
    return out;
}

std::wstring PollLabel(int s) {
    if (s < 60) return TF(L"{seconds} s", { { L"seconds", std::to_wstring(s) } });
    return TF(L"{minutes} min", { { L"minutes", std::to_wstring(s / 60) } });
}

int CALLBACK CollectFont(const LOGFONTW* lf, const TEXTMETRICW*, DWORD, LPARAM lp) {
    // '@' faces are the vertical variants of a CJK family and cannot be used for the strip.
    if (!lf->lfFaceName[0] || lf->lfFaceName[0] == L'@') return TRUE;
    auto* out = reinterpret_cast<std::vector<std::wstring>*>(lp);
    for (const auto& f : *out)
        if (!_wcsicmp(f.c_str(), lf->lfFaceName)) return TRUE;
    out->push_back(lf->lfFaceName);
    return TRUE;
}

// The installed families do not change while the app runs, so the enumeration (which walks every
// face on the system) runs once instead of on each open of the window.
const std::vector<std::wstring>& InstalledFonts() {
    static const std::vector<std::wstring> cached = [] {
        std::vector<std::wstring> out;
        HDC dc = GetDC(nullptr);
        if (dc) {
            LOGFONTW lf{};
            lf.lfCharSet = DEFAULT_CHARSET;
            EnumFontFamiliesExW(dc, &lf, CollectFont, reinterpret_cast<LPARAM>(&out), 0);
            ReleaseDC(nullptr, dc);
        }
        std::sort(out.begin(), out.end());
        out.erase(std::unique(out.begin(), out.end()), out.end());
        return out;
    }();
    return cached;
}

// The page owns its copywriting (locales/zh-CN.json); only runtime data and translated select
// labels cross the boundary here. That keeps the JSON payload small and makes the i18n source of
// truth unambiguous: JSON for the window, lang/*.txt for the native menu and tooltips.
std::wstring SelectListJson(const std::vector<SelectItem>& items) {
    std::wstring out = L"[";
    for (size_t i = 0; i < items.size(); ++i) {
        if (i) out += L",";
        out += L"{\"value\":\"" + JsonEscape(items[i].value) + L"\",\"label\":\"" +
               JsonEscape(items[i].label) + L"\"}";
    }
    return out + L"]";
}

std::wstring SelectIntListJson(const std::vector<int>& values, const std::function<std::wstring(int)>& label) {
    std::wstring out = L"[";
    for (size_t i = 0; i < values.size(); ++i) {
        if (i) out += L",";
        out += L"{\"value\":\"" + std::to_wstring(values[i]) + L"\",\"label\":\"" +
               JsonEscape(label(values[i])) + L"\"}";
    }
    return out + L"]";
}

std::wstring DeviceKindJson(int kind) {
    static const wchar_t* names[] = { L"mouse", L"headset", L"keyboard", L"gamepad", L"other" };
    const size_t index = kind >= 0 && kind < 5 ? static_cast<size_t>(kind) : 4;
    return std::wstring(L"\"") + names[index] + L"\"";
}

std::wstring DeviceListJson(const std::vector<DeviceView>& devices) {
    std::wstring out = L"[";
    for (size_t i = 0; i < devices.size(); ++i) {
        const DeviceView& d = devices[i];
        if (i) out += L",";
        out += L"{\"key\":\"" + JsonEscape(d.key) + L"\",\"name\":\"" + JsonEscape(d.name) +
               L"\",\"displayName\":\"" + JsonEscape(d.displayName) + L"\",\"via\":\"" + JsonEscape(d.via) +
               L"\",\"percent\":" + std::to_wstring(d.percent) + L",\"kind\":" + DeviceKindJson(d.kind) +
               L",\"alert\":" + std::to_wstring(d.alert) + L",\"charging\":" +
               (d.charging ? L"true" : L"false") + L",\"connected\":" +
               (d.connected ? L"true" : L"false") + L",\"asleep\":" + (d.asleep ? L"true" : L"false") +
               L",\"hidden\":" + (d.hidden ? L"true" : L"false") + L",\"canLeft\":" +
               (d.canLeft ? L"true" : L"false") + L",\"canRight\":" + (d.canRight ? L"true" : L"false") + L"}";
    }
    return out + L"]";
}

// Minimal flat-object JSON reader for host-bound messages from the page. Values are strings,
// numbers or booleans; nesting is not needed by the protocol and the standard library has no JSON.
std::wstring JsonStringToken(const std::wstring& text, size_t& at) {
    std::wstring out;
    if (at >= text.size() || text[at] != L'"') return out;
    ++at;
    while (at < text.size()) {
        const wchar_t c = text[at++];
        if (c == L'"') break;
        if (c != L'\\') {
            out += c;
            continue;
        }
        if (at >= text.size()) break;
        const wchar_t esc = text[at++];
        switch (esc) {
            case L'"': out += L'"'; break;
            case L'\\': out += L'\\'; break;
            case L'/': out += L'/'; break;
            case L'n': out += L'\n'; break;
            case L'r': out += L'\r'; break;
            case L't': out += L'\t'; break;
            case L'b': out += L'\b'; break;
            case L'f': out += L'\f'; break;
            case L'u': {
                if (at + 4 > text.size()) break;
                unsigned code = 0;
                for (int i = 0; i < 4; ++i) {
                    const wchar_t h = text[at++];
                    code <<= 4;
                    code += (h >= L'0' && h <= L'9') ? (unsigned)(h - L'0')
                            : (h >= L'a' && h <= L'f') ? (unsigned)(h - L'a' + 10)
                            : (h >= L'A' && h <= L'F') ? (unsigned)(h - L'A' + 10) : 0;
                }
                out += static_cast<wchar_t>(code);
                break;
            }
            default: out += esc; break;
        }
    }
    return out;
}

std::map<std::wstring, std::wstring> ParseFlatJson(const std::wstring& text) {
    std::map<std::wstring, std::wstring> out;
    size_t at = 0;
    auto skip = [&] {
        while (at < text.size() && (text[at] == L' ' || text[at] == L'\t' || text[at] == L'\n' ||
                                    text[at] == L'\r')) ++at;
    };
    skip();
    if (at >= text.size() || text[at++] != L'{') return out;
    for (;;) {
        skip();
        if (at >= text.size() || text[at] == L'}') break;
        const std::wstring key = JsonStringToken(text, at);
        skip();
        if (at >= text.size() || text[at++] != L':') break;
        skip();
        if (at < text.size() && text[at] == L'"') {
            out[key] = JsonStringToken(text, at);
        } else {
            const size_t start = at;
            while (at < text.size() && text[at] != L',' && text[at] != L'}') ++at;
            std::wstring value = text.substr(start, at - start);
            value.erase(std::remove_if(value.begin(), value.end(),
                                       [](wchar_t c) { return c == L' ' || c == L'\t' || c == L'\n' || c == L'\r'; }),
                        value.end());
            out[key] = value;
        }
        skip();
        if (at < text.size() && text[at] == L',') ++at;
    }
    return out;
}

// The saved theme mode wins over the Windows setting; "system" still follows Windows.
bool EffectiveLight(const ThemeView& theme) {
    if (theme.mode == 0) return true;
    if (theme.mode == 1) return false;
    return AppsLightTheme();
}

std::wstring BuildBootJson(const SettingsData& d) {
    std::wstring j = L"{\"schema\":2,\"light\":";
    j += EffectiveLight(d.theme) ? L"true" : L"false";
    j += L",\"rtl\":";
    j += d.app.rtl ? L"true" : L"false";
    j += L",\"locale\":\"" + JsonEscape(d.app.locale) + L"\",\"settings\":{";

    auto b = [&](const wchar_t* k, bool val) {
        j += std::wstring(L"\"") + k + L"\":" + (val ? L"true" : L"false") + L",";
    };
    b(L"recordHistory", d.recordHistory);
    b(L"wantWidget", d.wantWidget);
    b(L"trayWhenEmpty", d.trayWhenEmpty);
    b(L"stacked", d.stacked);
    b(L"widgetBackground", d.widgetBackground);
    b(L"ringStyle", d.ringStyle);
    b(L"showPercentSign", d.showPercentSign);
    b(L"brandColors", d.brandColors);
    b(L"connectionIcons", d.connectionIcons);
    b(L"deviceDivider", d.deviceDivider);
    b(L"showTooltip", d.showTooltip);
    b(L"beforeApps", d.beforeApps);
    b(L"makeRoom", d.makeRoom);
    b(L"hideLastKnown", d.hideLastKnown);
    b(L"showInactive", d.showInactive);
    b(L"dimInactive", d.dimInactive);
    b(L"autostart", d.app.autostart);
    b(L"autoUpdate", d.app.autoUpdate);
    j += L"\"chargeLimit\":" + std::to_wstring(d.chargeLimit) + L",";
    j += L"\"pollSeconds\":" + std::to_wstring(d.pollSeconds) + L",";
    j += L"\"taskbarOffset\":" + std::to_wstring(d.taskbarOffset) + L",";
    j += L"\"verticalPlace\":" + std::to_wstring(d.verticalPlace) + L",";
    j += L"\"monitorChoice\":" + std::to_wstring(d.monitorChoice) + L",";
    j += L"\"tsFace\":\"" + JsonEscape(d.textStyle.face) + L"\",";
    j += L"\"tsSize\":" + std::to_wstring(d.textStyle.size) + L",";
    j += L"\"tsWeight\":" + std::to_wstring(d.textStyle.weight) + L",";
    j += L"\"tsIconSize\":" + std::to_wstring(d.textStyle.iconSize) + L",";
    j += L"\"tsIconGap\":" + FmtNum(d.textStyle.iconGap) + L",";
    j += L"\"tsItemGap\":" + FmtNum(d.textStyle.itemGap) + L",";
    j += L"\"tsDividerGap\":" + FmtNum(d.textStyle.dividerGap) + L",";
    j += L"\"tsLetterSpacing\":" + FmtNum(d.textStyle.letterSpacing) + L",";
    j += L"\"language\":\"" + JsonEscape(d.app.locale.empty() ? L"auto" : d.app.locale) + L"\",\"lowThreshold\":15";

    j += L"},\"theme\":{\"accent\":\"" + JsonEscape(d.theme.accent) + L"\",\"spacing\":" +
         FmtNum(static_cast<float>(d.theme.spacing) / 100.0f) + L",\"fontSize\":" +
         std::to_wstring(d.theme.fontSize) + L",\"zoom\":" + std::to_wstring(d.theme.zoom) +
         L",\"mode\":\"";
    j += d.theme.mode == 0 ? L"light" : (d.theme.mode == 1 ? L"dark" : L"system");
    j += L"\"},\"devices\":" + DeviceListJson(d.devices);

    j += L",\"lists\":{";
    std::vector<int> limits{0};
    for (int limit : d.chargeLimits) limits.push_back(limit);
    j += L"\"chargeLimits\":" +
         SelectIntListJson(limits, [](int v) { return v == 0 ? std::wstring(T(L"Off")) : std::to_wstring(v) + L"%"; });
    j += L",\"pollIntervals\":" + SelectIntListJson(d.pollSecondsList, PollLabel);
    j += L",\"offsets\":" + SelectIntListJson(d.offsetList, [](int v) { return std::to_wstring(v) + L" px"; });
    std::vector<SelectItem> vertical;
    static const wchar_t* const kVerticalLabels[] = {
        L"Automatic", L"Top of the taskbar", L"Above the notification area", L"Bottom of the taskbar",
    };
    for (int i = 0; i < 4; ++i) vertical.push_back({ std::to_wstring(i), T(kVerticalLabels[i]) });
    j += L",\"verticalPlaces\":" + SelectListJson(vertical);
    std::vector<SelectItem> monitors{ { L"0", T(L"All monitors") }, { L"1", T(L"Main monitor only") } };
    for (const auto& monitor : d.monitors) monitors.push_back(monitor);
    j += L",\"monitors\":" + SelectListJson(monitors);
    // The "auto" entry is owned by the web layer; native only supplies concrete locales.
    j += L",\"languages\":" + SelectListJson(d.languages);
    std::vector<SelectItem> alerts;
    for (int level : alerts::kThresholds) alerts.push_back({ std::to_wstring(level), std::to_wstring(level) + L"%" });
    j += L",\"alerts\":" + SelectListJson(alerts);
    std::vector<SelectItem> fonts{ { L"", T(L"Default") } };
    for (const auto& font : InstalledFonts()) fonts.push_back({ font, font });
    j += L",\"fonts\":" + SelectListJson(fonts);
    std::vector<SelectItem> weights;
    for (int weight : { 100, 200, 300, 400, 500, 600, 700, 800, 900 })
        weights.push_back({ std::to_wstring(weight), std::to_wstring(weight) });
    j += L",\"weights\":" + SelectListJson(weights);
    j += L"},\"app\":{\"version\":\"" + JsonEscape(d.app.version) + L"\",\"updateLabel\":\"" +
         JsonEscape(d.app.updateLabel) + L"\",\"updateBusy\":" +
         (d.app.updateBusy ? L"true" : L"false") + L"}}";
    return j;
}

struct Context {
    const SettingsCallbacks* cb = nullptr;
    widget::TextStyle style;
    std::wstring bootJson;
    std::wstring html;
    bool light = false;
    int themeMode = 2;  // 0 light, 1 dark, 2 follow system
    bool closed = false;
    bool webviewReady = false;
    bool loading = true;   // native "Loading..." until the page has painted
    int dots = 0;          // animation step for that text
    int attempts = 0;      // controller creations tried in this window (see the retry below)
    EventRegistrationToken messageToken{};
    Com<ICoreWebView2Environment> env;  // one per window: a released controller cannot be replaced
    Com<ICoreWebView2Controller> controller;
    Com<ICoreWebView2> webview;
};

Context* Ctx(HWND hwnd) {
    return reinterpret_cast<Context*>(GetWindowLongPtrW(hwnd, GWLP_USERDATA));
}

COLORREF WindowBackground(bool light) { return light ? RGB(0xf3, 0xf3, 0xf3) : RGB(0x20, 0x20, 0x20); }

void ResizeWebView(HWND hwnd, Context* ctx) {
    if (!ctx || !ctx->controller) return;
    RECT rc{};
    GetClientRect(hwnd, &rc);
    ctx->controller->put_Bounds(rc);
    UINT dpi = GetDpiForWindow(hwnd);
    Com<ICoreWebView2Controller3> c3;
    if (dpi && SUCCEEDED(ctx->controller->QueryInterface(IID_ICoreWebView2Controller3,
                                                         reinterpret_cast<void**>(c3.put()))))
        c3->put_RasterizationScale(dpi / 96.0);
}

// The text style page reports one field at a time; keep the running style and apply it live.
void ApplyTextChange(Context* ctx, const std::wstring& k, const std::wstring& value) {
    if (!ctx) return;
    widget::TextStyle& st = ctx->style;
    if (k == L"tsFace") st.face = value;
    else if (k == L"tsSize") st.size = _wtoi(value.c_str());
    else if (k == L"tsWeight") st.weight = _wtoi(value.c_str());
    else if (k == L"tsIconSize") st.iconSize = _wtoi(value.c_str());
    else if (k == L"tsIconGap") st.iconGap = static_cast<float>(_wtof(value.c_str()));
    else if (k == L"tsItemGap") st.itemGap = static_cast<float>(_wtof(value.c_str()));
    else if (k == L"tsDividerGap") st.dividerGap = static_cast<float>(_wtof(value.c_str()));
    else if (k == L"tsLetterSpacing") st.letterSpacing = static_cast<float>(_wtof(value.c_str()));
    else return;
    if (ctx->cb && ctx->cb->textStyle) ctx->cb->textStyle(st);
}

// Applies the page reported change to the callback set.
void ApplyChange(Context* ctx, const wchar_t* key, const std::wstring& value) {
    if (!ctx || !ctx->cb) return;
    const bool on = value == L"1" || value == L"true";
    const int n = _wtoi(value.c_str());
    const SettingsCallbacks& cb = *ctx->cb;
    const std::wstring k = key;
    if (k.rfind(L"ts", 0) == 0) {
        ApplyTextChange(ctx, k, value);
        return;
    }
    if (k == L"recordHistory" && cb.recordHistory) cb.recordHistory(on);
    else if (k == L"chargeLimit" && cb.chargeLimit) cb.chargeLimit(n);
    else if (k == L"pollSeconds" && cb.pollSeconds) cb.pollSeconds(n);
    else if (k == L"wantWidget" && cb.wantWidget) cb.wantWidget(on);
    else if (k == L"trayWhenEmpty" && cb.trayWhenEmpty) cb.trayWhenEmpty(on);
    else if (k == L"stacked" && cb.stacked) cb.stacked(on);
    else if (k == L"widgetBackground" && cb.widgetBackground) cb.widgetBackground(on);
    else if (k == L"ringStyle" && cb.ringStyle) cb.ringStyle(on);
    else if (k == L"showPercentSign" && cb.showPercentSign) cb.showPercentSign(on);
    else if (k == L"brandColors" && cb.brandColors) cb.brandColors(on);
    else if (k == L"connectionIcons" && cb.connectionIcons) cb.connectionIcons(on);
    else if (k == L"deviceDivider" && cb.deviceDivider) cb.deviceDivider(on);
    else if (k == L"showTooltip" && cb.showTooltip) cb.showTooltip(on);
    else if (k == L"beforeApps" && cb.beforeApps) cb.beforeApps(on);
    else if (k == L"makeRoom" && cb.makeRoom) cb.makeRoom(on);
    else if (k == L"taskbarOffset" && cb.taskbarOffset) cb.taskbarOffset(n);
    else if (k == L"verticalPlace" && cb.verticalPlace) cb.verticalPlace(n);
    else if (k == L"monitorChoice" && cb.monitorChoice) cb.monitorChoice(n);
    else if (k == L"hideLastKnown" && cb.hideLastKnown) cb.hideLastKnown(on);
    else if (k == L"showInactive" && cb.showInactive) cb.showInactive(on);
    else if (k == L"dimInactive" && cb.dimInactive) cb.dimInactive(on);
    else if (k == L"language" && cb.language) cb.language(value);
    else if (k == L"autostart" && cb.autostart) cb.autostart(on);
    else if (k == L"autoUpdate" && cb.autoUpdate) cb.autoUpdate(on);
    else if (k == L"themeAccent" && cb.themeAccent) cb.themeAccent(value);
    else if (k == L"themeSpacing" && cb.themeSpacing) cb.themeSpacing(n);
    else if (k == L"themeFontSize" && cb.themeFontSize) cb.themeFontSize(n);
    else if (k == L"themeZoom" && cb.themeZoom) cb.themeZoom(n);
    else if (k == L"themeMode" && cb.themeMode) {
        cb.themeMode(n);
        if (ctx) {
            ctx->themeMode = n;
            ctx->light = n == 0 ? true : (n == 1 ? false : AppsLightTheme());
        }
    }
}

void ApplyWindowFrame(HWND hwnd, bool light);
void SavePanelRect(HWND hwnd);
void PushSettingsPanelSystemLight(HWND hwnd, bool light);

// WS_THICKFRAME is not used: its standard frame is what shows up white in dark mode. The web
// layer exposes edge strips instead, and we size the popup ourselves with mouse capture.
namespace {
constexpr int kEdgeLeft = 1, kEdgeRight = 2, kEdgeTop = 4, kEdgeBottom = 8;
struct ResizeDrag {
    bool active = false;
    int edges = 0;
    POINT start{};
    RECT rect{};
    RECT applied{};
    bool hasApplied = false;
    ULONGLONG lastTick = 0;
} g_resize;

int ResizeEdges(const std::wstring& edge) {
    if (edge == L"left") return kEdgeLeft;
    if (edge == L"right") return kEdgeRight;
    if (edge == L"top") return kEdgeTop;
    if (edge == L"bottom") return kEdgeBottom;
    if (edge == L"top-left") return kEdgeTop | kEdgeLeft;
    if (edge == L"top-right") return kEdgeTop | kEdgeRight;
    if (edge == L"bottom-left") return kEdgeBottom | kEdgeLeft;
    if (edge == L"bottom-right") return kEdgeBottom | kEdgeRight;
    return 0;
}

void BeginResize(HWND hwnd, const std::wstring& edge) {
    const int edges = ResizeEdges(edge);
    if (!edges || !GetWindowRect(hwnd, &g_resize.rect)) return;
    GetCursorPos(&g_resize.start);
    g_resize.edges = edges;
    g_resize.active = true;
    g_resize.hasApplied = false;
    g_resize.lastTick = 0;
    SetCapture(hwnd);
}

void UpdateResize(HWND hwnd, bool force = false) {
    if (!g_resize.active) return;
    const ULONGLONG tick = GetTickCount64();
    if (!force && tick - g_resize.lastTick < 30) return;  // ~33 fps, WebView resize is expensive
    POINT now{};
    GetCursorPos(&now);
    int dx = now.x - g_resize.start.x;
    int dy = now.y - g_resize.start.y;
    RECT r = g_resize.rect;
    if (g_resize.edges & kEdgeLeft) r.left += dx;
    if (g_resize.edges & kEdgeRight) r.right += dx;
    if (g_resize.edges & kEdgeTop) r.top += dy;
    if (g_resize.edges & kEdgeBottom) r.bottom += dy;
    const UINT dpi = GetDpiForWindow(hwnd);
    const int scale = dpi ? static_cast<int>(dpi) : 96;
    const int minW = MulDiv(560, scale, 96), minH = MulDiv(420, scale, 96);
    if (r.right - r.left < minW) {
        if (g_resize.edges & kEdgeLeft) r.left = r.right - minW;
        else r.right = r.left + minW;
    }
    if (r.bottom - r.top < minH) {
        if (g_resize.edges & kEdgeTop) r.top = r.bottom - minH;
        else r.bottom = r.top + minH;
    }
    if (g_resize.hasApplied && EqualRect(&g_resize.applied, &r)) return;
    g_resize.applied = r;
    g_resize.hasApplied = true;
    g_resize.lastTick = tick;
    SetWindowPos(hwnd, nullptr, r.left, r.top, r.right - r.left, r.bottom - r.top,
                 SWP_NOZORDER | SWP_NOACTIVATE);
}

void EndResize(HWND hwnd) {
    if (!g_resize.active) return;
    UpdateResize(hwnd, true);  // never drop the last movement to the throttle
    g_resize.active = false;
    g_resize.edges = 0;
    ReleaseCapture();
}
}  // namespace

void RunCommand(HWND hwnd, Context* ctx, const std::wstring& name) {
    if (name == L"close") {
        PostMessageW(hwnd, WM_CLOSE, 0, 0);
    } else if (name == L"drag") {
        ReleaseCapture();
        SendMessageW(hwnd, WM_NCLBUTTONDOWN, HTCAPTION, 0);
    } else if (name.rfind(L"resize-", 0) == 0) {
        BeginResize(hwnd, name.substr(7));
    } else if (!ctx || !ctx->cb) {
        return;
    } else {
        const SettingsCallbacks& cb = *ctx->cb;
        if (name == L"refresh" && cb.refresh) cb.refresh();
        else if (name == L"update" && cb.update) cb.update();
        else if (name == L"addLanguage" && cb.addLanguage) cb.addLanguage();
        else if (name == L"openHome" && cb.openHome) cb.openHome();
    }
}

void OnPageMessage(HWND hwnd, ICoreWebView2WebMessageReceivedEventArgs* args) {
    LPWSTR raw = nullptr;
    if (FAILED(args->TryGetWebMessageAsString(&raw)) || !raw) return;
    std::wstring msg(raw);
    CoTaskMemFree(raw);

    Context* ctx = Ctx(hwnd);
    if (!msg.empty() && msg.front() == L'{') {
        const auto fields = ParseFlatJson(msg);
        auto field = [&](const wchar_t* name) -> std::wstring {
            const auto it = fields.find(name);
            return it == fields.end() ? std::wstring() : it->second;
        };
        const std::wstring type = field(L"type");
        if (type == L"set") {
            const std::wstring key = field(L"key");
            const std::wstring value = field(L"value");
            ApplyChange(ctx, key.c_str(), value);
            if (key == L"themeMode" && ctx) ApplyWindowFrame(hwnd, ctx->light);
        } else if (type == L"command") {
            RunCommand(hwnd, ctx, field(L"name"));
        } else if (type == L"device" && ctx && ctx->cb && ctx->cb->deviceAction) {
            ctx->cb->deviceAction(field(L"key"), field(L"action"), _wtoi(field(L"value").c_str()));
        } else if (type == L"rename" && ctx && ctx->cb && ctx->cb->renameDevice) {
            ctx->cb->renameDevice(field(L"key"), field(L"name"));
        } else if (type == L"history" && ctx && ctx->cb && ctx->cb->history) {
            ctx->cb->history(field(L"key"), _wtoi(field(L"days").c_str()));
        }
        return;
    }

    // Legacy string protocol kept for older embedded pages.
    if (msg == L"cmd:close") {
        PostMessageW(hwnd, WM_CLOSE, 0, 0);
    } else if (msg == L"cmd:drag") {
        ReleaseCapture();
        SendMessageW(hwnd, WM_NCLBUTTONDOWN, HTCAPTION, 0);
    } else if (msg.rfind(L"set:", 0) == 0) {
        std::wstring body = msg.substr(4);
        const size_t eq = body.find(L'=');
        if (eq != std::wstring::npos) ApplyChange(ctx, body.substr(0, eq).c_str(), body.substr(eq + 1));
    }
}

void CreateWebView(HWND hwnd);        // forward: a failed controller is retried through it
void ShowWebViewRuntimeError(HWND hwnd);

// Puts the page into the window. Shared by the cold path (environment just created) and the warm one.
void CreateController(HWND hwnd, ICoreWebView2Environment* env) {
    env->CreateCoreWebView2Controller(
        hwnd, new ControllerHandler([hwnd](HRESULT cHr, ICoreWebView2Controller* c) {
            Context* ctx = Ctx(hwnd);
            if (!ctx) return;
            if (FAILED(cHr) || !c) {
                // Build the whole thing again once before giving up; never close silently.
                if (ctx->attempts++ < 1) {
                    CreateWebView(hwnd);
                    return;
                }
                ShowWebViewRuntimeError(hwnd);
                return;
            }
            ctx->controller.reset();
            *ctx->controller.put() = c;
            c->AddRef();
            c->get_CoreWebView2(ctx->webview.put());
            if (!ctx->webview) return;
            // Stay invisible until the page has painted, otherwise the empty webview surface shows
            // up as a white (or blank) pane for the length of the start-up.
            c->put_IsVisible(FALSE);

            Com<ICoreWebView2Controller2> c2;
            if (SUCCEEDED(c->QueryInterface(IID_ICoreWebView2Controller2,
                                            reinterpret_cast<void**>(c2.put())))) {
                const COLORREF bg = WindowBackground(ctx->light);
                COREWEBVIEW2_COLOR color{ 255, GetRValue(bg), GetGValue(bg), GetBValue(bg) };
                c2->put_DefaultBackgroundColor(color);
            }

            Com<ICoreWebView2Settings> st;
            if (SUCCEEDED(ctx->webview->get_Settings(st.put())) && st) {
                st->put_AreDefaultContextMenusEnabled(FALSE);
                st->put_AreDevToolsEnabled(FALSE);
                st->put_IsStatusBarEnabled(FALSE);
                st->put_IsZoomControlEnabled(FALSE);
                st->put_AreDefaultScriptDialogsEnabled(FALSE);
                st->put_IsBuiltInErrorPageEnabled(FALSE);
            }

            ResizeWebView(hwnd, ctx);
            ctx->webview->add_WebMessageReceived(
                new MessageHandler([hwnd](ICoreWebView2WebMessageReceivedEventArgs* a) {
                    OnPageMessage(hwnd, a);
                }),
                &ctx->messageToken);
            ctx->webview->add_NavigationCompleted(
                new NavHandler([hwnd](ICoreWebView2NavigationCompletedEventArgs*) {
                    Context* context = Ctx(hwnd);
                    if (!context) return;
                    context->loading = false;
                    KillTimer(hwnd, kLoadingTimer);
                    KillTimer(hwnd, kWatchdogTimer);
                    if (context->controller) context->controller->put_IsVisible(TRUE);
                    InvalidateRect(hwnd, nullptr, TRUE);
                }),
                nullptr);
            ctx->webviewReady = true;
            ctx->webview->NavigateToString(ctx->html.c_str());
        }));
}

void ShowWebViewRuntimeError(HWND hwnd) {
    MessageBoxW(hwnd,
                L"BatteryHub needs the Microsoft Edge WebView2 Runtime to show this window.\n\n"
                L"Install it from Microsoft and try again.",
                L"BatteryHub", MB_OK | MB_ICONINFORMATION);
    PostMessageW(hwnd, WM_CLOSE, 0, 0);
}

void CreateWebView(HWND hwnd) {
    Context* ctx = Ctx(hwnd);
    if (!ctx) return;
    std::wstring loaderPath = AppDataDir() + L"\\WebView2Loader-1.0.4370.26.dll";
    if (!ExtractResourceOnce(GetModuleHandleW(nullptr), L"WEBVIEW2_LOADER", loaderPath)) return;
    HMODULE loader = LoadLibraryW(loaderPath.c_str());
    if (!loader) return;
    using CreateEnvFn = HRESULT(WINAPI*)(PCWSTR, PCWSTR, ICoreWebView2EnvironmentOptions*,
                                         ICoreWebView2CreateCoreWebView2EnvironmentCompletedHandler*);
    auto createEnv = reinterpret_cast<CreateEnvFn>(
        reinterpret_cast<void*>(GetProcAddress(loader, "CreateCoreWebView2EnvironmentWithOptions")));
    if (!createEnv) return;

    std::wstring userData = AppDataDir() + L"\\WebView2";
    HRESULT hr = createEnv(nullptr, userData.c_str(), nullptr,
                           new EnvHandler([hwnd](HRESULT envHr, ICoreWebView2Environment* env) {
                               Context* c = Ctx(hwnd);
                               if (!c) return;
                               if (FAILED(envHr) || !env) {
                                   ShowWebViewRuntimeError(hwnd);
                                   return;
                               }
                               c->env.reset();
                               *c->env.put() = env;  // take over the reference handed to us
                               CreateController(hwnd, env);
                           }));
    if (FAILED(hr)) ShowWebViewRuntimeError(hwnd);
}

// Painted on the native window while the page loads: the window background plus a centred
// "Loading..." whose dots tick, so the click gets an immediate answer instead of a blank pane.
void PaintLoading(HWND hwnd, HDC dc, const Context& ctx) {
    RECT rc{};
    GetClientRect(hwnd, &rc);
    HBRUSH br = CreateSolidBrush(WindowBackground(ctx.light));
    FillRect(dc, &rc, br);
    DeleteObject(br);

    const UINT dpi = GetDpiForWindow(hwnd);
    LOGFONTW lf{};
    lf.lfHeight = -MulDiv(13, dpi ? static_cast<int>(dpi) : 96, 96);
    lf.lfWeight = FW_NORMAL;
    lf.lfCharSet = DEFAULT_CHARSET;
    lf.lfQuality = CLEARTYPE_QUALITY;
    lstrcpynW(lf.lfFaceName, L"Segoe UI", LF_FACESIZE);
    HFONT font = CreateFontIndirectW(&lf);

    HGDIOBJ oldFont = SelectObject(dc, font ? static_cast<HGDIOBJ>(font) : GetStockObject(DEFAULT_GUI_FONT));
    const int oldMode = SetBkMode(dc, TRANSPARENT);
    const COLORREF oldColor = SetTextColor(dc, ctx.light ? RGB(0x5a, 0x5a, 0x5a) : RGB(0xb4, 0xb4, 0xb4));

    std::wstring base = T(L"Loading");
    std::wstring full = base + L"...";
    SIZE size{};
    GetTextExtentPoint32W(dc, full.c_str(), static_cast<int>(full.size()), &size);
    std::wstring text = base;
    for (int i = 0; i < ctx.dots; i++) text += L".";
    const int x = rc.left + (rc.right - rc.left - size.cx) / 2;
    const int y = rc.top + (rc.bottom - rc.top - size.cy) / 2;
    TextOutW(dc, x, y, text.c_str(), static_cast<int>(text.size()));

    SetTextColor(dc, oldColor);
    SetBkMode(dc, oldMode);
    SelectObject(dc, oldFont);
    if (font) DeleteObject(font);
}

// Tears the page down in the documented order. The controller is bound to the HWND, so it has to be
// closed before the window goes away; otherwise the environment keeps a half-dead controller and the
// next window created on that environment never gets its controller callback (the panel then sat on
// the loading placeholder until the watchdog closed it).
void CloseWebView(Context* ctx) {
    if (!ctx) return;
    if (ctx->webview && ctx->webviewReady) ctx->webview->remove_WebMessageReceived(ctx->messageToken);
    ctx->webviewReady = false;
    ctx->webview.reset();
    ctx->controller.reset();
    ctx->env.reset();  // last: the environment is what keeps the browser process alive
}

LRESULT CALLBACK WndProc(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp) {
    switch (msg) {
        case WM_NCCREATE: {
            auto* cs = reinterpret_cast<CREATESTRUCTW*>(lp);
            SetWindowLongPtrW(hwnd, GWLP_USERDATA, reinterpret_cast<LONG_PTR>(cs->lpCreateParams));
            return DefWindowProcW(hwnd, msg, wp, lp);
        }
        case WM_NCCALCSIZE:
            // The whole window is client area; DWM still draws the rounded frame and shadow.
            if (wp) return 0;
            break;
        case WM_NCHITTEST:
            return HTCLIENT;
        case WM_MOUSEMOVE:
            if (g_resize.active) {
                UpdateResize(hwnd);
                return 0;
            }
            break;
        case WM_LBUTTONUP:
        case WM_CAPTURECHANGED:
            if (g_resize.active) {
                EndResize(hwnd);
                return 0;
            }
            break;
        case WM_SETTINGCHANGE:
            if (lp && wcscmp(reinterpret_cast<const wchar_t*>(lp), L"ImmersiveColorSet") == 0) {
                Context* ctx = Ctx(hwnd);
                if (ctx && ctx->themeMode == 2) {
                    const bool light = AppsLightTheme();
                    if (light != ctx->light) {
                        ctx->light = light;
                        ApplyWindowFrame(hwnd, light);
                        InvalidateRect(hwnd, nullptr, FALSE);
                        PushSettingsPanelSystemLight(hwnd, light);
                    }
                }
            }
            break;
        case WM_SIZE:
            ResizeWebView(hwnd, Ctx(hwnd));
            return 0;
        case WM_GETMINMAXINFO: {
            // The layout has three breakpoints; below this width the navigation rail collapses to
            // icons, and a smaller window would leave no room for the content cards.
            auto* mmi = reinterpret_cast<MINMAXINFO*>(lp);
            const UINT dpi = GetDpiForWindow(hwnd);
            const int scale = dpi ? static_cast<int>(dpi) : 96;
            mmi->ptMinTrackSize.x = MulDiv(560, scale, 96);
            mmi->ptMinTrackSize.y = MulDiv(420, scale, 96);
            return 0;
        }
        case WM_DPICHANGED: {
            auto* rc = reinterpret_cast<RECT*>(lp);
            SetWindowPos(hwnd, nullptr, rc->left, rc->top, rc->right - rc->left, rc->bottom - rc->top,
                         SWP_NOZORDER | SWP_NOACTIVATE);
            ResizeWebView(hwnd, Ctx(hwnd));
            return 0;
        }
        case WM_ERASEBKGND: {
            Context* ctx = Ctx(hwnd);
            HDC dc = reinterpret_cast<HDC>(wp);
            RECT rc{};
            GetClientRect(hwnd, &rc);
            HBRUSH br = CreateSolidBrush(WindowBackground(ctx && ctx->light));
            FillRect(dc, &rc, br);
            DeleteObject(br);
            return 1;
        }
        case WM_PAINT: {
            PAINTSTRUCT ps{};
            HDC dc = BeginPaint(hwnd, &ps);
            Context* ctx = Ctx(hwnd);
            if (ctx && ctx->loading) PaintLoading(hwnd, dc, *ctx);
            EndPaint(hwnd, &ps);
            return 0;
        }
        case WM_TIMER:
            if (wp == kLoadingTimer) {
                Context* ctx = Ctx(hwnd);
                if (!ctx || !ctx->loading) {
                    KillTimer(hwnd, kLoadingTimer);
                    return 0;
                }
                ctx->dots = (ctx->dots + 1) & 3;
                InvalidateRect(hwnd, nullptr, FALSE);  // the background is already painted
                return 0;
            }
            if (wp == kWatchdogTimer) {
                KillTimer(hwnd, kWatchdogTimer);
                Context* ctx = Ctx(hwnd);
                if (!ctx || !ctx->loading) return 0;
                if (ctx->controller) {
                    // Page never reported back but the controller exists: show it rather than keep
                    // the user staring at the placeholder.
                    ctx->loading = false;
                    KillTimer(hwnd, kLoadingTimer);
                    ctx->controller->put_IsVisible(TRUE);
                    InvalidateRect(hwnd, nullptr, TRUE);
                } else {
                    // Nothing came back at all: close rather than sit here forever.
                    PostMessageW(hwnd, WM_CLOSE, 0, 0);
                }
                return 0;
            }
            break;
        case WM_CLOSE: {
            Context* ctx = Ctx(hwnd);
            if (ctx) {
                ctx->closed = true;
                CloseWebView(ctx);
            }
            DestroyWindow(hwnd);
            return 0;
        }
        case WM_DESTROY:
            SavePanelRect(hwnd);
            KillTimer(hwnd, kLoadingTimer);
            // Wake the modal loop below. PostQuitMessage would put a WM_QUIT on the thread queue that
            // this loop never reads (it stops on ctx.closed first), and the app's own message loop
            // would then see it and end the process the moment the window closes.
            PostThreadMessageW(GetCurrentThreadId(), WM_NULL, 0, 0);
            return 0;
        default:
            break;
    }
    return DefWindowProcW(hwnd, msg, wp, lp);
}

void ApplyWindowFrame(HWND hwnd, bool light) {
    HMODULE dwm = LoadLibraryExW(L"dwmapi.dll", nullptr, LOAD_LIBRARY_SEARCH_SYSTEM32);
    if (!dwm) return;
    using Fn = HRESULT(WINAPI*)(HWND, DWORD, LPCVOID, DWORD);
    auto set = reinterpret_cast<Fn>(reinterpret_cast<void*>(GetProcAddress(dwm, "DwmSetWindowAttribute")));
    if (set) {
        const BOOL dark = light ? FALSE : TRUE;
        if (FAILED(set(hwnd, 20, &dark, sizeof(dark)))) set(hwnd, 19, &dark, sizeof(dark));
        const int round = 2;  // DWMWCP_ROUND
        set(hwnd, 33, &round, sizeof(round));
        const COLORREF border = light ? RGB(0xe2, 0xe2, 0xe2) : RGB(0x3d, 0x3d, 0x3d);
        // DWMWA_BORDER_COLOR only exists on newer Windows. Where it is unsupported the standard
        // thick-frame border shows up white in dark mode, so hide the frame instead.
        if (FAILED(set(hwnd, 34, &border, sizeof(border)))) {
            using ExtendFn = HRESULT(WINAPI*)(HWND, const MARGINS*);
            auto extend = reinterpret_cast<ExtendFn>(reinterpret_cast<void*>(GetProcAddress(dwm, "DwmExtendFrameIntoClientArea")));
            if (extend) {
                MARGINS hide{-1, -1, -1, -1};
                extend(hwnd, &hide);
            }
        }
    }
    FreeLibrary(dwm);
}

void PushSettingsPanelSystemLight(HWND hwnd, bool light) {
    Context* ctx = Ctx(hwnd);
    if (!ctx || !ctx->webview) return;
    ctx->webview->PostWebMessageAsString(light ? L"{\"type\":\"systemLight\",\"light\":true}"
                                               : L"{\"type\":\"systemLight\",\"light\":false}");
}

constexpr wchar_t kPanelRectKey[] = L"Software\\WirelessBattery";

void SavePanelRect(HWND hwnd) {
    RECT r{};
    if (!GetWindowRect(hwnd, &r)) return;
    const UINT dpi = GetDpiForWindow(hwnd);
    const int scale = dpi ? static_cast<int>(dpi) : 96;
    const DWORD values[4] = {
        static_cast<DWORD>(MulDiv(r.left, 96, scale)), static_cast<DWORD>(MulDiv(r.top, 96, scale)),
        static_cast<DWORD>(MulDiv(r.right - r.left, 96, scale)),
        static_cast<DWORD>(MulDiv(r.bottom - r.top, 96, scale)),
    };
    const wchar_t* names[4] = { L"PanelX", L"PanelY", L"PanelW", L"PanelH" };
    for (int i = 0; i < 4; ++i)
        RegSetKeyValueW(HKEY_CURRENT_USER, kPanelRectKey, names[i], REG_DWORD, &values[i], sizeof(values[i]));
}

bool LoadPanelRect(int& x, int& y, int& w, int& h) {
    DWORD values[4]{};
    const wchar_t* names[4] = { L"PanelX", L"PanelY", L"PanelW", L"PanelH" };
    for (int i = 0; i < 4; ++i) {
        DWORD sz = sizeof(values[i]);
        if (RegGetValueW(HKEY_CURRENT_USER, kPanelRectKey, names[i], RRF_RT_REG_DWORD, nullptr, &values[i], &sz) !=
            ERROR_SUCCESS)
            return false;
    }
    if (values[2] < 560 || values[3] < 420) return false;
    x = static_cast<int>(values[0]);
    y = static_cast<int>(values[1]);
    w = static_cast<int>(values[2]);
    h = static_cast<int>(values[3]);
    return true;
}

}  // namespace

void ShowSettingsPanel(const SettingsData& d, const SettingsCallbacks& cb) {
    if (g_openPanel && IsWindow(g_openPanel)) {
        ShowWindow(g_openPanel, SW_SHOW);
        SetForegroundWindow(g_openPanel);
        return;
    }
    const bool comInit = SUCCEEDED(CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED));

    Context ctx;
    ctx.cb = &cb;
    ctx.style = d.textStyle;
    ctx.light = EffectiveLight(d.theme);
    ctx.themeMode = d.theme.mode;
    ctx.html = LoadHtmlResource();
    if (ctx.html.empty()) {
        if (comInit) CoUninitialize();
        return;
    }
    const std::wstring boot = BuildBootJson(d);
    const std::wstring token = L"__BOOT_JSON__";
    const size_t at = ctx.html.find(token);
    if (at != std::wstring::npos) ctx.html.replace(at, token.size(), boot);

    WNDCLASSEXW wc{};
    wc.cbSize = sizeof(wc);
    wc.lpfnWndProc = WndProc;
    wc.hInstance = GetModuleHandleW(nullptr);
    wc.hCursor = LoadCursorW(nullptr, IDC_ARROW);
    wc.lpszClassName = kClassName;
    const bool registered = RegisterClassExW(&wc) != 0;

    const UINT dpi = GetDpiForSystem();
    const int scale = dpi ? static_cast<int>(dpi) : 96;
    int w = MulDiv(kDesignW, scale, 96);
    int h = MulDiv(kDesignH, scale, 96);
    POINT cursor{};
    GetCursorPos(&cursor);
    HMONITOR mon = MonitorFromPoint(cursor, MONITOR_DEFAULTTONEAREST);
    MONITORINFO mi{ sizeof(mi) };
    int x = 0, y = 0;
    bool restored = false;
    int savedX = 0, savedY = 0, savedW = 0, savedH = 0;
    if (LoadPanelRect(savedX, savedY, savedW, savedH)) {
        x = MulDiv(savedX, scale, 96);
        y = MulDiv(savedY, scale, 96);
        w = MulDiv(savedW, scale, 96);
        h = MulDiv(savedH, scale, 96);
        RECT saved{ x, y, x + w, y + h };
        mon = MonitorFromRect(&saved, MONITOR_DEFAULTTONEAREST);
        restored = true;
    }
    if (GetMonitorInfoW(mon, &mi)) {
        if (!restored) {
            x = mi.rcWork.left + ((mi.rcWork.right - mi.rcWork.left) - w) / 2;
            y = mi.rcWork.top + ((mi.rcWork.bottom - mi.rcWork.top) - h) / 2;
        }
        x = std::clamp(x, static_cast<int>(mi.rcWork.left) - w + 80, static_cast<int>(mi.rcWork.right) - 80);
        y = std::clamp(y, static_cast<int>(mi.rcWork.top) - h + 40, static_cast<int>(mi.rcWork.bottom) - 40);
    }

    HWND hwnd = CreateWindowExW(0, kClassName, T(L"Settings"), WS_POPUP | WS_CLIPCHILDREN, x, y, w, h,
                                nullptr, nullptr, GetModuleHandleW(nullptr), &ctx);
    if (!hwnd) {
        if (registered) UnregisterClassW(kClassName, GetModuleHandleW(nullptr));
        if (comInit) CoUninitialize();
        return;
    }
    g_openPanel = hwnd;
    ApplyWindowFrame(hwnd, ctx.light);
    SetTimer(hwnd, kLoadingTimer, 280, nullptr);
    SetTimer(hwnd, kWatchdogTimer, 3000, nullptr);
    ShowWindow(hwnd, SW_SHOW);
    SetForegroundWindow(hwnd);
    CreateWebView(hwnd);

    MSG msg;
    while (!ctx.closed) {
        const BOOL got = GetMessageW(&msg, nullptr, 0, 0);
        if (got <= 0) break;  // WM_QUIT (system shutdown) or an error
        TranslateMessage(&msg);
        DispatchMessageW(&msg);
    }
    // Never leave a stray WM_QUIT behind: the caller's own loop would take it as "quit the app".
    PeekMessageW(&msg, nullptr, WM_QUIT, WM_QUIT, PM_REMOVE);

    g_openPanel = nullptr;
    CloseWebView(&ctx);  // no-op when the window closed normally; covers a loop that ended early
    if (registered) UnregisterClassW(kClassName, GetModuleHandleW(nullptr));
    if (comInit) CoUninitialize();
}

void PushSettingsPanelDevices(const std::vector<DeviceView>& devices) {
    if (!g_openPanel || !IsWindow(g_openPanel)) return;
    Context* ctx = Ctx(g_openPanel);
    if (!ctx || !ctx->webview) return;
    const std::wstring message = L"{\"type\":\"devices\",\"devices\":" + DeviceListJson(devices) + L"}";
    ctx->webview->PostWebMessageAsString(message.c_str());
}

void CloseSettingsPanel() {
    if (g_openPanel && IsWindow(g_openPanel)) PostMessageW(g_openPanel, WM_CLOSE, 0, 0);
}

void PushSettingsPanelHistory(const std::wstring& key, int days, const std::wstring& points) {
    if (!g_openPanel || !IsWindow(g_openPanel)) return;
    Context* ctx = Ctx(g_openPanel);
    if (!ctx || !ctx->webview) return;
    const std::wstring message = L"{\"type\":\"history\",\"key\":\"" + JsonEscape(key) +
                                 L"\",\"days\":" + std::to_wstring(days) + L",\"points\":" + points + L"}";
    ctx->webview->PostWebMessageAsString(message.c_str());
}
