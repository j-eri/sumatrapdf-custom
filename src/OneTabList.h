/* License: GPLv3 */

// 改造: ブラウザ拡張 OneTab と同じ使い方の一覧。HomePage.cpp からだけ include する。
//
// CmdOneTab puts all open documents in one group and closes their tabs. The
// groups are gSettings->tabGroups, the ones Save / Restore Tab Group use, so
// nothing new is stored. The list replaces the recent files on the Home tab.
//  - click a name: opens it and takes it off the list
//  - すべて復元: opens the whole group and removes the group
//  - ✕ / すべて削除: takes off the list; never touches the files
// A group kept in sync with a window (AutoSync) stays as it is when opened.

enum class OneTabAct {
    None,
    ShowRecent,
    ShowList,
    RestoreAll,
    DeleteAll,
    Open,
    Remove,
    // drawn only
    Title,
    Count,
    Date,
    Line,
};

struct OneTabItem {
    OneTabAct act = OneTabAct::None;
    Rect rc;
    int group = -1;
    int file = -1;
};

struct OneTabFonts {
    PlatformFont* text = nullptr;
    PlatformFont* heading = nullptr;
    int textDy = 0;
    int headingDy = 0;
};

// false while the user looks at the recent files instead
static bool gOneTabWantList = true;
static OneTabAct gOneTabHoverAct = OneTabAct::None;
static int gOneTabHoverGroup = -1;
static int gOneTabHoverFile = -1;

static const Str kOneTabTitle = StrL("しまったタブ");
static const Str kOneTabRecent = StrL("最近使ったファイル");
static const Str kOneTabRestoreAll = StrL("すべて復元");
static const Str kOneTabDeleteAll = StrL("すべて削除");

static TabGroup* OneTabGroupAt(int idx) {
    auto* groups = gSettings ? gSettings->tabGroups : nullptr;
    if (!groups || idx < 0 || idx >= len(*groups)) {
        return nullptr;
    }
    return (*groups)[idx];
}

static int OneTabFileCount(TabGroup* g) {
    return g && g->tabFiles ? len(*g->tabFiles) : 0;
}

static int OneTabTotal() {
    int n = 0;
    for (int i = 0; OneTabGroupAt(i); i++) {
        n += OneTabFileCount(OneTabGroupAt(i));
    }
    return n;
}

static bool OneTabIsShown(MainWindow* win) {
    return gOneTabWantList && OneTabTotal() > 0 && HomePageShouldShow(win);
}

// themes without a link color fall back to red, which reads as an error here
static Color OneTabLinkColor() {
    Color col = ThemeWindowLinkColor();
    return col == kColRed ? MkRgb(0x1a, 0x66, 0xd0) : col;
}

static OneTabFonts OneTabGetFonts() {
    OneTabFonts f;
    f.text = GetAppFont();
    f.heading = GetScaledPlatformFont(f.text, 130);
    f.textDy = PlatformFontLineHeight(f.text);
    f.headingDy = PlatformFontLineHeight(f.heading);
    return f;
}

static TempStr OneTabItemTextTemp(const OneTabItem& it) {
    TabGroup* g = OneTabGroupAt(it.group);
    switch (it.act) {
        case OneTabAct::Title:
            return fmt("%s（合計 %d 個）", kOneTabTitle, OneTabTotal());
        case OneTabAct::ShowRecent:
            return str::DupTemp(kOneTabRecent);
        case OneTabAct::ShowList:
            return fmt("%s（%d）", kOneTabTitle, OneTabTotal());
        case OneTabAct::Count:
            return fmt("%d 個のタブ", OneTabFileCount(g));
        case OneTabAct::Date:
            return g ? str::DupTemp(g->name) : TempStr{};
        case OneTabAct::RestoreAll:
            return str::DupTemp(kOneTabRestoreAll);
        case OneTabAct::DeleteAll:
            return str::DupTemp(kOneTabDeleteAll);
        case OneTabAct::Open:
            if (it.file >= 0 && it.file < OneTabFileCount(g)) {
                return path::GetBaseNameTemp((*g->tabFiles)[it.file]->path);
            }
            return {};
        default:
            return {};
    }
}

// Computed from the groups every time instead of being kept: reloading the
// settings frees them. Returns the height of the whole list.
static int OneTabLayout(MainWindow* win, Vec<OneTabItem>& items) {
    OneTabFonts f = OneTabGetFonts();
    Rect rc = HwndClientRect(win->hwndCanvas);
    int left = DpiScale(24);
    int right = std::max(rc.dx - DpiScale(24), left + DpiScale(100));
    int gap = DpiScale(20);
    int rowDy = f.textDy + DpiScale(8);
    int y = DpiScale(16) - gOneTabScrollY;

    // returns the right edge
    auto add = [&](OneTabAct act, int x, int yTop, int dy, PlatformFont* font, int group, int file) -> int {
        OneTabItem it;
        it.act = act;
        it.group = group;
        it.file = file;
        Size sz = PlatformFontMeasureText(font, OneTabItemTextTemp(it));
        // a little slack: Direct2D measures a hair wider than gdi
        int dx = std::min(sz.dx + DpiScale(8), std::max(right - x, 0));
        it.rc = {x, yTop, dx, dy};
        VecAppend(items, it);
        return x + dx;
    };

    int x = add(OneTabAct::Title, left, y, f.headingDy, f.heading, -1, -1);
    // on a narrow window the links go under the title instead of being cut off
    auto fits = [&](int xAt, Str s) {
        return xAt + PlatformFontMeasureText(f.text, s).dx + DpiScale(8) <= right;
    };
    if (fits(x + gap, kOneTabRecent)) {
        add(OneTabAct::ShowRecent, x + gap, y, f.headingDy, f.text, -1, -1);
        y += f.headingDy;
    } else {
        y += f.headingDy;
        add(OneTabAct::ShowRecent, left, y, rowDy, f.text, -1, -1);
        y += rowDy;
    }
    y += DpiScale(12);

    for (int gi = 0; OneTabGroupAt(gi); gi++) {
        int n = OneTabFileCount(OneTabGroupAt(gi));
        if (n == 0) {
            continue;
        }
        OneTabItem line;
        line.act = OneTabAct::Line;
        line.rc = {left, y, right - left, 1};
        VecAppend(items, line);
        y += DpiScale(12);

        x = add(OneTabAct::Count, left, y, f.headingDy, f.heading, gi, -1);
        if (len(OneTabGroupAt(gi)->name) > 0) {
            if (!fits(x + gap, OneTabGroupAt(gi)->name)) {
                y += f.headingDy;
                x = left - gap;
            }
            x = add(OneTabAct::Date, x + gap, y, f.headingDy, f.text, gi, -1);
        }
        if (!fits(x + gap, kOneTabRestoreAll)) {
            y += f.headingDy;
            x = left - gap;
        }
        x = add(OneTabAct::RestoreAll, x + gap, y, f.headingDy, f.text, gi, -1);
        if (!fits(x + gap, kOneTabDeleteAll)) {
            y += f.headingDy;
            x = left - gap;
        }
        add(OneTabAct::DeleteAll, x + gap, y, f.headingDy, f.text, gi, -1);
        y += f.headingDy + DpiScale(6);

        for (int fi = 0; fi < n; fi++) {
            OneTabItem rm;
            rm.act = OneTabAct::Remove;
            rm.group = gi;
            rm.file = fi;
            rm.rc = {left, y, rowDy, rowDy};
            VecAppend(items, rm);
            add(OneTabAct::Open, left + rowDy + DpiScale(6), y, rowDy, f.text, gi, fi);
            y += rowDy;
        }
        y += DpiScale(16);
    }
    return y + gOneTabScrollY;
}

// the way back to the list from the recent files
static Rect OneTabPillRect(MainWindow* win) {
    if (gOneTabWantList || OneTabTotal() == 0 || !HomePageShouldShow(win)) {
        return {};
    }
    OneTabItem it;
    it.act = OneTabAct::ShowList;
    Size sz = PlatformFontMeasureText(GetAppFont(), OneTabItemTextTemp(it));
    Rect rc = HwndClientRect(win->hwndCanvas);
    auto& c = HomeLayout(win);
    int bottom = c.hasTip ? c.rcTip.y : rc.dy;
    int dx = sz.dx + DpiScale(28);
    int dy = PlatformFontLineHeight(GetAppFont()) + DpiScale(10);
    return {rc.dx - dx - DpiScale(16), bottom - dy - DpiScale(10), dx, dy};
}

// Where the button was last painted. OneTabPillRect() depends on the cached
// layout, which can be dropped (e.g. when a file is closed) without a repaint,
// so clicks are tested against what is on screen.
static Rect gOneTabPillOnScreen;

static bool OneTabIsLink(OneTabAct act) {
    switch (act) {
        case OneTabAct::ShowRecent:
        case OneTabAct::ShowList:
        case OneTabAct::RestoreAll:
        case OneTabAct::DeleteAll:
        case OneTabAct::Open:
        case OneTabAct::Remove:
            return true;
        default:
            return false;
    }
}

static OneTabItem OneTabItemAt(MainWindow* win, Point pt) {
    if (!OneTabIsShown(win)) {
        OneTabItem pill;
        pill.rc = OneTabPillRect(win).IsEmpty() ? Rect{} : gOneTabPillOnScreen;
        if (!pill.rc.IsEmpty() && pill.rc.Contains(pt)) {
            pill.act = OneTabAct::ShowList;
        }
        return pill;
    }
    Vec<OneTabItem> items;
    OneTabLayout(win, items);
    for (const OneTabItem& it : items) {
        if (OneTabIsLink(it.act) && it.rc.Contains(pt)) {
            return it;
        }
    }
    return {};
}

static bool OneTabNeedsScroll(MainWindow* win) {
    Vec<OneTabItem> items;
    return OneTabLayout(win, items) > HwndClientRect(win->hwndCanvas).dy;
}

static void OneTabRelayout(MainWindow* win) {
    // SetIsVisible() only flips WS_VISIBLE. The canvas then still leaves out the
    // edit's area when painting, and the search box stays on screen
    if (win->homeSearch && win->homeSearch->IsVisible()) {
        ShowWindow(win->homeSearch->hwnd, SW_HIDE);
    }
    HomePageHideSearch(win);
    ClearHomeLayoutCache(win);
    Vec<OneTabItem> items;
    int contentDy = OneTabLayout(win, items);
    int viewDy = HwndClientRect(win->hwndCanvas).dy;
    gOneTabScrollY = limitValue(gOneTabScrollY, 0, std::max(contentDy - viewDy, 0));

    bool show = viewDy > 0 && contentDy > viewDy;
    SCROLLINFO si{};
    si.cbSize = sizeof(si);
    si.fMask = SIF_ALL;
    si.nMax = contentDy - 1;
    si.nPage = std::max(viewDy, 0);
    si.nPos = gOneTabScrollY;
    if (ScrollbarsUseOverlay()) {
        if (show) {
            if (!win->overlayScrollV) {
                win->overlayScrollV =
                    OverlayScrollbarCreate(win->hwndCanvas, OverlayScrollbar::Type::Vert, ScrollbarsOverlayMode());
            }
            OverlayScrollbarShow(win->overlayScrollV, true);
            OverlayScrollbarSetInfo(win->overlayScrollV, &si, TRUE);
        }
        OverlayScrollbarShow(win->overlayScrollV, show);
        return;
    }
    if (ScrollbarsAreHidden()) {
        return;
    }
    if (show) {
        SetScrollInfo(win->hwndCanvas, SB_VERT, &si, TRUE);
    }
    ShowWinScrollBar(win->hwndCanvas, SB_VERT, show);
}

static void OneTabScrollTo(MainWindow* win, int y) {
    gOneTabScrollY = std::max(y, 0);
    OneTabRelayout(win); // clamps
    HwndInvalidate(win->hwndCanvas);
}

static void OneTabPaint(MainWindow* win, Gfx* gfx) {
    Rect rc = HwndClientRect(win->hwndCanvas);
    gfx->FillRect(rc, ThemeMainWindowBackgroundColor());
    OneTabFonts f = OneTabGetFonts();
    Color colText = ThemeWindowTextColor();
    Color colDim = ThemeWindowTextDisabledColor();
    Color colLink = OneTabLinkColor();

    Vec<OneTabItem> items;
    OneTabLayout(win, items);
    for (const OneTabItem& it : items) {
        if (it.rc.y >= rc.dy || it.rc.y + it.rc.dy <= 0) {
            continue;
        }
        if (it.act == OneTabAct::Line) {
            gfx->FillRect(it.rc, ThemeEdgeColor());
            continue;
        }
        bool hovered = OneTabIsLink(it.act) && it.act == gOneTabHoverAct && it.group == gOneTabHoverGroup &&
                       it.file == gOneTabHoverFile;
        if (it.act == OneTabAct::Remove) {
            Color col = hovered ? colText : colDim;
            int r = std::max(it.rc.dx / 6, 3);
            Point c{it.rc.x + (it.rc.dx / 2), it.rc.y + (it.rc.dy / 2)};
            float w = (float)DpiScale(hovered ? 2 : 1);
            gfx->DrawLineAA({c.x - r, c.y - r}, {c.x + r, c.y + r}, col, w);
            gfx->DrawLineAA({c.x - r, c.y + r}, {c.x + r, c.y - r}, col, w);
            continue;
        }
        bool heading = it.act == OneTabAct::Title || it.act == OneTabAct::Count;
        PlatformFont* font = heading ? f.heading : f.text;
        Color col = OneTabIsLink(it.act) ? colLink : it.act == OneTabAct::Date ? colDim : colText;
        gfx->DrawText(OneTabItemTextTemp(it), it.rc, gfxTextVCenter | gfxTextEllipsis, font, col);
        if (hovered) {
            int y = it.rc.y + ((it.rc.dy + f.textDy) / 2) - 1;
            gfx->FillRect({it.rc.x, y, it.rc.dx - DpiScale(8), DpiScale(1)}, col);
        }
    }
}

static void OneTabPaintPill(MainWindow* win, Gfx* gfx) {
    Rect r = OneTabPillRect(win);
    gOneTabPillOnScreen = r;
    if (r.IsEmpty()) {
        return;
    }
    OneTabItem it;
    it.act = OneTabAct::ShowList;
    bool hovered = gOneTabHoverAct == OneTabAct::ShowList;
    Color border = hovered ? OneTabLinkColor() : ThemeEdgeColor();
    gfx->FillRoundedRect(r, r.dy / 2, ThemeControlBackgroundColor(), border);
    gfx->DrawText(OneTabItemTextTemp(it), r, gfxTextVCenter | gfxTextCenter, GetAppFont(), OneTabLinkColor());
}

static void OneTabRefresh() {
    gOneTabHoverAct = OneTabAct::None;
    for (MainWindow* w : gWindows) {
        if (w->IsCurrentTabAbout()) {
            w->DeleteToolTip();
            HomePageRelayout(w);
            HwndInvalidate(w->hwndCanvas);
        }
    }
}

// The settings can be reloaded while a dialog or a load pumps messages, which
// frees the groups: look `group` up again before touching it.
static bool OneTabGroupIsAlive(TabGroup* group) {
    auto* groups = gSettings->tabGroups;
    return groups && VecFind(*groups, group) >= 0;
}

static void OneTabRemoveGroup(TabGroup* group) {
    for (MainWindow* w : gWindows) {
        if (w->syncedTabGroup == group) {
            w->syncedTabGroup = nullptr;
        }
    }
    VecRemove(*gSettings->tabGroups, group);
    FreeTabGroup(group);
}

// drops the group too when it was its last file
static void OneTabRemoveFile(TabGroup* group, int idx) {
    TabFile* tf = (*group->tabFiles)[idx];
    VecRemoveAt(*group->tabFiles, idx);
    str::Free(tf->path);
    free(tf);
    if (len(*group->tabFiles) == 0) {
        OneTabRemoveGroup(group);
    }
}

static void OneTabNotFound(MainWindow* win, Str path) {
    NotificationCreateArgs args;
    args.win = win;
    args.hwndParent = win->hwndCanvas;
    args.warning = true;
    args.plainText = true;
    args.timeoutMs = 6000;
    args.msg = fmt("ファイルが見つからないので、一覧に残しました: %s", path);
    ShowNotification(args);
}

static void OneTabOpenOne(MainWindow* win, TabGroup* group, int idx) {
    TempStr path = str::DupTemp((*group->tabFiles)[idx]->path);
    if (!file::Exists(path)) {
        OneTabNotFound(win, path);
        return;
    }
    if (!group->autoSync) {
        OneTabRemoveFile(group, idx);
        SaveSettingsNow();
    }
    OneTabRefresh();
    HomePageOpenFile(win, path);
}

static void OneTabRestoreAll(MainWindow* win, TabGroup* group) {
    StrVec toOpen;
    TempStr missing;
    bool autoSync = group->autoSync;
    for (TabFile* tf : *group->tabFiles) {
        if (file::Exists(tf->path)) {
            toOpen.Append(tf->path);
        } else {
            missing = str::DupTemp(tf->path);
        }
    }
    if (!autoSync) {
        if (len(missing) == 0) {
            OneTabRemoveGroup(group);
        } else {
            for (int i = len(*group->tabFiles) - 1; i >= 0; i--) {
                if (file::Exists((*group->tabFiles)[i]->path)) {
                    // never the last file: the missing one stays
                    OneTabRemoveFile(group, i);
                }
            }
        }
        SaveSettingsNow();
    }
    for (Str path : toOpen) {
        if (!IsMainWindowValid(win)) {
            return;
        }
        LoadArgs args(path, win);
        LoadDocument(&args);
    }
    OneTabRefresh();
    if (len(missing) > 0 && IsMainWindowValid(win)) {
        OneTabNotFound(win, missing);
    }
}

static void OneTabRun(MainWindow* win, const OneTabItem& it) {
    if (it.act == OneTabAct::ShowRecent || it.act == OneTabAct::ShowList) {
        gOneTabWantList = it.act == OneTabAct::ShowList;
        gOneTabScrollY = 0;
        ClearHomeLayoutCache(win);
        OneTabRefresh();
        return;
    }
    TabGroup* group = OneTabGroupAt(it.group);
    if (!group) {
        return;
    }
    bool validFile = it.file >= 0 && it.file < OneTabFileCount(group);
    if (it.act == OneTabAct::RestoreAll) {
        OneTabRestoreAll(win, group);
    } else if (it.act == OneTabAct::Open && validFile) {
        OneTabOpenOne(win, group, it.file);
    } else if (it.act == OneTabAct::Remove && validFile) {
        OneTabRemoveFile(group, it.file);
        SaveSettingsNow();
        OneTabRefresh();
    } else if (it.act == OneTabAct::DeleteAll) {
        TempStr msg = fmt("この %d 個のタブを一覧から消しますか？\nPDFのファイルは消えません。", OneTabFileCount(group));
        if (MsgBox(win->hwndFrame, msg, kOneTabDeleteAll, MB_YESNO | MB_ICONQUESTION | MB_DEFBUTTON2) != IDYES) {
            return;
        }
        if (OneTabGroupIsAlive(group)) {
            OneTabRemoveGroup(group);
            SaveSettingsNow();
        }
        OneTabRefresh();
    }
}

static bool OneTabOnMessage(MainWindow* win, UINT msg, LPARAM lp, LRESULT& res) {
    if (!OneTabIsShown(win) && OneTabPillRect(win).IsEmpty()) {
        return false;
    }
    res = 0;
    if (msg == WM_MOUSELEAVE) {
        if (gOneTabHoverAct != OneTabAct::None) {
            gOneTabHoverAct = OneTabAct::None;
            win->DeleteToolTip();
            HwndInvalidate(win->hwndCanvas);
        }
        return false;
    }
    if (msg == WM_SETCURSOR) {
        if (OneTabItemAt(win, HwndGetCursorPos(win->hwndCanvas)).act == OneTabAct::None) {
            return false;
        }
        SetCursorCached(IDC_HAND);
        res = TRUE;
        return true;
    }
    if (msg != WM_MOUSEMOVE && msg != WM_LBUTTONDOWN && msg != WM_LBUTTONUP && msg != WM_LBUTTONDBLCLK) {
        return false;
    }
    Point pt{GET_X_LPARAM(lp), GET_Y_LPARAM(lp)};
    OneTabItem it = OneTabItemAt(win, pt);
    if (msg == WM_MOUSEMOVE) {
        if (it.act != gOneTabHoverAct || it.group != gOneTabHoverGroup || it.file != gOneTabHoverFile) {
            gOneTabHoverAct = it.act;
            gOneTabHoverGroup = it.group;
            gOneTabHoverFile = it.file;
            HwndInvalidate(win->hwndCanvas);
            // two files can have the same name: show where it is
            if (it.act == OneTabAct::Open && GetForegroundWindow() == win->hwndFrame) {
                // to the right, so it doesn't cover the next name; below a name
                // so long that it would be pushed back over it
                Str path = (*OneTabGroupAt(it.group)->tabFiles)[it.file]->path;
                Point at{it.rc.x + it.rc.dx + DpiScale(12), it.rc.y};
                if (at.x + PlatformFontMeasureText(GetAppFont(), path).dx > HwndClientRect(win->hwndCanvas).dx) {
                    at = {it.rc.x, it.rc.y + it.rc.dy + DpiScale(2)};
                }
                win->ShowToolTipAt(path, it.rc, HwndClientToScreen(win->hwndCanvas, at));
            } else {
                win->DeleteToolTip();
            }
        }
        // false: the canvas still has to ask for WM_MOUSELEAVE
        return false;
    }
    if (it.act == OneTabAct::None) {
        return false;
    }
    // runs on button up when it went down on the same thing. The press of a
    // double click counts too, so a quick second click is not lost
    static OneTabItem pressed;
    if (msg != WM_LBUTTONUP) {
        pressed = it;
        HwndSetFocus(win->hwndFrame);
        return true;
    }
    bool same = pressed.act == it.act && pressed.group == it.group && pressed.file == it.file;
    pressed = {};
    if (same) {
        OneTabRun(win, it);
    }
    return true;
}

static TempStr OneTabNowTemp() {
    SYSTEMTIME st{};
    GetLocalTime(&st);
    return fmt("%d/%02d/%02d %02d:%02d", (int)st.wYear, (int)st.wMonth, (int)st.wDay, (int)st.wHour, (int)st.wMinute);
}

static void OneTabShowList(MainWindow* win) {
    gOneTabWantList = true;
    gOneTabScrollY = 0;
    if (!win->IsCurrentTabAbout()) {
        GoToHomeTab(win);
    }
    OneTabRefresh();
}

void OneTabCommand(MainWindow* win) {
    if (!win || win->isBeingClosed || !HasPermission(Perm::SavePreferences | Perm::DiskAccess)) {
        return;
    }
    if (!HasOpenedDocuments(win)) {
        if (OneTabTotal() == 0) {
            ShowTemporaryNotification(win, StrL("しまったタブはまだありません"));
            return;
        }
        OneTabShowList(win);
        return;
    }

    // Ask about unsaved annotations first: a Cancel must leave everything as it
    // was, and "save to a new PDF" changes the path the list has to remember
    Vec<WindowTab*> tabs;
    for (WindowTab* t : win->Tabs()) {
        VecAppend(tabs, t);
    }
    for (WindowTab* t : tabs) {
        if (win->GetTabIdx(t) < 0) {
            continue;
        }
        bool ok = MaybeSaveAnnotations(t);
        if (!IsMainWindowValid(win)) {
            return;
        }
        if (!ok) {
            for (WindowTab* t2 : win->Tabs()) {
                t2->askedToSaveAnnotations = false;
            }
            return;
        }
    }

    auto* group = AllocStruct<TabGroup>();
    group->name = str::Dup(OneTabNowTemp());
    SetTabGroupFiles(group, win);
    if (OneTabFileCount(group) == 0) {
        FreeTabGroup(group);
        return;
    }
    if (!gSettings->tabGroups) {
        gSettings->tabGroups = new Vec<TabGroup*>();
    }
    VecInsertAt(*gSettings->tabGroups, 0, group);
    // closing the tabs must not empty a group this window was synced with
    win->syncedTabGroup = nullptr;
    // on disk before anything is closed
    SaveSettingsNow();

    gOneTabWantList = true;
    gOneTabScrollY = 0;
    CloseAllTabs(win);
    if (!IsMainWindowValid(win)) {
        if (len(gWindows) == 0) {
            return;
        }
        win = gWindows[0];
    }
    OneTabShowList(win);
}
