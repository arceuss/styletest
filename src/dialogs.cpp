/* Page 6 plus every window that this program can put on screen:
   message boxes, common dialogs, property sheets, wizards, a task dialog
   and a tool window. */

#include "app.h"
#include <commdlg.h>
#include <shlobj.h>
#include <shellapi.h>

#ifdef PROPSHEETPAGEW_V1_SIZE
#  define PSP_SIZE PROPSHEETPAGEW_V1_SIZE
#else
#  define PSP_SIZE sizeof(PROPSHEETPAGEW)
#endif
#ifdef PROPSHEETHEADERW_V1_SIZE
#  define PSH_SIZE PROPSHEETHEADERW_V1_SIZE
#else
#  define PSH_SIZE sizeof(PROPSHEETHEADERW)
#endif

/* --------------------------------------------------------- theme report */

static void AppendLine(wchar_t *buf, size_t cap, const wchar_t *fmt, ...)
{
    wchar_t line[512];
    va_list ap;
    va_start(ap, fmt);
    wvsprintfW(line, fmt, ap);
    va_end(ap);

    size_t used = lstrlenW(buf);
    size_t add  = lstrlenW(line);
    if (used + add + 3 >= cap)
        return;
    lstrcatW(buf, line);
    lstrcatW(buf, L"\r\n");
}

static void OsVersion(OSVERSIONINFOW *osv)
{
    ZeroMemory(osv, sizeof(*osv));
    osv->dwOSVersionInfoSize = sizeof(*osv);

    HMODULE nt = GetModuleHandleW(L"ntdll.dll");
    typedef LONG (WINAPI *PFNRTLGV)(OSVERSIONINFOW *);
    PFNRTLGV p = nt ? (PFNRTLGV)(void *)GetProcAddress(nt, "RtlGetVersion") : NULL;
    if (p && p(osv) == 0)
        return;
    GetVersionExW(osv);
}

/* dwmapi.dll does not exist before Windows Vista, so it must not be imported */
static const wchar_t *DwmComposition(void)
{
    HMODULE dwm = LoadLibraryW(L"dwmapi.dll");
    if (!dwm)
        return L"unavailable (pre-Vista)";

    typedef HRESULT (WINAPI *PFNDICE)(BOOL *);
    PFNDICE p = (PFNDICE)(void *)GetProcAddress(dwm, "DwmIsCompositionEnabled");
    BOOL on = FALSE;
    const wchar_t *text = L"unavailable";
    if (p && SUCCEEDED(p(&on)))
        text = on ? L"enabled" : L"disabled";
    FreeLibrary(dwm);
    return text;
}

static void FillThemeInfo(HWND hEdit)
{
    static wchar_t buf[4096];
    buf[0] = 0;

    OSVERSIONINFOW osv;
    OsVersion(&osv);
    AppendLine(buf, 4096, L"Windows %u.%u build %u  %s",
               (unsigned)osv.dwMajorVersion, (unsigned)osv.dwMinorVersion,
               (unsigned)osv.dwBuildNumber, osv.szCSDVersion);

    DLLVERSIONINFO dvi;
    ZeroMemory(&dvi, sizeof(dvi));
    dvi.cbSize = sizeof(dvi);
    HMODULE cc = GetModuleHandleW(L"comctl32.dll");
    typedef HRESULT (WINAPI *PFNDGV)(DLLVERSIONINFO *);
    PFNDGV dgv = cc ? (PFNDGV)(void *)GetProcAddress(cc, "DllGetVersion") : NULL;
    if (dgv && SUCCEEDED(dgv(&dvi)))
        AppendLine(buf, 4096, L"comctl32.dll %u.%u build %u%s",
                   (unsigned)dvi.dwMajorVersion, (unsigned)dvi.dwMinorVersion,
                   (unsigned)dvi.dwBuildNumber,
                   dvi.dwMajorVersion >= 6 ? L"   (version 6 side-by-side assembly active)"
                                           : L"   (WARNING: version 5 - the manifest did not apply)");

    AppendLine(buf, 4096, L"");
    AppendLine(buf, 4096, L"IsThemeActive        %s", IsThemeActive() ? L"yes" : L"no");
    AppendLine(buf, 4096, L"IsAppThemed          %s", IsAppThemed() ? L"yes" : L"no");
    AppendLine(buf, 4096, L"DWM composition      %s", DwmComposition());

    wchar_t file[MAX_PATH] = L"", color[128] = L"", size[128] = L"";
    if (SUCCEEDED(GetCurrentThemeName(file, MAX_PATH, color, 128, size, 128))) {
        AppendLine(buf, 4096, L"");
        AppendLine(buf, 4096, L"msstyles   %s", file);
        AppendLine(buf, 4096, L"colour     %s", color);
        AppendLine(buf, 4096, L"size       %s", size);
    } else {
        AppendLine(buf, 4096, L"");
        AppendLine(buf, 4096, L"No visual style is loaded (classic appearance).");
    }

    AppendLine(buf, 4096, L"");
    HDC dc = GetDC(NULL);
    AppendLine(buf, 4096, L"Screen DPI           %d x %d",
               GetDeviceCaps(dc, LOGPIXELSX), GetDeviceCaps(dc, LOGPIXELSY));
    ReleaseDC(NULL, dc);

    static const struct { int sm; const wchar_t *name; } metrics[] = {
        { SM_CXVSCROLL,      L"SM_CXVSCROLL" },
        { SM_CYHSCROLL,      L"SM_CYHSCROLL" },
        { SM_CYCAPTION,      L"SM_CYCAPTION" },
        { SM_CYSMCAPTION,    L"SM_CYSMCAPTION" },
        { SM_CYMENU,         L"SM_CYMENU" },
        { SM_CXSIZEFRAME,    L"SM_CXSIZEFRAME" },
        { SM_CXEDGE,         L"SM_CXEDGE" },
        { SM_CXSMICON,       L"SM_CXSMICON" },
    };
    wchar_t row[256];
    row[0] = 0;
    for (int i = 0; i < 8; ++i) {
        wchar_t cell[64];
        wsprintfW(cell, L"%s %d   ", metrics[i].name, GetSystemMetrics(metrics[i].sm));
        lstrcatW(row, cell);
        if (i % 3 == 2 || i == 7) {
            AppendLine(buf, 4096, L"%s", row);
            row[0] = 0;
        }
    }

    SetWindowTextW(hEdit, buf);
}

void BroadcastThemeChanged(void)
{
    DWORD_PTR res = 0;
    SendMessageTimeoutW(HWND_BROADCAST, WM_THEMECHANGED, 0, 0,
                        SMTO_ABORTIFHUNG | SMTO_NORMAL, 500, &res);
    SendMessageTimeoutW(HWND_BROADCAST, WM_SYSCOLORCHANGE, 0, 0,
                        SMTO_ABORTIFHUNG | SMTO_NORMAL, 500, &res);
}

void OpenThemesFolder(void)
{
    wchar_t path[MAX_PATH];
    UINT n = GetWindowsDirectoryW(path, MAX_PATH);
    if (!n || n >= MAX_PATH - 24)
        return;
    lstrcatW(path, L"\\Resources\\Themes");
    ShellExecuteW(NULL, L"open", path, NULL, NULL, SW_SHOWNORMAL);
}

/* ------------------------------------------------------------- about box */

static INT_PTR CALLBACK AboutProc(HWND hDlg, UINT msg, WPARAM wp, LPARAM lp)
{
    switch (msg) {
    case WM_INITDIALOG:
        return TRUE;
    case WM_NOTIFY: {
        NMHDR *nm = (NMHDR *)lp;
        if (nm->idFrom == IDC_A_LINK && (nm->code == NM_CLICK || nm->code == NM_RETURN)) {
            OpenThemesFolder();
            return TRUE;
        }
        return FALSE;
    }
    case WM_COMMAND:
        if (LOWORD(wp) == IDOK || LOWORD(wp) == IDCANCEL) {
            EndDialog(hDlg, LOWORD(wp));
            return TRUE;
        }
        return FALSE;
    }
    return FALSE;
}

void ShowAboutDialog(HWND owner)
{
    DialogBoxParamW(g_hInst, MAKEINTRESOURCEW(IDD_ABOUT), owner, AboutProc, 0);
}

/* --------------------------------------------------------- modal dialogs */

static INT_PTR CALLBACK ModalProc(HWND hDlg, UINT msg, WPARAM wp, LPARAM lp)
{
    switch (msg) {
    case WM_INITDIALOG: {
        static const wchar_t *items[] = {
            L"Aero", L"Luna Blue", L"Royale", L"Windows Classic"
        };
        for (int i = 0; i < 4; ++i)
            SendDlgItemMessageW(hDlg, IDC_M_COMBO, CB_ADDSTRING, 0, (LPARAM)items[i]);
        SendDlgItemMessageW(hDlg, IDC_M_COMBO, CB_SETCURSEL, 0, 0);
        SetDlgItemTextW(hDlg, IDC_M_EDIT, L"Sample text");
        CheckDlgButton(hDlg, IDC_M_CHECK, BST_CHECKED);
        return TRUE;
    }
    case WM_COMMAND:
        if (LOWORD(wp) == IDOK || LOWORD(wp) == IDCANCEL) {
            EndDialog(hDlg, LOWORD(wp));
            return TRUE;
        }
        return FALSE;
    }
    return FALSE;
}

static void LayoutSizeable(HWND hDlg)
{
    RECT rc;
    GetClientRect(hDlg, &rc);

    RECT pad = { 7, 7, 54, 16 };
    MapDialogRect(hDlg, &pad);
    const int m = pad.left, bw = pad.right, bh = pad.bottom;

    HWND lv   = GetDlgItem(hDlg, IDC_M_LIST);
    HWND ok   = GetDlgItem(hDlg, IDOK);
    HWND grip = GetDlgItem(hDlg, IDC_M_GRIP);

    /* The grip owns the bottom right corner of the client area.  The button
       row has to stop at the top of that square, otherwise the button covers
       the corner of the grip and the theme's triangle comes out clipped. */
    const int gs     = GetSystemMetrics(SM_CXVSCROLL);
    const int margin = m > gs ? m : gs;
    const int rowTop = rc.bottom - margin - bh;

    SetWindowPos(lv, NULL, m, m, rc.right - 2 * m, rowTop - 2 * m,
                 SWP_NOZORDER | SWP_NOACTIVATE);
    SetWindowPos(ok, NULL, rc.right - m - bw, rowTop, bw, bh,
                 SWP_NOZORDER | SWP_NOACTIVATE);
    SetWindowPos(grip, NULL, rc.right - gs, rc.bottom - gs, gs, gs,
                 SWP_NOZORDER | SWP_NOACTIVATE);
}

static INT_PTR CALLBACK SizeableProc(HWND hDlg, UINT msg, WPARAM wp, LPARAM lp)
{
    switch (msg) {
    case WM_INITDIALOG: {
        HWND lv = GetDlgItem(hDlg, IDC_M_LIST);
        ListView_SetImageList(lv, StockImageList(16, 16), LVSIL_SMALL);
        ListView_SetExtendedListViewStyle(lv, LVS_EX_FULLROWSELECT | LVS_EX_GRIDLINES);

        static const wchar_t *cols[] = { L"Part", L"State", L"Notes" };
        for (int c = 0; c < 3; ++c) {
            LVCOLUMNW col;
            ZeroMemory(&col, sizeof(col));
            col.mask     = LVCF_TEXT | LVCF_WIDTH | LVCF_SUBITEM;
            col.pszText  = (LPWSTR)cols[c];
            col.cx       = c == 2 ? 200 : 110;
            col.iSubItem = c;
            ListView_InsertColumn(lv, c, &col);
        }
        static const wchar_t *rows[][3] = {
            { L"BUTTON",  L"PUSHBUTTON",  L"Normal, hot, pressed, disabled, default" },
            { L"COMBOBOX",L"DROPDOWN",    L"Border plus the drop-down arrow" },
            { L"SCROLLBAR", L"THUMB",     L"Grippers scale with the track" },
            { L"WINDOW",  L"CAPTION",     L"Active and inactive captions" },
            { L"TAB",     L"TABITEM",     L"Left, middle, right and selected" },
            { L"LISTVIEW",L"LISTITEM",    L"Selected, hot, selected-not-focused" },
        };
        for (int i = 0; i < 6; ++i) {
            LVITEMW it;
            ZeroMemory(&it, sizeof(it));
            it.mask    = LVIF_TEXT | LVIF_IMAGE;
            it.iItem   = i;
            it.pszText = (LPWSTR)rows[i][0];
            it.iImage  = i % 5;
            ListView_InsertItem(lv, &it);
            ListView_SetItemText(lv, i, 1, (LPWSTR)rows[i][1]);
            ListView_SetItemText(lv, i, 2, (LPWSTR)rows[i][2]);
        }
        LayoutSizeable(hDlg);
        return TRUE;
    }
    case WM_SIZE:
        LayoutSizeable(hDlg);
        return TRUE;
    case WM_COMMAND:
        if (LOWORD(wp) == IDOK || LOWORD(wp) == IDCANCEL) {
            EndDialog(hDlg, LOWORD(wp));
            return TRUE;
        }
        return FALSE;
    }
    return FALSE;
}

/* ------------------------------------------------------- property sheets */

static INT_PTR CALLBACK Sheet1Proc(HWND hDlg, UINT msg, WPARAM wp, LPARAM lp)
{
    switch (msg) {
    case WM_INITDIALOG:
        SetDlgItemTextW(hDlg, IDC_P_EDIT, L"Edit control on a property page");
        SendDlgItemMessageW(hDlg, IDC_P_TRACK, TBM_SETRANGE, TRUE, MAKELPARAM(0, 100));
        SendDlgItemMessageW(hDlg, IDC_P_TRACK, TBM_SETTICFREQ, 10, 0);
        SendDlgItemMessageW(hDlg, IDC_P_TRACK, TBM_SETPOS, TRUE, 60);
        return TRUE;
    case WM_COMMAND:
        if (LOWORD(wp) == IDC_M_CHECK)
            PropSheet_Changed(GetParent(hDlg), hDlg);
        return FALSE;
    }
    return FALSE;
}

static INT_PTR CALLBACK Sheet2Proc(HWND hDlg, UINT msg, WPARAM wp, LPARAM lp)
{
    if (msg == WM_INITDIALOG) {
        HWND tv = GetDlgItem(hDlg, IDC_P_TREE);
        TreeView_SetImageList(tv, StockImageList(16, 16), TVSIL_NORMAL);
        static const wchar_t *roots[] = { L"Appearance", L"Metrics", L"Colours" };
        static const wchar_t *kids[]  = { L"Push button", L"Scroll bar", L"Caption" };
        for (int r = 0; r < 3; ++r) {
            TVINSERTSTRUCTW ins;
            ZeroMemory(&ins, sizeof(ins));
            ins.hParent      = TVI_ROOT;
            ins.hInsertAfter = TVI_LAST;
            ins.item.mask    = TVIF_TEXT | TVIF_IMAGE | TVIF_SELECTEDIMAGE;
            ins.item.pszText = (LPWSTR)roots[r];
            ins.item.iImage  = r;
            ins.item.iSelectedImage = r;
            HTREEITEM root = TreeView_InsertItem(tv, &ins);
            for (int k = 0; k < 3; ++k) {
                ins.hParent      = root;
                ins.item.pszText = (LPWSTR)kids[k];
                ins.item.iImage  = (r + k) % 5;
                ins.item.iSelectedImage = ins.item.iImage;
                TreeView_InsertItem(tv, &ins);
            }
            TreeView_Expand(tv, root, TVE_EXPAND);
        }
        return TRUE;
    }
    return FALSE;
}

static INT_PTR CALLBACK Sheet3Proc(HWND hDlg, UINT msg, WPARAM wp, LPARAM lp)
{
    (void)hDlg; (void)msg; (void)wp; (void)lp;
    return FALSE;
}

/* PropertySheet walks a PROPSHEETPAGE array with dwSize as the stride, so an
   array of full structs with a V1 dwSize only ever yields the first page.
   Creating the pages one at a time avoids the trap and keeps the small,
   Windows XP compatible structure size. */
static int MakePages(HPROPSHEETPAGE *out, const int *ids, const DLGPROC *procs,
                     int count, const wchar_t *title)
{
    int n = 0;
    for (int i = 0; i < count; ++i) {
        PROPSHEETPAGEW psp;
        ZeroMemory(&psp, sizeof(psp));
        psp.dwSize      = PSP_SIZE;
        psp.dwFlags     = title ? PSP_USETITLE : PSP_DEFAULT;
        psp.hInstance   = g_hInst;
        psp.pszTemplate = MAKEINTRESOURCEW(ids[i]);
        psp.pfnDlgProc  = procs[i];
        psp.pszTitle    = title;

        HPROPSHEETPAGE h = CreatePropertySheetPageW(&psp);
        if (h)
            out[n++] = h;
    }
    return n;
}

static void ShowPropertySheet(HWND owner)
{
    static const int     ids[]   = { IDD_SHEET_1, IDD_SHEET_2, IDD_SHEET_3 };
    static const DLGPROC procs[] = { Sheet1Proc, Sheet2Proc, Sheet3Proc };

    HPROPSHEETPAGE pages[3];
    int n = MakePages(pages, ids, procs, 3, NULL);

    PROPSHEETHEADERW psh;
    ZeroMemory(&psh, sizeof(psh));
    psh.dwSize     = PSH_SIZE;
    psh.dwFlags    = PSH_DEFAULT;
    psh.hwndParent = owner;
    psh.hInstance  = g_hInst;
    psh.pszCaption = L"Property sheet";
    psh.nPages     = n;
    psh.phpage     = pages;
    PropertySheetW(&psh);
}

/* --------------------------------------------------------------- wizard */

static INT_PTR CALLBACK WizProc(HWND hDlg, UINT msg, WPARAM wp, LPARAM lp)
{
    switch (msg) {
    case WM_INITDIALOG:
        SetDlgItemTextW(hDlg, IDC_W_EDIT, L"Wizard input field");
        SendDlgItemMessageW(hDlg, IDC_W_PROGRESS, PBM_SETMARQUEE, TRUE, 40);
        return TRUE;

    case WM_NOTIFY: {
        NMHDR *nm = (NMHDR *)lp;
        if (nm->code == PSN_SETACTIVE) {
            HWND sheet = GetParent(hDlg);
            int page = (int)(INT_PTR)GetWindowLongPtrW(hDlg, GWLP_USERDATA);
            PropSheet_SetWizButtons(sheet,
                page == 0 ? PSWIZB_NEXT :
                page == 1 ? (PSWIZB_BACK | PSWIZB_NEXT) :
                            (PSWIZB_BACK | PSWIZB_FINISH));
            return TRUE;
        }
        if (nm->code == NM_CLICK || nm->code == NM_RETURN) {
            if (nm->idFrom == IDC_W_LINK) {
                OpenThemesFolder();
                return TRUE;
            }
        }
        return FALSE;
    }
    }
    return FALSE;
}

static INT_PTR CALLBACK WizProc0(HWND h, UINT m, WPARAM w, LPARAM l)
{
    if (m == WM_INITDIALOG)
        SetWindowLongPtrW(h, GWLP_USERDATA, 0);
    return WizProc(h, m, w, l);
}
static INT_PTR CALLBACK WizProc1(HWND h, UINT m, WPARAM w, LPARAM l)
{
    if (m == WM_INITDIALOG)
        SetWindowLongPtrW(h, GWLP_USERDATA, 1);
    return WizProc(h, m, w, l);
}
static INT_PTR CALLBACK WizProc2(HWND h, UINT m, WPARAM w, LPARAM l)
{
    if (m == WM_INITDIALOG)
        SetWindowLongPtrW(h, GWLP_USERDATA, 2);
    return WizProc(h, m, w, l);
}

static void ShowWizard(HWND owner)
{
    static const int     ids[]   = { IDD_WIZ_1, IDD_WIZ_2, IDD_WIZ_3 };
    static const DLGPROC procs[] = { WizProc0, WizProc1, WizProc2 };

    HPROPSHEETPAGE pages[3];
    int n = MakePages(pages, ids, procs, 3, L"Control gallery wizard");

    PROPSHEETHEADERW psh;
    ZeroMemory(&psh, sizeof(psh));
    psh.dwSize     = PSH_SIZE;
    psh.dwFlags    = PSH_WIZARD;
    psh.hwndParent = owner;
    psh.hInstance  = g_hInst;
    psh.pszCaption = L"Control gallery wizard";
    psh.nPages     = n;
    psh.phpage     = pages;
    PropertySheetW(&psh);
}

/* ---------------------------------------------------------- task dialog */

static void ShowTaskDialog(HWND owner)
{
    HMODULE cc = GetModuleHandleW(L"comctl32.dll");
    typedef HRESULT (WINAPI *PFNTDI)(const TASKDIALOGCONFIG *, int *, int *, BOOL *);
    PFNTDI tdi = cc ? (PFNTDI)(void *)GetProcAddress(cc, "TaskDialogIndirect") : NULL;
    if (!tdi) {
        MessageBoxW(owner,
                    L"TaskDialogIndirect is not exported by this comctl32. "
                    L"Task dialogs need version 6.10, which shipped with "
                    L"Windows Vista.",
                    L"Task dialog", MB_ICONINFORMATION);
        return;
    }

    static const TASKDIALOG_BUTTON buttons[] = {
        { 101, L"Command link\nWith a supplementary note" },
        { 102, L"Second command link\nAnother note" },
    };

    TASKDIALOGCONFIG cfg;
    ZeroMemory(&cfg, sizeof(cfg));
    cfg.cbSize              = sizeof(cfg);
    cfg.hwndParent          = owner;
    cfg.hInstance           = g_hInst;
    cfg.dwFlags             = TDF_USE_COMMAND_LINKS | TDF_EXPAND_FOOTER_AREA |
                              TDF_SHOW_PROGRESS_BAR;
    cfg.dwCommonButtons     = TDCBF_CANCEL_BUTTON;
    cfg.pszWindowTitle      = L"Task dialog";
    cfg.pszMainIcon         = TD_INFORMATION_ICON;
    cfg.pszMainInstruction  = L"Task dialogs are themed by uxtheme too";
    cfg.pszContent          = L"The header band, the command links, the footer "
                              L"and the progress bar all come from the visual style.";
    cfg.cButtons            = 2;
    cfg.pButtons            = buttons;
    cfg.nDefaultButton      = 101;
    cfg.pszVerificationText = L"Do not show this again";
    cfg.pszExpandedInformation =
        L"Expanded information appears in the footer area when "
        L"TDF_EXPAND_FOOTER_AREA is set.";
    cfg.pszFooterIcon       = TD_WARNING_ICON;
    cfg.pszFooter           = L"Footer text with an icon.";

    int button = 0, radio = 0;
    BOOL verified = FALSE;
    tdi(&cfg, &button, &radio, &verified);
}

/* ---------------------------------------------------------- tool window */

static LRESULT CALLBACK ToolWndProc(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp)
{
    switch (msg) {
    case WM_CREATE: {
        HWND edit = CreateWindowExW(WS_EX_CLIENTEDGE, L"Edit",
                                    L"WS_EX_TOOLWINDOW gives the small caption "
                                    L"that the theme draws from the WINDOW class "
                                    L"small-caption parts.",
                                    WS_CHILD | WS_VISIBLE | ES_MULTILINE |
                                    ES_READONLY | WS_VSCROLL,
                                    0, 0, 0, 0, hwnd, NULL, g_hInst, NULL);
        SendMessageW(edit, WM_SETFONT,
                     (WPARAM)GetStockObject(DEFAULT_GUI_FONT), TRUE);
        return 0;
    }
    case WM_SIZE: {
        HWND edit = GetWindow(hwnd, GW_CHILD);
        if (edit)
            MoveWindow(edit, 8, 8, LOWORD(lp) - 16, HIWORD(lp) - 16, TRUE);
        return 0;
    }
    case WM_KEYDOWN:
        if (wp != VK_ESCAPE)
            break;
        /* fall through */
    case WM_CLOSE:
        DestroyWindow(hwnd);
        return 0;
    }
    return DefWindowProcW(hwnd, msg, wp, lp);
}

static void ShowToolWindow(HWND owner)
{
    static BOOL registered;
    if (!registered) {
        WNDCLASSEXW wc;
        ZeroMemory(&wc, sizeof(wc));
        wc.cbSize        = sizeof(wc);
        wc.lpfnWndProc   = ToolWndProc;
        wc.hInstance     = g_hInst;
        wc.hCursor       = LoadCursorW(NULL, IDC_ARROW);
        wc.hbrBackground = (HBRUSH)(COLOR_BTNFACE + 1);
        wc.lpszClassName = L"StyleTestToolWindow";
        if (!RegisterClassExW(&wc))
            return;
        registered = TRUE;
    }

    RECT rc;
    GetWindowRect(owner, &rc);
    CreateWindowExW(WS_EX_TOOLWINDOW | WS_EX_WINDOWEDGE, L"StyleTestToolWindow",
                    L"Tool window caption",
                    WS_OVERLAPPED | WS_CAPTION | WS_SYSMENU | WS_THICKFRAME |
                    WS_VISIBLE, rc.left + 60, rc.top + 60, 360, 200,
                    owner, NULL, g_hInst, NULL);
}

/* ------------------------------------------------------- common dialogs */

static void DoOpenSave(HWND owner, BOOL save)
{
    wchar_t file[MAX_PATH] = L"";
    OPENFILENAMEW ofn;
    ZeroMemory(&ofn, sizeof(ofn));
    ofn.lStructSize = sizeof(ofn);
    ofn.hwndOwner   = owner;
    ofn.lpstrFilter = L"Visual styles (*.msstyles)\0*.msstyles\0"
                      L"Theme files (*.theme)\0*.theme\0"
                      L"All files (*.*)\0*.*\0";
    ofn.lpstrFile   = file;
    ofn.nMaxFile    = MAX_PATH;
    ofn.lpstrTitle  = save ? L"Save As" : L"Open";
    ofn.Flags       = OFN_EXPLORER | OFN_HIDEREADONLY |
                      (save ? OFN_OVERWRITEPROMPT : OFN_FILEMUSTEXIST);
    ofn.lpstrDefExt = L"msstyles";
    if (save)
        GetSaveFileNameW(&ofn);
    else
        GetOpenFileNameW(&ofn);
}

static void DoChooseColor(HWND owner)
{
    static COLORREF custom[16];
    static BOOL init;
    if (!init) {
        for (int i = 0; i < 16; ++i)
            custom[i] = RGB(255 - i * 16, i * 16, 128);
        init = TRUE;
    }
    CHOOSECOLORW cc;
    ZeroMemory(&cc, sizeof(cc));
    cc.lStructSize  = sizeof(cc);
    cc.hwndOwner    = owner;
    cc.rgbResult    = GetSysColor(COLOR_HIGHLIGHT);
    cc.lpCustColors = custom;
    cc.Flags        = CC_RGBINIT | CC_FULLOPEN | CC_ANYCOLOR;
    ChooseColorW(&cc);
}

static void DoChooseFont(HWND owner)
{
    LOGFONTW lf;
    ZeroMemory(&lf, sizeof(lf));
    HFONT f = (HFONT)SendMessageW(owner, WM_GETFONT, 0, 0);
    if (!f)
        f = (HFONT)GetStockObject(DEFAULT_GUI_FONT);
    GetObjectW(f, sizeof(lf), &lf);

    CHOOSEFONTW cf;
    ZeroMemory(&cf, sizeof(cf));
    cf.lStructSize = sizeof(cf);
    cf.hwndOwner   = owner;
    cf.lpLogFont   = &lf;
    cf.Flags       = CF_SCREENFONTS | CF_INITTOLOGFONTSTRUCT | CF_EFFECTS;
    cf.rgbColors   = GetSysColor(COLOR_WINDOWTEXT);
    ChooseFontW(&cf);
}

static void DoPrint(HWND owner)
{
    PRINTDLGW pd;
    ZeroMemory(&pd, sizeof(pd));
    pd.lStructSize = sizeof(pd);
    pd.hwndOwner   = owner;
    pd.Flags       = PD_RETURNDC | PD_NOSELECTION;
    pd.nCopies     = 1;
    pd.nFromPage   = 1;
    pd.nToPage     = 1;
    pd.nMinPage    = 1;
    pd.nMaxPage    = 10;
    if (PrintDlgW(&pd)) {
        if (pd.hDC)      DeleteDC(pd.hDC);
        if (pd.hDevMode) GlobalFree(pd.hDevMode);
        if (pd.hDevNames)GlobalFree(pd.hDevNames);
    } else if (CommDlgExtendedError() != 0) {
        MessageBoxW(owner, L"The print dialog could not be opened. "
                           L"Is a printer installed?", L"Print", MB_ICONWARNING);
    }
}

static void DoPageSetup(HWND owner)
{
    PAGESETUPDLGW ps;
    ZeroMemory(&ps, sizeof(ps));
    ps.lStructSize = sizeof(ps);
    ps.hwndOwner   = owner;
    ps.Flags       = PSD_MARGINS | PSD_INTHOUSANDTHSOFINCHES;
    ps.rtMargin.left = ps.rtMargin.right = 1000;
    ps.rtMargin.top  = ps.rtMargin.bottom = 1000;
    if (!PageSetupDlgW(&ps) && CommDlgExtendedError() != 0)
        MessageBoxW(owner, L"The page setup dialog could not be opened. "
                           L"Is a printer installed?", L"Page Setup", MB_ICONWARNING);
}

static void DoBrowseFolder(HWND owner)
{
    wchar_t display[MAX_PATH] = L"";
    BROWSEINFOW bi;
    ZeroMemory(&bi, sizeof(bi));
    bi.hwndOwner      = owner;
    bi.pszDisplayName = display;
    bi.lpszTitle      = L"Pick a folder";
    bi.ulFlags        = BIF_RETURNONLYFSDIRS | BIF_NEWDIALOGSTYLE | BIF_USENEWUI;
    LPITEMIDLIST pidl = SHBrowseForFolderW(&bi);
    if (pidl)
        CoTaskMemFree(pidl);
}

/* --------------------------------------------------------------- page 6 */

INT_PTR CALLBACK PageDialogsProc(HWND hPage, UINT msg, WPARAM wp, LPARAM lp)
{
    switch (msg) {
    case WM_INITDIALOG:
        PageInit(hPage);
        FillThemeInfo(GetDlgItem(hPage, IDC_D_INFO));
        return TRUE;

    case WM_COMMAND:
        switch (LOWORD(wp)) {
        case IDC_D_MB_INFO:
            MessageBoxW(hPage, L"An informational message box.",
                        L"Information", MB_OK | MB_ICONINFORMATION);
            return TRUE;
        case IDC_D_MB_WARN:
            MessageBoxW(hPage, L"A warning message box.",
                        L"Warning", MB_OK | MB_ICONWARNING);
            return TRUE;
        case IDC_D_MB_ERROR:
            MessageBoxW(hPage, L"An error message box.",
                        L"Error", MB_OK | MB_ICONERROR);
            return TRUE;
        case IDC_D_MB_QUESTION:
            MessageBoxW(hPage, L"A question message box with two buttons.",
                        L"Question", MB_YESNO | MB_ICONQUESTION);
            return TRUE;
        case IDC_D_MB_YESNOCANCEL:
            MessageBoxW(hPage, L"Three buttons, with No as the default.",
                        L"Save changes", MB_YESNOCANCEL | MB_ICONEXCLAMATION |
                        MB_DEFBUTTON2);
            return TRUE;
        case IDC_D_MB_RETRYCANCEL:
            MessageBoxW(hPage,
                        L"A deliberately long message so the message box has to "
                        L"grow and wrap. Message boxes size themselves from the "
                        L"caption font and the icon metrics, both of which the "
                        L"visual style can change, so a wide one is a useful "
                        L"check on a new msstyles.",
                        L"Retry or cancel", MB_RETRYCANCEL | MB_ICONERROR);
            return TRUE;

        case IDC_D_CD_OPEN:      DoOpenSave(hPage, FALSE); return TRUE;
        case IDC_D_CD_SAVE:      DoOpenSave(hPage, TRUE);  return TRUE;
        case IDC_D_CD_COLOR:     DoChooseColor(hPage);     return TRUE;
        case IDC_D_CD_FONT:      DoChooseFont(hPage);      return TRUE;
        case IDC_D_CD_PRINT:     DoPrint(hPage);           return TRUE;
        case IDC_D_CD_PAGESETUP: DoPageSetup(hPage);       return TRUE;
        case IDC_D_CD_FOLDER:    DoBrowseFolder(hPage);    return TRUE;

        case IDC_D_DLG_MODAL:
            DialogBoxParamW(g_hInst, MAKEINTRESOURCEW(IDD_MODAL), hPage, ModalProc, 0);
            return TRUE;
        case IDC_D_DLG_SIZEABLE:
            DialogBoxParamW(g_hInst, MAKEINTRESOURCEW(IDD_SIZEABLE), hPage,
                            SizeableProc, 0);
            return TRUE;
        case IDC_D_DLG_SHEET:  ShowPropertySheet(hPage); return TRUE;
        case IDC_D_DLG_WIZARD: ShowWizard(hPage);        return TRUE;
        case IDC_D_DLG_TASK:   ShowTaskDialog(hPage);    return TRUE;
        case IDC_D_DLG_TOOLWIN:ShowToolWindow(g_hMain);  return TRUE;

        case IDC_D_REFRESH:
            FillThemeInfo(GetDlgItem(hPage, IDC_D_INFO));
            return TRUE;
        case IDC_D_THEMECHANGED:
            BroadcastThemeChanged();
            FillThemeInfo(GetDlgItem(hPage, IDC_D_INFO));
            return TRUE;
        }
        return FALSE;

    case WM_THEMECHANGED:
        FillThemeInfo(GetDlgItem(hPage, IDC_D_INFO));
        return FALSE;
    }
    return FALSE;
}
