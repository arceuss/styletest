/* Win32 control gallery - frame window, tab pages and global state.
   Targets comctl32 version 6 on Windows XP through Windows 11. */

#include "app.h"
#include <windowsx.h>
#include <objbase.h>
#include <wchar.h>


HINSTANCE g_hInst;
HWND      g_hMain;

static HWND  g_hTab;
static HWND  g_hStatus;
static HWND  g_pages[PAGE_COUNT];
static int   g_curPage;
static SIZE  g_minSize;

static BOOL  g_classic;
static BOOL  g_explorer;
static BOOL  g_animate;
static BOOL  g_disabled;
static BOOL  g_showStatus = TRUE;

/* marks the controls that were enabled when the gallery started, so that
   "restore" does not enable the ones that are meant to look disabled */
#define PROP_ENABLED L"styletest.enabled"

static const struct PageInfo {
    int             id;
    DLGPROC         proc;
    const wchar_t  *tab;
    const wchar_t  *hint;
} kPages[PAGE_COUNT] = {
    { IDD_PAGE_BUTTONS, PageButtonsProc, L"Buttons",
      L"Push buttons, check boxes, radio buttons, group boxes, static frames" },
    { IDD_PAGE_TEXT,    PageTextProc,    L"Text && Input",
      L"Statics, edit controls, combo boxes, IP address, hot key, links, scroll bars" },
    { IDD_PAGE_LISTS,   PageListsProc,   L"Lists && Trees",
      L"List boxes, list view in four modes, headers, tree views, tab styles" },
    { IDD_PAGE_RANGE,   PageRangeProc,   L"Progress && Range",
      L"Progress bars, track bars, spin buttons, date pickers, month calendar" },
    { IDD_PAGE_BARS,    PageBarsProc,    L"Bars && Tips",
      L"Rebar, tool bars, status bar, tool tips, popup menus" },
    { IDD_PAGE_DIALOGS, PageDialogsProc, L"Dialogs && Theme",
      L"Message boxes, common dialogs, property sheets, wizards, theme information" },
};

/* ------------------------------------------------------------ helpers */

BOOL HasVistaComctl(void)
{
    static int cached = -1;
    if (cached < 0) {
        cached = 0;
        HMODULE h = GetModuleHandleW(L"comctl32.dll");
        if (h) {
            typedef HRESULT (WINAPI *PFNDGV)(DLLVERSIONINFO *);
            PFNDGV p = (PFNDGV)(void *)GetProcAddress(h, "DllGetVersion");
            if (p) {
                DLLVERSIONINFO dvi;
                ZeroMemory(&dvi, sizeof(dvi));
                dvi.cbSize = sizeof(dvi);
                if (SUCCEEDED(p(&dvi)))
                    cached = (dvi.dwMajorVersion > 6 ||
                              (dvi.dwMajorVersion == 6 && dvi.dwMinorVersion >= 10));
            }
        }
    }
    return cached ? TRUE : FALSE;
}

HFONT DialogFont(HWND hDlg)
{
    return (HFONT)SendMessageW(hDlg, WM_GETFONT, 0, 0);
}

/* LoadImage refuses to build a private copy of an OEM icon (hInst NULL needs
   LR_SHARED, and LR_SHARED ignores cx/cy and hands back the full size one).
   CopyImage with LR_COPYFROMRESOURCE picks the right resource directory
   entry and is available from Windows 95 onwards. */
HICON StockIcon(LPCWSTR name, int cx, int cy)
{
    HICON src = LoadIconW(NULL, name);
    if (!src)
        return NULL;
    HICON out = (HICON)CopyImage(src, IMAGE_ICON, cx, cy, LR_COPYFROMRESOURCE);
    return out ? out : CopyIcon(src);
}

HIMAGELIST StockImageList(int cx, int cy)
{
    static const LPCWSTR kIcons[] = {
        IDI_APPLICATION, IDI_INFORMATION, IDI_WARNING, IDI_ERROR, IDI_QUESTION
    };
    HIMAGELIST il = ImageList_Create(cx, cy, ILC_COLOR32 | ILC_MASK, 5, 0);
    for (int i = 0; i < 5; ++i) {
        HICON ic = StockIcon(kIcons[i], cx, cy);
        if (ic) {
            ImageList_AddIcon(il, ic);
            DestroyIcon(ic);
        }
    }
    return il;
}

void StatusText(int part, const wchar_t *text)
{
    if (g_hStatus)
        SendMessageW(g_hStatus, SB_SETTEXTW, (WPARAM)part, (LPARAM)text);
}

/* ------------------------------------------------- enable / theme state */

static BOOL CALLBACK MarkEnabled(HWND hwnd, LPARAM)
{
    for (int i = 0; i < PAGE_COUNT; ++i)
        if (hwnd == g_pages[i])
            return TRUE;
    if (hwnd == g_hTab || hwnd == g_hStatus)
        return TRUE;

    int id = GetDlgCtrlID(hwnd);
    if (id == IDC_B_DISABLE_ALL || id == IDC_B_RESTORE_ALL)
        return TRUE;

    if (IsWindowEnabled(hwnd))
        SetPropW(hwnd, PROP_ENABLED, (HANDLE)(UINT_PTR)1);
    return TRUE;
}

static BOOL CALLBACK EnableMarked(HWND hwnd, LPARAM lp)
{
    if (GetPropW(hwnd, PROP_ENABLED))
        EnableWindow(hwnd, !(BOOL)lp);
    return TRUE;
}

static void ApplyDisableAll(BOOL disable)
{
    g_disabled = disable;
    EnumChildWindows(g_hMain, EnableMarked, (LPARAM)disable);

    CheckMenuItem(GetMenu(g_hMain), IDM_TEST_DISABLEALL,
                  MF_BYCOMMAND | (disable ? MF_CHECKED : MF_UNCHECKED));
}

static BOOL CALLBACK ThemeChild(HWND hwnd, LPARAM lp)
{
    BOOL classic = (BOOL)lp;
    SetWindowTheme(hwnd, classic ? L"" : NULL, classic ? L"" : NULL);
    InvalidateRect(hwnd, NULL, TRUE);
    return TRUE;
}

static void ApplyClassic(BOOL classic)
{
    g_classic = classic;
    EnumChildWindows(g_hMain, ThemeChild, (LPARAM)classic);
    SetWindowTheme(g_hTab, classic ? L"" : NULL, classic ? L"" : NULL);

    HMENU m = GetMenu(g_hMain);
    CheckMenuRadioItem(m, IDM_VIEW_THEMED, IDM_VIEW_CLASSIC,
                       classic ? IDM_VIEW_CLASSIC : IDM_VIEW_THEMED, MF_BYCOMMAND);
    /* re-apply the explorer class, SetWindowTheme above cleared it */
    if (!classic && g_explorer)
        ApplyExplorerTheme(TRUE);
    InvalidateRect(g_hMain, NULL, TRUE);
}

static BOOL CALLBACK ExplorerChild(HWND hwnd, LPARAM lp)
{
    wchar_t cls[64];
    if (!GetClassNameW(hwnd, cls, 64))
        return TRUE;
    if (lstrcmpiW(cls, WC_LISTVIEWW) == 0 || lstrcmpiW(cls, WC_TREEVIEWW) == 0) {
        SetWindowTheme(hwnd, lp ? L"Explorer" : NULL, NULL);
        InvalidateRect(hwnd, NULL, TRUE);
    }
    return TRUE;
}

void ApplyExplorerTheme(BOOL on)
{
    g_explorer = on;
    EnumChildWindows(g_hMain, ExplorerChild, (LPARAM)on);
    CheckMenuItem(GetMenu(g_hMain), IDM_VIEW_EXPLORER,
                  MF_BYCOMMAND | (on ? MF_CHECKED : MF_UNCHECKED));
    for (int i = 0; i < PAGE_COUNT; ++i)
        if (g_pages[i])
            CheckDlgButton(g_pages[i], IDC_L_CHK_EXPLORER, on ? BST_CHECKED : BST_UNCHECKED);
}

/* --------------------------------------------------------------- layout */

static void LayoutMain(HWND hDlg)
{
    RECT rcClient;
    GetClientRect(hDlg, &rcClient);

    int statusH = 0;
    if (g_hStatus && g_showStatus) {
        RECT rs;
        SendMessageW(g_hStatus, WM_SIZE, 0, 0);
        GetWindowRect(g_hStatus, &rs);
        statusH = rs.bottom - rs.top;
    }

    RECT rcMargin = { 4, 4, 4, 4 };
    MapDialogRect(hDlg, &rcMargin);
    const int m = rcMargin.left;

    RECT rcTab;
    rcTab.left   = m;
    rcTab.top    = m;
    rcTab.right  = rcClient.right - m;
    rcTab.bottom = rcClient.bottom - statusH - m;
    if (rcTab.right < rcTab.left + 32)  rcTab.right = rcTab.left + 32;
    if (rcTab.bottom < rcTab.top + 32)  rcTab.bottom = rcTab.top + 32;

    SetWindowPos(g_hTab, NULL, rcTab.left, rcTab.top,
                 rcTab.right - rcTab.left, rcTab.bottom - rcTab.top,
                 SWP_NOZORDER | SWP_NOACTIVATE);

    RECT rcPage = rcTab;
    TabCtrl_AdjustRect(g_hTab, FALSE, &rcPage);
    for (int i = 0; i < PAGE_COUNT; ++i)
        if (g_pages[i])
            SetWindowPos(g_pages[i], NULL, rcPage.left, rcPage.top,
                         rcPage.right - rcPage.left, rcPage.bottom - rcPage.top,
                         SWP_NOZORDER | SWP_NOACTIVATE);

    if (g_pages[g_curPage])
        RedrawWindow(g_pages[g_curPage], NULL, NULL,
                     RDW_ERASE | RDW_INVALIDATE | RDW_ALLCHILDREN);
}

static void SelectPage(int index)
{
    if (index < 0 || index >= PAGE_COUNT || !g_pages[index])
        return;

    /* the pages are siblings stacked on the same rectangle, so the outgoing
       one has to be hidden before the incoming one is raised and repainted */
    for (int i = 0; i < PAGE_COUNT; ++i)
        if (i != index && g_pages[i])
            ShowWindow(g_pages[i], SW_HIDE);

    g_curPage = index;
    SetWindowPos(g_pages[index], HWND_TOP, 0, 0, 0, 0,
                 SWP_NOMOVE | SWP_NOSIZE | SWP_NOACTIVATE | SWP_SHOWWINDOW);
    RedrawWindow(g_pages[index], NULL, NULL,
                 RDW_ERASE | RDW_INVALIDATE | RDW_ALLCHILDREN | RDW_UPDATENOW);

    TabCtrl_SetCurSel(g_hTab, index);
    StatusText(0, kPages[index].hint);
}

/* ------------------------------------------------------------ menu work */

static void UpdateStatusTheme(void)
{
    wchar_t file[MAX_PATH] = L"", color[64] = L"", size[64] = L"";
    wchar_t line[MAX_PATH + 160];

    if (IsThemeActive() &&
        SUCCEEDED(GetCurrentThemeName(file, MAX_PATH, color, 64, size, 64))) {
        const wchar_t *leaf = wcsrchr(file, L'\\');
        wsprintfW(line, L"%s  (%s / %s)", leaf ? leaf + 1 : file, color, size);
    } else {
        lstrcpyW(line, L"classic - no visual style");
    }
    StatusText(1, line);

    wsprintfW(line, L"comctl32 %s", HasVistaComctl() ? L"6.10+" : L"6.00");
    StatusText(2, line);
}

static void ShowContextMenu(HWND hDlg, int x, int y)
{
    HMENU bar = LoadMenuW(g_hInst, MAKEINTRESOURCEW(IDR_MENU_CONTEXT));
    if (!bar)
        return;
    HMENU pop = GetSubMenu(bar, 0);
    CheckMenuRadioItem(pop, IDM_CTX_RADIO_1, IDM_CTX_RADIO_2,
                       IDM_CTX_RADIO_1, MF_BYCOMMAND);
    SetMenuDefaultItem(pop, IDM_EDIT_COPY, FALSE);
    if (x == -1 && y == -1) {
        RECT rc;
        GetWindowRect(hDlg, &rc);
        x = rc.left + 40;
        y = rc.top + 80;
    }
    TrackPopupMenu(pop, TPM_LEFTALIGN | TPM_RIGHTBUTTON, x, y, 0, hDlg, NULL);
    DestroyMenu(bar);
}

static void ToggleAnimation(BOOL on)
{
    g_animate = on;
    CheckMenuItem(GetMenu(g_hMain), IDM_TEST_ANIMATE,
                  MF_BYCOMMAND | (on ? MF_CHECKED : MF_UNCHECKED));
    if (on)
        SetTimer(g_hMain, 1, 120, NULL);
    else
        KillTimer(g_hMain, 1);
    if (!on)
        SendMessageW(g_pages[3], WM_APP_TICK, FALSE, 0);
}

static void ToggleStatusBar(BOOL on)
{
    g_showStatus = on;
    ShowWindow(g_hStatus, on ? SW_SHOW : SW_HIDE);
    CheckMenuItem(GetMenu(g_hMain), IDM_VIEW_STATUSBAR,
                  MF_BYCOMMAND | (on ? MF_CHECKED : MF_UNCHECKED));
    LayoutMain(g_hMain);
}

static void ForwardEditCommand(UINT msg)
{
    HWND focus = GetFocus();
    if (focus)
        SendMessageW(focus, msg, 0, 0);
}

static BOOL OnCommand(HWND hDlg, int id)
{
    switch (id) {
    case IDM_FILE_EXIT:
        DestroyWindow(hDlg);
        return TRUE;

    case IDM_FILE_OPEN:
    case IDM_FILE_SAVE:
        SelectPage(5);
        SendMessageW(g_pages[5], WM_COMMAND,
                     MAKEWPARAM(id == IDM_FILE_OPEN ? IDC_D_CD_OPEN : IDC_D_CD_SAVE,
                                BN_CLICKED), 0);
        return TRUE;

    case IDM_EDIT_CUT:      ForwardEditCommand(WM_CUT);   return TRUE;
    case IDM_EDIT_COPY:     ForwardEditCommand(WM_COPY);  return TRUE;
    case IDM_EDIT_PASTE:    ForwardEditCommand(WM_PASTE); return TRUE;
    case IDM_EDIT_SELALL:
        if (GetFocus())
            SendMessageW(GetFocus(), EM_SETSEL, 0, -1);
        return TRUE;

    case IDM_VIEW_THEMED:   ApplyClassic(FALSE); UpdateStatusTheme(); return TRUE;
    case IDM_VIEW_CLASSIC:  ApplyClassic(TRUE);  UpdateStatusTheme(); return TRUE;
    case IDM_VIEW_EXPLORER: ApplyExplorerTheme(!g_explorer); return TRUE;
    case IDM_VIEW_STATUSBAR:ToggleStatusBar(!g_showStatus); return TRUE;

    case IDC_B_DISABLE_ALL: ApplyDisableAll(TRUE);  return TRUE;
    case IDC_B_RESTORE_ALL: ApplyDisableAll(FALSE); return TRUE;
    case IDM_TEST_DISABLEALL: ApplyDisableAll(!g_disabled); return TRUE;
    case IDM_TEST_ANIMATE:  ToggleAnimation(!g_animate); return TRUE;
    case IDM_TEST_THEMECHANGED:
        BroadcastThemeChanged();
        UpdateStatusTheme();
        return TRUE;

    case IDM_HELP_THEMEINFO:
        SelectPage(5);
        SendMessageW(g_pages[5], WM_COMMAND, MAKEWPARAM(IDC_D_REFRESH, BN_CLICKED), 0);
        return TRUE;

    case IDM_HELP_ABOUT:
        ShowAboutDialog(hDlg);
        return TRUE;

    case IDM_CTX_CHECKED:
    case IDM_CTX_DISABLED:
    case IDM_CTX_RADIO_1:
    case IDM_CTX_RADIO_2:
    case IDM_CTX_SUB_1:
    case IDM_CTX_SUB_2:
    case IDM_FILE_RECENT_1:
    case IDM_FILE_RECENT_2:
    case IDM_FILE_RECENT_3:
        return TRUE;
    }
    return FALSE;
}

/* ---------------------------------------------------------- main dialog */

static INT_PTR CALLBACK MainDlgProc(HWND hDlg, UINT msg, WPARAM wp, LPARAM lp)
{
    switch (msg) {
    case WM_INITDIALOG: {
        g_hMain = hDlg;
        g_hTab  = GetDlgItem(hDlg, IDC_TAB);

        RECT rw;
        GetWindowRect(hDlg, &rw);
        g_minSize.cx = rw.right - rw.left;
        g_minSize.cy = rw.bottom - rw.top;

        g_hStatus = CreateWindowExW(0, STATUSCLASSNAMEW, NULL,
                                    WS_CHILD | WS_VISIBLE | SBARS_SIZEGRIP |
                                    SBARS_TOOLTIPS,
                                    0, 0, 0, 0, hDlg,
                                    (HMENU)(UINT_PTR)IDC_STATUSBAR, g_hInst, NULL);
        SendMessageW(g_hStatus, WM_SETFONT, (WPARAM)DialogFont(hDlg), TRUE);
        {
            int parts[3] = { 340, 620, -1 };
            SendMessageW(g_hStatus, SB_SETPARTS, 3, (LPARAM)parts);
        }

        for (int i = 0; i < PAGE_COUNT; ++i) {
            TCITEMW ti;
            ZeroMemory(&ti, sizeof(ti));
            ti.mask    = TCIF_TEXT;
            ti.pszText = (LPWSTR)kPages[i].tab;
            TabCtrl_InsertItem(g_hTab, i, &ti);

            g_pages[i] = CreateDialogParamW(g_hInst,
                                            MAKEINTRESOURCEW(kPages[i].id),
                                            hDlg, kPages[i].proc, 0);
        }

        LayoutMain(hDlg);
        SelectPage(0);
        UpdateStatusTheme();

        EnumChildWindows(hDlg, MarkEnabled, 0);
        return TRUE;
    }

    case WM_SIZE:
        if (wp != SIZE_MINIMIZED)
            LayoutMain(hDlg);
        return TRUE;

    case WM_GETMINMAXINFO: {
        MINMAXINFO *mmi = (MINMAXINFO *)lp;
        if (g_minSize.cx) {
            mmi->ptMinTrackSize.x = g_minSize.cx;
            mmi->ptMinTrackSize.y = g_minSize.cy;
        }
        return TRUE;
    }

    case WM_TIMER:
        if (wp == 1)
            SendMessageW(g_pages[3], WM_APP_TICK, TRUE, 0);
        return TRUE;

    case WM_CONTEXTMENU:
        ShowContextMenu(hDlg, GET_X_LPARAM(lp), GET_Y_LPARAM(lp));
        return TRUE;

    case WM_NOTIFY: {
        NMHDR *nm = (NMHDR *)lp;
        if (nm->hwndFrom == g_hTab && nm->code == TCN_SELCHANGE) {
            SelectPage(TabCtrl_GetCurSel(g_hTab));
            return TRUE;
        }
        return FALSE;
    }

    case WM_THEMECHANGED:
    case WM_SYSCOLORCHANGE:
        UpdateStatusTheme();
        return FALSE;

    case WM_COMMAND:
        if (LOWORD(wp) == IDCANCEL)      /* Esc must not close the gallery */
            return TRUE;
        return OnCommand(hDlg, LOWORD(wp));

    case WM_CLOSE:
        DestroyWindow(hDlg);
        return TRUE;

    case WM_DESTROY:
        PostQuitMessage(0);
        return TRUE;
    }
    return FALSE;
}

/* --------------------------------------------------------------- startup */

int WINAPI wWinMain(HINSTANCE hInst, HINSTANCE, PWSTR, int nShow)
{
    g_hInst = hInst;

    INITCOMMONCONTROLSEX icc;
    icc.dwSize = sizeof(icc);
    icc.dwICC  = ICC_WIN95_CLASSES | ICC_BAR_CLASSES | ICC_COOL_CLASSES |
                 ICC_DATE_CLASSES  | ICC_USEREX_CLASSES | ICC_INTERNET_CLASSES |
                 ICC_PAGESCROLLER_CLASS | ICC_LINK_CLASS | ICC_STANDARD_CLASSES;
    if (!InitCommonControlsEx(&icc)) {
        /* comctl32 5.x fallback path: the manifest did not take effect */
        icc.dwICC = ICC_WIN95_CLASSES | ICC_BAR_CLASSES | ICC_DATE_CLASSES;
        InitCommonControlsEx(&icc);
    }
    OleInitialize(NULL);

    HWND dlg = CreateDialogParamW(hInst, MAKEINTRESOURCEW(IDD_MAIN),
                                  NULL, MainDlgProc, 0);
    if (!dlg) {
        MessageBoxW(NULL, L"Could not create the main dialog.", L"Control Gallery",
                    MB_ICONERROR);
        return 1;
    }
    ShowWindow(dlg, nShow);
    UpdateWindow(dlg);

    MSG msg;
    while (GetMessageW(&msg, NULL, 0, 0) > 0) {
        if (!IsDialogMessageW(dlg, &msg)) {
            TranslateMessage(&msg);
            DispatchMessageW(&msg);
        }
    }
    OleUninitialize();
    return (int)msg.wParam;
}
