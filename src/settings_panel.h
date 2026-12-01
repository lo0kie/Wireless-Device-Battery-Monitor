// The settings window: a Vue 3 page rendered by WebView2 in a resizable native window.
//
// The panel is decoupled from main.cpp's file-local state: main fills a SettingsData snapshot and
// supplies callbacks that apply each change. This keeps main's globals in their anonymous namespace
// and lets the panel simply reflect + report values.
#pragma once

#include <functional>
#include <string>
#include <vector>

#include "widget.h"

struct SelectItem {
    std::wstring value;
    std::wstring label;
};

struct DeviceView {
    std::wstring key;
    std::wstring name;
    std::wstring displayName;
    std::wstring via;
    int percent = -1;  // -1: no battery data
    int kind = 0;      // 0 mouse, 1 headset, 2 keyboard, 3 gamepad, 4 other
    int alert = -1;    // 0 off, -1 global default, positive override
    bool charging = false;
    bool connected = false;
    bool asleep = false;
    bool hidden = false;
    bool canLeft = false;
    bool canRight = false;
};

struct ThemeView {
    std::wstring accent = L"#0b57d0";
    int spacing = 110;  // hundredths: 90 compact, 110 normal, 130 comfortable
    int fontSize = 16;
    int zoom = 110;     // percent
    int mode = 2;       // 0 light, 1 dark, 2 follow system
};

struct AppView {
    std::wstring version;
    std::wstring updateLabel;
    std::wstring locale;  // empty: automatic (Windows language)
    bool rtl = false;
    bool autostart = false;
    bool autoUpdate = false;
    bool updateBusy = false;
};

struct SettingsData {
    // General
    bool recordHistory = true;
    int chargeLimit = 0;                 // 0 = off
    std::vector<int> chargeLimits;       // selectable percentages
    int pollSeconds = 60;
    std::vector<int> pollSecondsList;    // selectable intervals

    // Display style
    bool wantWidget = true;
    bool trayWhenEmpty = false;
    bool stacked = false, widgetBackground = false, ringStyle = false, showPercentSign = true;
    bool brandColors = false, connectionIcons = false, deviceDivider = false, showTooltip = true;

    // Position
    bool beforeApps = false;
    bool makeRoom = true;
    int taskbarOffset = 0;
    std::vector<int> offsetList;         // preset offsets (the custom value is prepended if absent)
    int verticalPlace = 0;               // widget::VerticalPlace
    int monitorChoice = 0;               // 0 all, 1 main, 2 + index for one monitor

    // Devices
    bool hideLastKnown = false;
    bool showInactive = false, dimInactive = true;

    // Text style (the taskbar strip's font, size and spacing), edited on its own page.
    widget::TextStyle textStyle;

    // Runtime data and the new window-only surface.
    std::vector<DeviceView> devices;
    std::vector<SelectItem> languages;
    std::vector<SelectItem> monitors;
    std::vector<SelectItem> alerts;
    ThemeView theme;
    AppView app;
};

struct SettingsCallbacks {
    std::function<void(bool)> recordHistory;
    std::function<void(int)> chargeLimit;
    std::function<void(int)> pollSeconds;
    std::function<void(bool)> wantWidget;
    std::function<void(bool)> trayWhenEmpty;
    std::function<void(bool)> stacked;
    std::function<void(bool)> widgetBackground;
    std::function<void(bool)> ringStyle;
    std::function<void(bool)> showPercentSign;
    std::function<void(bool)> brandColors;
    std::function<void(bool)> connectionIcons;
    std::function<void(bool)> deviceDivider;
    std::function<void(bool)> showTooltip;
    std::function<void(bool)> beforeApps;
    std::function<void(bool)> makeRoom;
    std::function<void(int)> taskbarOffset;
    std::function<void(int)> verticalPlace;
    std::function<void(int)> monitorChoice;
    std::function<void(bool)> hideLastKnown;
    std::function<void(bool)> showInactive;
    std::function<void(bool)> dimInactive;
    std::function<void(const widget::TextStyle&)> textStyle;

    // Settings that used to live in the native menu.
    std::function<void(const std::wstring&)> language;
    std::function<void(bool)> autostart;
    std::function<void(bool)> autoUpdate;
    std::function<void(const std::wstring&)> themeAccent;
    std::function<void(int)> themeSpacing;
    std::function<void(int)> themeFontSize;
    std::function<void(int)> themeZoom;
    std::function<void(int)> themeMode;
    std::function<void(const std::wstring&, const std::wstring&, int)> deviceAction;
    std::function<void(const std::wstring&, const std::wstring&)> renameDevice;
    std::function<void(const std::wstring&, int)> history;

    // Commands kept in the window.
    std::function<void()> refresh;
    std::function<void()> update;
    std::function<void()> addLanguage;
    std::function<void()> openHome;
};

// Opens the settings window (runs its own message loop until it closes).
void ShowSettingsPanel(const SettingsData& data, const SettingsCallbacks& cb);

// Live device list, pushed by main.cpp whenever a poll finishes while the window is open.
void PushSettingsPanelDevices(const std::vector<DeviceView>& devices);

// Called on app exit: closes the panel so its modal loop cannot keep the process alive.
void CloseSettingsPanel();

// History samples for the in-window dialog, pushed after the page asks for them.
void PushSettingsPanelHistory(const std::wstring& key, int days, const std::wstring& points);
