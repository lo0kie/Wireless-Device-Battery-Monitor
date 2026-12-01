#include "popup_menu.h"

// A thin adapter from the item tree used by main.cpp to a classic Win32 HMENU. No custom drawing:
// the menu manager owns the pixels, the focus and the submenu stack. That means the menu inherits
// the user's Windows theme, accent colour, DPI scaling and keyboard behaviour without any of the
// animation / capture machinery the previous layered-window implementation needed.
#include <cstddef>
#include <vector>

namespace popup_menu {
namespace {

// Submenu parents have no command id. They still need a unique wID so that TrackPopupMenuEx can
// tell them apart; anything in this range is turned back into "no command" by Show().
constexpr UINT_PTR kSyntheticBase = 0x8000;
UINT_PTR g_nextSynthetic = kSyntheticBase;

void AppendItems(HMENU menu, const std::vector<Item>& items) {
    for (const Item& it : items) {
        if (it.kind == Item::Kind::Separator) {
            AppendMenuW(menu, MF_SEPARATOR, 0, nullptr);
            continue;
        }

        // Win32 has no right-aligned value column in a plain string item; append it to the label so
        // device levels and "last refresh" ages stay visible.
        std::wstring label = it.text;
        if (!it.rightText.empty()) {
            label += L" \x2014 ";  // em dash
            label += it.rightText;
        }

        MENUITEMINFOW info{};
        info.cbSize = sizeof(info);
        info.fMask = MIIM_TYPE | MIIM_ID | MIIM_STATE | (it.children.empty() ? 0 : MIIM_SUBMENU);
        info.fType = MFT_STRING;
        if (it.radio) info.fType |= MFT_RADIOCHECK;
        if (it.disabled || it.kind == Item::Kind::Header) info.fState |= MFS_DISABLED;
        if (it.checked) info.fState |= MFS_CHECKED;
        info.dwTypeData = label.data();
        info.cch = static_cast<UINT>(label.size());

        if (!it.children.empty()) {
            HMENU sub = CreatePopupMenu();
            if (sub) {
                AppendItems(sub, it.children);
                info.hSubMenu = sub;
            }
        }

        const UINT_PTR id = it.id != 0 ? it.id : g_nextSynthetic++;
        info.wID = static_cast<UINT>(id);
        InsertMenuItemW(menu, GetMenuItemCount(menu), TRUE, &info);
    }
}

void DestroySubmenus(HMENU menu) {
    for (int i = 0; i < GetMenuItemCount(menu); ++i) {
        MENUITEMINFOW info{};
        info.cbSize = sizeof(info);
        info.fMask = MIIM_SUBMENU;
        if (GetMenuItemInfoW(menu, static_cast<UINT>(i), TRUE, &info) && info.hSubMenu) {
            DestroySubmenus(info.hSubMenu);
            DestroyMenu(info.hSubMenu);
        }
    }
}

}  // namespace

bool Show(HWND owner, POINT at, const std::vector<Item>& items, const Options& opt, UINT_PTR& chosen) {
    chosen = 0;
    g_nextSynthetic = kSyntheticBase;

    HMENU menu = CreatePopupMenu();
    if (!menu) return false;
    AppendItems(menu, items);

    // Opened from the taskbar, the last rows would otherwise land underneath it. Native menus
    // flip at the screen edge on their own, but only when the anchor is already above the bar.
    RECT exclude = opt.exclude;
    if (opt.hasExclude && PtInRect(&exclude, at)) at.y = exclude.top;

    SetForegroundWindow(owner);
    const UINT flags = TPM_RETURNCMD | TPM_RIGHTBUTTON | TPM_NONOTIFY |
                       (opt.rtl ? TPM_RIGHTALIGN : TPM_LEFTALIGN);
    const UINT cmd = TrackPopupMenuEx(menu, flags, at.x, at.y, owner, nullptr);

    DestroySubmenus(menu);
    DestroyMenu(menu);

    if (cmd == 0) return false;
    if (cmd >= kSyntheticBase) return true;  // a submenu parent, not a command
    chosen = cmd;
    return true;
}

}  // namespace popup_menu
