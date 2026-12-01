#pragma once
// Native Win32 context menu backed by CreatePopupMenu / TrackPopupMenuEx.
//
// The item tree is still described with the same plain data as before, so main.cpp only has to
// build one list. What changed is the renderer: there is no layered window, no Direct2D painting
// and no private message loop any more. Windows draws the menu, handles keyboard navigation,
// submenus and screen edges, which keeps the look consistent with every other Win32 application.
#include <windows.h>
#include <string>
#include <vector>

namespace popup_menu {

struct Item {
    enum class Kind { Normal, Header, Separator };
    Kind kind = Kind::Normal;
    std::wstring text;
    std::wstring rightText;    // shown after an em dash in the native item text
    UINT_PTR id = 0;           // command returned by Show() when this item is chosen
    bool checked = false;      // check mark
    bool radio = false;        // radio dot (exclusive group)
    bool disabled = false;     // greyed out: no hover, no click
    std::vector<Item> children;  // non-empty: this item opens a submenu
};

struct Options {
    bool light = true;        // kept for callers; native menus follow the Windows theme
    bool rtl = false;         // right-align the popup (right-to-left languages)
    bool hasExclude = false;  // keep the menu clear of `exclude` (the taskbar it was opened from)
    RECT exclude{};
    int maxHeight = 0;        // unused: Windows fits the menu to the screen itself
};

// Shows a native menu at a screen point. Returns false only when TrackPopupMenuEx shows nothing;
// `chosen` is the id of the clicked command, or 0 when the menu was dismissed / a parent was hit.
bool Show(HWND owner, POINT at, const std::vector<Item>& items, const Options& opt, UINT_PTR& chosen);

}  // namespace popup_menu
