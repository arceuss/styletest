/* Tab pages 1-5: every common control class, in as many states as the
   control offers.  Page 6 lives in dialogs.cpp. */

#include "app.h"
#include <windowsx.h>

#ifdef REBARBANDINFOW_V6_SIZE
#  define RBBI_SIZE REBARBANDINFOW_V6_SIZE
#else
#  define RBBI_SIZE sizeof(REBARBANDINFOW)
#endif

/* ------------------------------------------------------------- helpers */

/* Dialog children are in template order with the FIRST control on top, so a
   group box sits above the controls it frames.  A themed group box repaints
   its whole rectangle, which wipes any sibling underneath that painted
   earlier - tab controls, tool bars and rebars end up invisible.  Sinking the
   group boxes to the bottom of the z-order fixes it for the whole page. */
void SinkGroupBoxes(HWND hPage)
{
    HWND boxes[32];
    int n = 0;

    for (HWND w = GetWindow(hPage, GW_CHILD); w && n < 32;
         w = GetWindow(w, GW_HWNDNEXT)) {
        wchar_t cls[16];
        if (GetClassNameW(w, cls, 16) != 6 || lstrcmpiW(cls, L"Button") != 0)
            continue;
        if ((GetWindowLongW(w, GWL_STYLE) & BS_TYPEMASK) == BS_GROUPBOX)
            boxes[n++] = w;
    }
    for (int i = 0; i < n; ++i)
        SetWindowPos(boxes[i], HWND_BOTTOM, 0, 0, 0, 0,
                     SWP_NOMOVE | SWP_NOSIZE | SWP_NOACTIVATE);
}

void PageInit(HWND hPage)
{
    EnableThemeDialogTexture(hPage, ETDT_ENABLETAB);
    SinkGroupBoxes(hPage);
}

/* DLU rectangle -> pixels, for controls that must be created at run time */
static RECT DluRect(HWND hPage, int l, int t, int r, int b)
{
    RECT rc;
    rc.left = l; rc.top = t; rc.right = r; rc.bottom = b;
    MapDialogRect(hPage, &rc);
    return rc;
}

static void SetChildFont(HWND hChild, HWND hPage)
{
    SendMessageW(hChild, WM_SETFONT, (WPARAM)DialogFont(hPage), TRUE);
}

static void ForwardToMain(int id)
{
    SendMessageW(g_hMain, WM_COMMAND, MAKEWPARAM(id, BN_CLICKED), 0);
}

/* ======================================================== page 1: buttons */

static void CreateVistaButtons(HWND hPage)
{
    if (!HasVistaComctl()) {
        RECT rc = DluRect(hPage, 188, 134, 340, 170);
        HWND s = CreateWindowExW(0, L"Static",
                                 L"Not available: this build of comctl32 is 6.00 "
                                 L"(Windows XP).",
                                 WS_CHILD | WS_VISIBLE, rc.left, rc.top,
                                 rc.right - rc.left, rc.bottom - rc.top,
                                 hPage, NULL, g_hInst, NULL);
        SetChildFont(s, hPage);
        return;
    }

    struct { int id; DWORD style; int l, t, r, b; const wchar_t *text; const wchar_t *note; } spec[] = {
        { IDC_B_SPLIT,    BS_SPLITBUTTON,  188, 132, 298, 148, L"Split button",   NULL },
        { IDC_B_DEFSPLIT, BS_SPLITBUTTON,  188, 152, 298, 168, L"Disabled split", NULL },
        { IDC_B_CMDLINK,  BS_COMMANDLINK,  188, 172, 340, 204, L"Command link",
          L"With a note line underneath" },
        { IDC_B_DEFCMDLINK, BS_COMMANDLINK, 188, 208, 340, 248, L"Disabled command link",
          L"Command links draw the note in a lighter colour" },
    };

    for (int i = 0; i < 4; ++i) {
        RECT rc = DluRect(hPage, spec[i].l, spec[i].t, spec[i].r, spec[i].b);
        HWND h = CreateWindowExW(0, L"Button", spec[i].text,
                                 WS_CHILD | WS_VISIBLE | WS_TABSTOP | spec[i].style,
                                 rc.left, rc.top, rc.right - rc.left,
                                 rc.bottom - rc.top, hPage,
                                 (HMENU)(UINT_PTR)spec[i].id, g_hInst, NULL);
        SetChildFont(h, hPage);
        if (spec[i].note)
            SendMessageW(h, BCM_SETNOTE, 0, (LPARAM)spec[i].note);
        if (spec[i].id == IDC_B_DEFSPLIT || spec[i].id == IDC_B_DEFCMDLINK)
            EnableWindow(h, FALSE);
    }
}

INT_PTR CALLBACK PageButtonsProc(HWND hPage, UINT msg, WPARAM wp, LPARAM lp)
{
    switch (msg) {
    case WM_INITDIALOG: {
        PageInit(hPage);

        HICON ic = StockIcon(IDI_INFORMATION, 16, 16);
        SendDlgItemMessageW(hPage, IDC_B_ICON, BM_SETIMAGE, IMAGE_ICON, (LPARAM)ic);
        HBITMAP bm = LoadBitmapW(NULL, MAKEINTRESOURCEW(OBM_CHECK));
        SendDlgItemMessageW(hPage, IDC_B_BITMAP, BM_SETIMAGE, IMAGE_BITMAP, (LPARAM)bm);

        CheckDlgButton(hPage, IDC_B_CHK_ON,       BST_CHECKED);
        CheckDlgButton(hPage, IDC_B_CHK_TRI,      BST_INDETERMINATE);
        CheckDlgButton(hPage, IDC_B_CHK_DIS_ON,   BST_CHECKED);
        CheckDlgButton(hPage, IDC_B_CHK_PUSH_ON,  BST_CHECKED);
        CheckDlgButton(hPage, IDC_B_CHK_LEFTTEXT, BST_CHECKED);
        CheckDlgButton(hPage, IDC_B_RAD_ONE,      BST_CHECKED);
        CheckDlgButton(hPage, IDC_B_RAD_PUSH_A,   BST_CHECKED);
        CheckDlgButton(hPage, IDC_B_GROUP_CHK,    BST_CHECKED);

        CreateVistaButtons(hPage);
        return TRUE;
    }

    case WM_COMMAND:
        switch (LOWORD(wp)) {
        case IDC_B_DISABLE_ALL:
        case IDC_B_RESTORE_ALL:
            ForwardToMain(LOWORD(wp));
            return TRUE;
        }
        return FALSE;

    case WM_NOTIFY: {
        NMHDR *nm = (NMHDR *)lp;
        if (nm->code == BCN_DROPDOWN) {
            NMBCDROPDOWN *dd = (NMBCDROPDOWN *)lp;
            POINT pt = { dd->rcButton.left, dd->rcButton.bottom };
            ClientToScreen(dd->hdr.hwndFrom, &pt);
            HMENU m = CreatePopupMenu();
            AppendMenuW(m, MF_STRING, 0, L"First drop-down item");
            AppendMenuW(m, MF_STRING | MF_CHECKED, 0, L"Checked item");
            AppendMenuW(m, MF_SEPARATOR, 0, NULL);
            AppendMenuW(m, MF_STRING | MF_GRAYED, 0, L"Disabled item");
            TrackPopupMenu(m, TPM_LEFTALIGN, pt.x, pt.y, 0, hPage, NULL);
            DestroyMenu(m);
            return TRUE;
        }
        return FALSE;
    }
    }
    return FALSE;
}

/* ==================================================== page 2: text & input */

static const wchar_t *kFruit[] = {
    L"Aero", L"Luna Blue", L"Luna Olive Green", L"Luna Silver",
    L"Royale", L"Zune", L"Windows Classic", L"High Contrast Black"
};

static void FillCombo(HWND hPage, int id)
{
    for (int i = 0; i < 8; ++i)
        SendDlgItemMessageW(hPage, id, CB_ADDSTRING, 0, (LPARAM)kFruit[i]);
    SendDlgItemMessageW(hPage, id, CB_SETCURSEL, 0, 0);
}

INT_PTR CALLBACK PageTextProc(HWND hPage, UINT msg, WPARAM wp, LPARAM lp)
{
    switch (msg) {
    case WM_INITDIALOG: {
        PageInit(hPage);

        HICON ic = StockIcon(IDI_WARNING, 16, 16);
        SendDlgItemMessageW(hPage, IDC_T_ICON, STM_SETICON, (WPARAM)ic, 0);
        HBITMAP bm = LoadBitmapW(NULL, MAKEINTRESOURCEW(OBM_CHECKBOXES));
        SendDlgItemMessageW(hPage, IDC_T_BITMAP, STM_SETIMAGE, IMAGE_BITMAP, (LPARAM)bm);

        SetDlgItemTextW(hPage, IDC_T_EDIT_SINGLE, L"Editable single line text");
        SetDlgItemTextW(hPage, IDC_T_EDIT_RO,     L"ES_READONLY - selectable, not editable");
        SetDlgItemTextW(hPage, IDC_T_EDIT_DIS,    L"WS_DISABLED edit control");
        SetDlgItemTextW(hPage, IDC_T_EDIT_PWD,    L"password");
        SetDlgItemTextW(hPage, IDC_T_EDIT_CENTER, L"ES_CENTER");
        SetDlgItemTextW(hPage, IDC_T_EDIT_MULTI,
                        L"ES_MULTILINE with both scroll bars.\r\n"
                        L"Second line.\r\nThird line.\r\nFourth line.\r\n"
                        L"A deliberately long fifth line so the horizontal "
                        L"scroll bar has something to do.");
        SendDlgItemMessageW(hPage, IDC_T_EDIT_CUE, EM_SETCUEBANNER, TRUE,
                            (LPARAM)L"Cue banner shown while empty");

        SendDlgItemMessageW(hPage, IDC_T_SPIN_NUM, UDM_SETRANGE32, 0, 100);
        SendDlgItemMessageW(hPage, IDC_T_SPIN_NUM, UDM_SETPOS32, 0, 42);

        FillCombo(hPage, IDC_T_CBO_DROPDOWN);
        FillCombo(hPage, IDC_T_CBO_LIST);
        FillCombo(hPage, IDC_T_CBO_DIS);
        FillCombo(hPage, IDC_T_CBO_SIMPLE);

        HWND cbex = GetDlgItem(hPage, IDC_T_CBOEX);
        SendMessageW(cbex, CBEM_SETIMAGELIST, 0, (LPARAM)StockImageList(16, 16));
        for (int i = 0; i < 5; ++i) {
            COMBOBOXEXITEMW it;
            ZeroMemory(&it, sizeof(it));
            it.mask           = CBEIF_TEXT | CBEIF_IMAGE | CBEIF_SELECTEDIMAGE | CBEIF_INDENT;
            it.iItem          = i;
            it.pszText        = (LPWSTR)kFruit[i];
            it.iImage         = i % 5;
            it.iSelectedImage = i % 5;
            it.iIndent        = i % 3;
            SendMessageW(cbex, CBEM_INSERTITEMW, 0, (LPARAM)&it);
        }
        SendMessageW(cbex, CB_SETCURSEL, 0, 0);

        SendDlgItemMessageW(hPage, IDC_T_IPADDR, IPM_SETADDRESS, 0,
                            MAKEIPADDRESS(192, 168, 0, 1));
        SendDlgItemMessageW(hPage, IDC_T_HOTKEY, HKM_SETHOTKEY,
                            MAKEWORD(VK_F5, HOTKEYF_CONTROL | HOTKEYF_SHIFT), 0);

        static const int kBars[] = { IDC_T_SB_HORZ, IDC_T_SB_HORZ_DIS, IDC_T_SB_VERT };
        for (int i = 0; i < 3; ++i) {
            SCROLLINFO si;
            si.cbSize = sizeof(si);
            si.fMask  = SIF_RANGE | SIF_PAGE | SIF_POS;
            si.nMin   = 0;
            si.nMax   = 100;
            si.nPage  = 20;
            si.nPos   = 40;
            SetScrollInfo(GetDlgItem(hPage, kBars[i]), SB_CTL, &si, TRUE);
        }
        return TRUE;
    }

    case WM_HSCROLL:
    case WM_VSCROLL: {
        HWND bar = (HWND)lp;
        if (!bar)
            return FALSE;
        wchar_t cls[32];
        GetClassNameW(bar, cls, 32);
        if (lstrcmpiW(cls, L"ScrollBar") != 0)
            return FALSE;

        SCROLLINFO si;
        si.cbSize = sizeof(si);
        si.fMask  = SIF_ALL;
        GetScrollInfo(bar, SB_CTL, &si);
        int pos = si.nPos;
        switch (LOWORD(wp)) {
        case SB_LINELEFT:  pos -= 1; break;
        case SB_LINERIGHT: pos += 1; break;
        case SB_PAGELEFT:  pos -= (int)si.nPage; break;
        case SB_PAGERIGHT: pos += (int)si.nPage; break;
        case SB_THUMBTRACK:
        case SB_THUMBPOSITION: pos = si.nTrackPos; break;
        default: return TRUE;
        }
        si.fMask = SIF_POS;
        si.nPos  = pos;
        SetScrollInfo(bar, SB_CTL, &si, TRUE);
        return TRUE;
    }

    case WM_COMMAND:
        if (LOWORD(wp) == IDC_T_BALLOON) {
            EDITBALLOONTIP bt;
            bt.cbStruct = sizeof(bt);
            bt.pszTitle = L"Edit balloon tip";
            bt.pszText  = L"EM_SHOWBALLOONTIP draws a balloon anchored to the "
                          L"edit control. The theme supplies the balloon frame.";
            bt.ttiIcon  = TTI_INFO;
            if (!SendDlgItemMessageW(hPage, IDC_T_EDIT_CUE, EM_SHOWBALLOONTIP, 0,
                                     (LPARAM)&bt))
                MessageBoxW(hPage, L"EM_SHOWBALLOONTIP was rejected by this "
                                   L"comctl32 build.", L"Balloon tip", MB_ICONINFORMATION);
            return TRUE;
        }
        if (LOWORD(wp) == IDC_T_NOTIFY && HIWORD(wp) == STN_CLICKED) {
            MessageBoxW(hPage, L"SS_NOTIFY static clicked.", L"Static control",
                        MB_ICONINFORMATION);
            return TRUE;
        }
        return FALSE;

    case WM_NOTIFY: {
        NMHDR *nm = (NMHDR *)lp;
        if (nm->idFrom == IDC_T_LINK && (nm->code == NM_CLICK || nm->code == NM_RETURN)) {
            NMLINK *nl = (NMLINK *)lp;
            if (lstrcmpW(nl->item.szID, L"about") == 0)
                ShowAboutDialog(hPage);
            else
                OpenThemesFolder();
            return TRUE;
        }
        return FALSE;
    }
    }
    return FALSE;
}

/* =================================================== page 3: lists & trees */

static const struct { const wchar_t *name, *kind, *size, *date; int image; } kFiles[] = {
    { L"aero.msstyles",       L"Visual style", L"12,764 KB", L"2009-07-14", 0 },
    { L"aerolite.msstyles",   L"Visual style", L"1,406 KB",  L"2012-07-26", 1 },
    { L"luna.msstyles",       L"Visual style", L"1,509 KB",  L"2001-08-23", 2 },
    { L"royale.msstyles",     L"Visual style", L"1,236 KB",  L"2005-10-01", 3 },
    { L"zune.msstyles",       L"Visual style", L"1,201 KB",  L"2006-11-14", 4 },
    { L"shellstyle.dll",      L"Resource",     L"124 KB",    L"2009-07-14", 0 },
    { L"themeui.dll",         L"Resource",     L"78 KB",     L"2001-08-23", 1 },
    { L"uxtheme.dll",         L"System",       L"236 KB",    L"2009-07-14", 2 },
    { L"comctl32.dll",        L"System",       L"1,024 KB",  L"2009-07-14", 3 },
    { L"explorer.exe",        L"Application",  L"2,872 KB",  L"2009-07-14", 4 },
    { L"desktop.ini",         L"Configuration",L"1 KB",      L"2009-07-14", 0 },
    { L"themepack.deskthemepack", L"Theme pack", L"640 KB",  L"2012-07-26", 1 },
};

static void BuildTree(HWND tv, BOOL check)
{
    TreeView_SetImageList(tv, StockImageList(16, 16), TVSIL_NORMAL);

    static const wchar_t *roots[] = { L"Windows XP", L"Windows 7", L"Windows 10" };
    static const wchar_t *kids[]  = { L"Luna", L"Royale", L"Zune", L"Aero", L"Aero Lite" };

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
            ins.item.pszText = (LPWSTR)kids[(r * 2 + k) % 5];
            ins.item.iImage  = (r + k) % 5;
            ins.item.iSelectedImage = ins.item.iImage;
            HTREEITEM kid = TreeView_InsertItem(tv, &ins);
            if (check && k == 1)
                TreeView_SetCheckState(tv, kid, TRUE);

            TVINSERTSTRUCTW leaf = ins;
            leaf.hParent      = kid;
            leaf.item.pszText = (LPWSTR)L"shellstyle.dll";
            leaf.item.iImage  = 4;
            leaf.item.iSelectedImage = 4;
            TreeView_InsertItem(tv, &leaf);
        }
        if (r == 0)
            TreeView_Expand(tv, root, TVE_EXPAND);
    }
}

static void ApplyListViewMode(HWND hPage)
{
    HWND lv = GetDlgItem(hPage, IDC_L_LISTVIEW);
    DWORD view = LVS_REPORT;
    if (IsDlgButtonChecked(hPage, IDC_L_RAD_ICON) == BST_CHECKED)  view = LVS_ICON;
    if (IsDlgButtonChecked(hPage, IDC_L_RAD_SMALL) == BST_CHECKED) view = LVS_SMALLICON;
    if (IsDlgButtonChecked(hPage, IDC_L_RAD_LIST) == BST_CHECKED)  view = LVS_LIST;

    LONG style = GetWindowLongW(lv, GWL_STYLE);
    SetWindowLongW(lv, GWL_STYLE, (style & ~LVS_TYPEMASK) | view);

    DWORD ex = 0;
    if (IsDlgButtonChecked(hPage, IDC_L_CHK_GRID) == BST_CHECKED)    ex |= LVS_EX_GRIDLINES;
    if (IsDlgButtonChecked(hPage, IDC_L_CHK_CHECK) == BST_CHECKED)   ex |= LVS_EX_CHECKBOXES;
    if (IsDlgButtonChecked(hPage, IDC_L_CHK_FULLROW) == BST_CHECKED) ex |= LVS_EX_FULLROWSELECT;
    if (IsDlgButtonChecked(hPage, IDC_L_CHK_HOT) == BST_CHECKED)
        ex |= LVS_EX_TRACKSELECT | LVS_EX_UNDERLINEHOT;
    ListView_SetExtendedListViewStyleEx(lv,
        LVS_EX_GRIDLINES | LVS_EX_CHECKBOXES | LVS_EX_FULLROWSELECT |
        LVS_EX_TRACKSELECT | LVS_EX_UNDERLINEHOT, ex);
    InvalidateRect(lv, NULL, TRUE);
}

INT_PTR CALLBACK PageListsProc(HWND hPage, UINT msg, WPARAM wp, LPARAM lp)
{
    switch (msg) {
    case WM_INITDIALOG: {
        PageInit(hPage);

        for (int i = 0; i < 12; ++i) {
            SendDlgItemMessageW(hPage, IDC_L_LISTBOX, LB_ADDSTRING, 0,
                                (LPARAM)kFiles[i].name);
            SendDlgItemMessageW(hPage, IDC_L_LISTBOX_MULTI, LB_ADDSTRING, 0,
                                (LPARAM)kFiles[i].name);
            SendDlgItemMessageW(hPage, IDC_L_LISTBOX_DIS, LB_ADDSTRING, 0,
                                (LPARAM)kFiles[i].name);
        }
        SendDlgItemMessageW(hPage, IDC_L_LISTBOX, LB_SETCURSEL, 1, 0);
        SendDlgItemMessageW(hPage, IDC_L_LISTBOX_MULTI, LB_SETSEL, TRUE, 0);
        SendDlgItemMessageW(hPage, IDC_L_LISTBOX_MULTI, LB_SETSEL, TRUE, 2);

        HWND lv = GetDlgItem(hPage, IDC_L_LISTVIEW);
        ListView_SetImageList(lv, StockImageList(16, 16), LVSIL_SMALL);
        ListView_SetImageList(lv, StockImageList(32, 32), LVSIL_NORMAL);

        static const struct { const wchar_t *text; int cx; int fmt; } cols[] = {
            { L"Name", 150, LVCFMT_LEFT }, { L"Type", 80, LVCFMT_LEFT },
            { L"Size", 70, LVCFMT_RIGHT }, { L"Modified", 80, LVCFMT_LEFT },
        };
        for (int c = 0; c < 4; ++c) {
            LVCOLUMNW col;
            ZeroMemory(&col, sizeof(col));
            col.mask     = LVCF_TEXT | LVCF_WIDTH | LVCF_FMT | LVCF_SUBITEM;
            col.pszText  = (LPWSTR)cols[c].text;
            col.cx       = cols[c].cx;
            col.fmt      = cols[c].fmt;
            col.iSubItem = c;
            ListView_InsertColumn(lv, c, &col);
        }
        for (int i = 0; i < 12; ++i) {
            LVITEMW it;
            ZeroMemory(&it, sizeof(it));
            it.mask     = LVIF_TEXT | LVIF_IMAGE;
            it.iItem    = i;
            it.pszText  = (LPWSTR)kFiles[i].name;
            it.iImage   = kFiles[i].image;
            ListView_InsertItem(lv, &it);
            ListView_SetItemText(lv, i, 1, (LPWSTR)kFiles[i].kind);
            ListView_SetItemText(lv, i, 2, (LPWSTR)kFiles[i].size);
            ListView_SetItemText(lv, i, 3, (LPWSTR)kFiles[i].date);
        }
        ListView_SetItemState(lv, 1, LVIS_SELECTED | LVIS_FOCUSED,
                              LVIS_SELECTED | LVIS_FOCUSED);

        CheckDlgButton(hPage, IDC_L_RAD_REPORT, BST_CHECKED);
        CheckDlgButton(hPage, IDC_L_CHK_FULLROW, BST_CHECKED);
        ApplyListViewMode(hPage);

        /* a sort arrow on the list view header */
        HWND lvHdr = ListView_GetHeader(lv);
        if (lvHdr) {
            HDITEMW hi;
            ZeroMemory(&hi, sizeof(hi));
            hi.mask = HDI_FORMAT;
            Header_GetItem(lvHdr, 0, &hi);
            hi.fmt |= HDF_SORTUP;
            Header_SetItem(lvHdr, 0, &hi);
        }

        static const struct { const wchar_t *text; int cx; int fmt; } hcols[] = {
            { L"Sorted ascending", 96, HDF_LEFT | HDF_STRING | HDF_SORTUP },
            { L"Right", 56, HDF_RIGHT | HDF_STRING },
            { L"Centre", 56, HDF_CENTER | HDF_STRING },
        };
        for (int c = 0; c < 3; ++c) {
            HDITEMW hi;
            ZeroMemory(&hi, sizeof(hi));
            hi.mask    = HDI_TEXT | HDI_WIDTH | HDI_FORMAT;
            hi.pszText = (LPWSTR)hcols[c].text;
            hi.cxy     = hcols[c].cx;
            hi.fmt     = hcols[c].fmt;
            Header_InsertItem(GetDlgItem(hPage, IDC_L_HEADER), c, &hi);
            hi.fmt &= ~HDF_SORTUP;
            Header_InsertItem(GetDlgItem(hPage, IDC_L_HEADER_FLAT), c, &hi);
        }

        BuildTree(GetDlgItem(hPage, IDC_L_TREE), FALSE);
        BuildTree(GetDlgItem(hPage, IDC_L_TREE_CHK), TRUE);

        static const wchar_t *tabs[] = { L"First", L"Second", L"Third", L"Fourth" };
        for (int i = 0; i < 4; ++i) {
            TCITEMW ti;
            ZeroMemory(&ti, sizeof(ti));
            ti.mask    = TCIF_TEXT;
            ti.pszText = (LPWSTR)tabs[i];
            TabCtrl_InsertItem(GetDlgItem(hPage, IDC_L_TAB_BUTTONS), i, &ti);
            if (i < 3)
                TabCtrl_InsertItem(GetDlgItem(hPage, IDC_L_TAB_BOTTOM), i, &ti);
        }
        return TRUE;
    }

    case WM_COMMAND:
        switch (LOWORD(wp)) {
        case IDC_L_RAD_ICON:
        case IDC_L_RAD_SMALL:
        case IDC_L_RAD_LIST:
        case IDC_L_RAD_REPORT:
        case IDC_L_CHK_GRID:
        case IDC_L_CHK_CHECK:
        case IDC_L_CHK_FULLROW:
        case IDC_L_CHK_HOT:
            ApplyListViewMode(hPage);
            return TRUE;
        case IDC_L_CHK_EXPLORER:
            ApplyExplorerTheme(IsDlgButtonChecked(hPage, IDC_L_CHK_EXPLORER) == BST_CHECKED);
            return TRUE;
        }
        return FALSE;
    }
    return FALSE;
}

/* ================================================== page 4: progress/range */

static void ResetProgress(HWND hPage)
{
    static const struct { int id; int pos; } bars[] = {
        { IDC_R_PROG_NORMAL, 35 }, { IDC_R_PROG_SMOOTH, 55 },
        { IDC_R_PROG_PAUSED, 70 }, { IDC_R_PROG_ERROR, 45 },
        { IDC_R_PROG_VERT,   60 },
    };
    for (int i = 0; i < 5; ++i)
        SendDlgItemMessageW(hPage, bars[i].id, PBM_SETPOS, bars[i].pos, 0);
}

static void StepProgress(HWND hPage)
{
    static const int ids[] = {
        IDC_R_PROG_NORMAL, IDC_R_PROG_SMOOTH, IDC_R_PROG_PAUSED,
        IDC_R_PROG_ERROR, IDC_R_PROG_VERT
    };
    for (int i = 0; i < 5; ++i) {
        HWND h = GetDlgItem(hPage, ids[i]);
        int pos = (int)SendMessageW(h, PBM_GETPOS, 0, 0) + 1 + i;
        SendMessageW(h, PBM_SETPOS, pos > 100 ? 0 : pos, 0);
    }
}

INT_PTR CALLBACK PageRangeProc(HWND hPage, UINT msg, WPARAM wp, LPARAM lp)
{
    switch (msg) {
    case WM_INITDIALOG: {
        PageInit(hPage);

        static const int bars[] = {
            IDC_R_PROG_NORMAL, IDC_R_PROG_SMOOTH, IDC_R_PROG_MARQUEE,
            IDC_R_PROG_PAUSED, IDC_R_PROG_ERROR, IDC_R_PROG_VERT
        };
        for (int i = 0; i < 6; ++i)
            SendDlgItemMessageW(hPage, bars[i], PBM_SETRANGE32, 0, 100);
        ResetProgress(hPage);
        SendDlgItemMessageW(hPage, IDC_R_PROG_MARQUEE, PBM_SETMARQUEE, TRUE, 40);
        /* PBM_SETSTATE is a no-op on the Windows XP comctl32 */
        SendDlgItemMessageW(hPage, IDC_R_PROG_PAUSED, PBM_SETSTATE, PBST_PAUSED, 0);
        SendDlgItemMessageW(hPage, IDC_R_PROG_ERROR,  PBM_SETSTATE, PBST_ERROR, 0);

        static const int tracks[] = {
            IDC_R_TRK_H, IDC_R_TRK_BOTH, IDC_R_TRK_SEL, IDC_R_TRK_DIS, IDC_R_TRK_VERT
        };
        for (int i = 0; i < 5; ++i) {
            HWND t = GetDlgItem(hPage, tracks[i]);
            SendMessageW(t, TBM_SETRANGE, TRUE, MAKELPARAM(0, 100));
            SendMessageW(t, TBM_SETTICFREQ, 10, 0);
            SendMessageW(t, TBM_SETPOS, TRUE, 30 + i * 10);
            SendMessageW(t, TBM_SETPAGESIZE, 0, 10);
        }
        SendDlgItemMessageW(hPage, IDC_R_TRK_SEL, TBM_SETSEL, TRUE, MAKELPARAM(20, 70));

        SendDlgItemMessageW(hPage, IDC_R_UD_SPIN, UDM_SETRANGE32, 0, 999);
        SendDlgItemMessageW(hPage, IDC_R_UD_SPIN, UDM_SETPOS32, 0, 7);
        SendDlgItemMessageW(hPage, IDC_R_UD_HORZ, UDM_SETRANGE32, 0, 10);

        SendDlgItemMessageW(hPage, IDC_R_DTP_NONE, DTM_SETSYSTEMTIME, GDT_NONE, 0);

        /* the month calendar refuses to draw when it is smaller than its
           minimum request rectangle */
        HWND mc = GetDlgItem(hPage, IDC_R_MONTHCAL);
        RECT rcMin;
        if (SendMessageW(mc, MCM_GETMINREQRECT, 0, (LPARAM)&rcMin)) {
            RECT rcNow;
            GetWindowRect(mc, &rcNow);
            int w = rcNow.right - rcNow.left, h = rcNow.bottom - rcNow.top;
            int need_w = rcMin.right - rcMin.left + 4;
            int need_h = rcMin.bottom - rcMin.top + 4;
            if (need_w > w || need_h > h)
                SetWindowPos(mc, NULL, 0, 0,
                             need_w > w ? need_w : w, need_h > h ? need_h : h,
                             SWP_NOMOVE | SWP_NOZORDER | SWP_NOACTIVATE);
        }
        return TRUE;
    }

    case WM_APP_TICK:
        if (wp)
            StepProgress(hPage);
        else
            ResetProgress(hPage);
        return TRUE;

    case WM_COMMAND:
        switch (LOWORD(wp)) {
        case IDC_R_PROG_ANIM:
            ForwardToMain(IDM_TEST_ANIMATE);
            return TRUE;
        case IDC_R_PROG_RESET:
            ResetProgress(hPage);
            return TRUE;
        }
        return FALSE;
    }
    return FALSE;
}

/* ========================================================= page 5: bars */

static HWND g_tipStandard;
static HWND g_tipBalloon;
static HWND g_pageStatus;

static HWND MakeToolbar(HWND hPage, DWORD style, int bitmapId, RECT rc)
{
    HWND tb = CreateWindowExW(0, TOOLBARCLASSNAMEW, NULL,
                              WS_CHILD | WS_VISIBLE | WS_CLIPSIBLINGS |
                              CCS_NORESIZE | CCS_NOPARENTALIGN | CCS_NODIVIDER | style,
                              rc.left, rc.top, rc.right - rc.left, rc.bottom - rc.top,
                              hPage, NULL, g_hInst, NULL);
    SendMessageW(tb, TB_BUTTONSTRUCTSIZE, sizeof(TBBUTTON), 0);
    SendMessageW(tb, TB_SETEXTENDEDSTYLE, 0,
                 TBSTYLE_EX_DRAWDDARROWS | TBSTYLE_EX_MIXEDBUTTONS);
    SendMessageW(tb, TB_LOADIMAGES, bitmapId, (LPARAM)HINST_COMMCTRL);
    SetChildFont(tb, hPage);
    return tb;
}

static void AddTipTool(HWND tip, HWND ctl, const wchar_t *text)
{
    TOOLINFOW ti;
    ZeroMemory(&ti, sizeof(ti));
    ti.cbSize   = sizeof(ti);
    ti.uFlags   = TTF_IDISHWND | TTF_SUBCLASS;
    ti.hwnd     = GetParent(ctl);
    ti.uId      = (UINT_PTR)ctl;
    ti.lpszText = (LPWSTR)text;
    SendMessageW(tip, TTM_ADDTOOLW, 0, (LPARAM)&ti);
}

static void BuildBars(HWND hPage)
{
    HFONT font = DialogFont(hPage);

    /* ---- rebar with three bands ---- */
    RECT rc = DluRect(hPage, 14, 20, 514, 80);
    HWND rebar = CreateWindowExW(WS_EX_TOOLWINDOW, REBARCLASSNAMEW, NULL,
                                 WS_CHILD | WS_VISIBLE | WS_CLIPCHILDREN |
                                 WS_CLIPSIBLINGS | WS_BORDER | CCS_NODIVIDER |
                                 CCS_NOPARENTALIGN | RBS_VARHEIGHT | RBS_BANDBORDERS,
                                 rc.left, rc.top, rc.right - rc.left,
                                 rc.bottom - rc.top, hPage, NULL, g_hInst, NULL);

    RECT rcz = { 0, 0, 0, 0 };
    HWND bandTb = MakeToolbar(hPage, TBSTYLE_FLAT | TBSTYLE_TOOLTIPS,
                              IDB_STD_SMALL_COLOR, rcz);
    SetParent(bandTb, rebar);
    {
        TBBUTTON b[6];
        ZeroMemory(b, sizeof(b));
        static const struct { int bm; int id; BYTE style; } bb[] = {
            { STD_FILENEW,  IDC_S_TB_CUT,   BTNS_BUTTON },
            { STD_FILEOPEN, IDC_S_TB_COPY,  BTNS_BUTTON | BTNS_DROPDOWN },
            { STD_FILESAVE, IDC_S_TB_PASTE, BTNS_BUTTON },
            { 0,            0,              BTNS_SEP },
            { STD_PRINT,    IDC_S_TB_BOLD,  BTNS_BUTTON },
            { STD_HELP,     IDC_S_TB_ITALIC,BTNS_BUTTON },
        };
        for (int i = 0; i < 6; ++i) {
            b[i].iBitmap   = bb[i].bm;
            b[i].idCommand = bb[i].id;
            b[i].fsState   = TBSTATE_ENABLED;
            b[i].fsStyle   = bb[i].style;
        }
        SendMessageW(bandTb, TB_ADDBUTTONS, 6, (LPARAM)b);
        SendMessageW(bandTb, TB_AUTOSIZE, 0, 0);
    }

    HWND bandCombo = CreateWindowExW(0, L"ComboBox", NULL,
                                     WS_CHILD | WS_VISIBLE | CBS_DROPDOWNLIST |
                                     WS_VSCROLL, 0, 0, 160, 200, rebar, NULL,
                                     g_hInst, NULL);
    SendMessageW(bandCombo, WM_SETFONT, (WPARAM)font, TRUE);
    for (int i = 0; i < 8; ++i)
        SendMessageW(bandCombo, CB_ADDSTRING, 0, (LPARAM)kFruit[i]);
    SendMessageW(bandCombo, CB_SETCURSEL, 0, 0);

    HWND bandEdit = CreateWindowExW(WS_EX_CLIENTEDGE, L"Edit", L"rebar band with an edit",
                                    WS_CHILD | WS_VISIBLE | ES_AUTOHSCROLL,
                                    0, 0, 160, 20, rebar, NULL, g_hInst, NULL);
    SendMessageW(bandEdit, WM_SETFONT, (WPARAM)font, TRUE);

    struct { HWND child; const wchar_t *text; int cx; UINT style; } bands[] = {
        { bandTb,    L"Tools",   240, RBBS_CHILDEDGE | RBBS_GRIPPERALWAYS },
        { bandCombo, L"Style",   200, RBBS_CHILDEDGE | RBBS_GRIPPERALWAYS },
        { bandEdit,  L"Address", 260, RBBS_CHILDEDGE | RBBS_GRIPPERALWAYS | RBBS_BREAK },
    };
    for (int i = 0; i < 3; ++i) {
        REBARBANDINFOW bi;
        ZeroMemory(&bi, sizeof(bi));
        bi.cbSize     = RBBI_SIZE;
        bi.fMask      = RBBIM_STYLE | RBBIM_TEXT | RBBIM_CHILD | RBBIM_CHILDSIZE |
                        RBBIM_SIZE | RBBIM_IDEALSIZE;
        bi.fStyle     = bands[i].style;
        bi.lpText     = (LPWSTR)bands[i].text;
        bi.hwndChild  = bands[i].child;
        bi.cxMinChild = 60;
        bi.cyMinChild = 24;
        bi.cx         = bands[i].cx;
        bi.cxIdeal    = bands[i].cx;
        SendMessageW(rebar, RB_INSERTBANDW, (WPARAM)-1, (LPARAM)&bi);
    }

    /* ---- three stand-alone tool bars ---- */
    HWND tb2 = MakeToolbar(hPage, TBSTYLE_FLAT | TBSTYLE_LIST | TBSTYLE_TOOLTIPS,
                           IDB_HIST_SMALL_COLOR, DluRect(hPage, 14, 108, 514, 130));
    {
        static const struct { int bm; int id; const wchar_t *text; BYTE state; BYTE style; } bb[] = {
            { HIST_BACK,      IDC_S_TB_BACK,    L"Back",     TBSTATE_ENABLED, BTNS_BUTTON | BTNS_DROPDOWN | BTNS_SHOWTEXT },
            { HIST_FORWARD,   IDC_S_TB_FORWARD, L"Forward",  0,               BTNS_BUTTON | BTNS_SHOWTEXT },
            { 0,              0,                NULL,        0,               BTNS_SEP },
            { HIST_FAVORITES, IDC_S_TB_STOP,    L"Checked",  TBSTATE_ENABLED | TBSTATE_CHECKED, BTNS_CHECK | BTNS_SHOWTEXT },
            { HIST_VIEWTREE,  IDC_S_TB_VIEW,    L"Folders",  TBSTATE_ENABLED, BTNS_CHECK | BTNS_SHOWTEXT },
        };
        TBBUTTON b[5];
        ZeroMemory(b, sizeof(b));
        for (int i = 0; i < 5; ++i) {
            b[i].iBitmap   = bb[i].bm;
            b[i].idCommand = bb[i].id;
            b[i].fsState   = bb[i].state;
            b[i].fsStyle   = bb[i].style;
            b[i].iString   = bb[i].text
                ? SendMessageW(tb2, TB_ADDSTRINGW, 0, (LPARAM)bb[i].text) : -1;
        }
        SendMessageW(tb2, TB_ADDBUTTONS, 5, (LPARAM)b);
        SendMessageW(tb2, TB_AUTOSIZE, 0, 0);
    }

    HWND tb3 = MakeToolbar(hPage, TBSTYLE_TOOLTIPS | CCS_ADJUSTABLE,
                           IDB_VIEW_SMALL_COLOR, DluRect(hPage, 14, 136, 514, 216));
    {
        static const struct { int bm; int id; const wchar_t *text; BYTE state; BYTE style; } bb[] = {
            { VIEW_LARGEICONS, IDC_S_TB_CUT + 20,   L"Icons",   TBSTATE_ENABLED, BTNS_CHECKGROUP | BTNS_SHOWTEXT },
            { VIEW_SMALLICONS, IDC_S_TB_CUT + 21,   L"Small",   TBSTATE_ENABLED, BTNS_CHECKGROUP | BTNS_SHOWTEXT },
            { VIEW_LIST,       IDC_S_TB_CUT + 22,   L"List",    TBSTATE_ENABLED | TBSTATE_CHECKED, BTNS_CHECKGROUP | BTNS_SHOWTEXT },
            { VIEW_DETAILS,    IDC_S_TB_CUT + 23,   L"Details", TBSTATE_ENABLED, BTNS_CHECKGROUP | BTNS_SHOWTEXT },
            { 0,               0,                   NULL,       0,               BTNS_SEP },
            { VIEW_SORTNAME,   IDC_S_TB_CUT + 24,   L"Disabled",0,               BTNS_BUTTON | BTNS_SHOWTEXT },
        };
        TBBUTTON b[6];
        ZeroMemory(b, sizeof(b));
        for (int i = 0; i < 6; ++i) {
            b[i].iBitmap   = bb[i].bm;
            b[i].idCommand = bb[i].id;
            b[i].fsState   = bb[i].state;
            b[i].fsStyle   = bb[i].style;
            b[i].iString   = bb[i].text
                ? SendMessageW(tb3, TB_ADDSTRINGW, 0, (LPARAM)bb[i].text) : -1;
        }
        SendMessageW(tb3, TB_ADDBUTTONS, 6, (LPARAM)b);
        SendMessageW(tb3, TB_AUTOSIZE, 0, 0);
    }

    /* ---- a second status bar, inside the page ---- */
    rc = DluRect(hPage, 14, 242, 514, 258);
    g_pageStatus = CreateWindowExW(0, STATUSCLASSNAMEW, NULL,
                                   WS_CHILD | WS_VISIBLE | CCS_NORESIZE |
                                   CCS_NOPARENTALIGN | CCS_NODIVIDER | SBARS_SIZEGRIP,
                                   rc.left, rc.top, rc.right - rc.left,
                                   rc.bottom - rc.top, hPage, NULL, g_hInst, NULL);
    SendMessageW(g_pageStatus, WM_SETFONT, (WPARAM)font, TRUE);
    {
        int parts[4] = { 180, 300, 420, -1 };
        SendMessageW(g_pageStatus, SB_SETPARTS, 4, (LPARAM)parts);
        SendMessageW(g_pageStatus, SB_SETTEXTW, 0, (LPARAM)L"Ordinary part");
        SendMessageW(g_pageStatus, SB_SETTEXTW, 1 | SBT_POPOUT, (LPARAM)L"SBT_POPOUT");
        SendMessageW(g_pageStatus, SB_SETTEXTW, 2 | SBT_NOBORDERS, (LPARAM)L"SBT_NOBORDERS");
        SendMessageW(g_pageStatus, SB_SETTEXTW, 3, (LPARAM)L"Size grip on the right");
    }

    /* ---- tool tips ---- */
    g_tipStandard = CreateWindowExW(WS_EX_TOPMOST, TOOLTIPS_CLASSW, NULL,
                                    WS_POPUP | TTS_ALWAYSTIP | TTS_NOPREFIX,
                                    0, 0, 0, 0, hPage, NULL, g_hInst, NULL);
    AddTipTool(g_tipStandard, GetDlgItem(hPage, IDC_S_TIP),
               L"An ordinary tool tip. The theme paints the frame, the "
               L"background and the text colour.");
    AddTipTool(g_tipStandard, GetDlgItem(hPage, IDC_S_BALLOON),
               L"Click to raise a balloon tool tip with a title and an icon.");
    AddTipTool(g_tipStandard, GetDlgItem(hPage, IDC_S_POPUP),
               L"Click to open a popup menu.");

    g_tipBalloon = CreateWindowExW(WS_EX_TOPMOST, TOOLTIPS_CLASSW, NULL,
                                   WS_POPUP | TTS_ALWAYSTIP | TTS_BALLOON | TTS_NOPREFIX,
                                   0, 0, 0, 0, hPage, NULL, g_hInst, NULL);
    {
        TOOLINFOW ti;
        ZeroMemory(&ti, sizeof(ti));
        ti.cbSize   = sizeof(ti);
        ti.uFlags   = TTF_IDISHWND | TTF_TRACK | TTF_ABSOLUTE;
        ti.hwnd     = hPage;
        ti.uId      = (UINT_PTR)GetDlgItem(hPage, IDC_S_BALLOON);
        ti.lpszText = (LPWSTR)L"TTS_BALLOON with a title and an icon. Click the "
                              L"button again to dismiss it.";
        SendMessageW(g_tipBalloon, TTM_ADDTOOLW, 0, (LPARAM)&ti);
        SendMessageW(g_tipBalloon, TTM_SETTITLEW, TTI_INFO, (LPARAM)L"Balloon tool tip");
        SendMessageW(g_tipBalloon, TTM_SETMAXTIPWIDTH, 0, 260);
    }
}

INT_PTR CALLBACK PageBarsProc(HWND hPage, UINT msg, WPARAM wp, LPARAM lp)
{
    static BOOL balloonUp;

    switch (msg) {
    case WM_INITDIALOG:
        PageInit(hPage);
        BuildBars(hPage);
        SinkGroupBoxes(hPage);   /* the bars are created after PageInit ran */
        return TRUE;

    case WM_COMMAND:
        switch (LOWORD(wp)) {
        case IDC_S_TIP: {
            HWND btn = GetDlgItem(hPage, IDC_S_TIP);
            SendMessageW(g_tipStandard, TTM_POPUP, 0, 0);
            SetFocus(btn);
            return TRUE;
        }
        case IDC_S_BALLOON: {
            TOOLINFOW ti;
            ZeroMemory(&ti, sizeof(ti));
            ti.cbSize = sizeof(ti);
            ti.hwnd   = hPage;
            ti.uId    = (UINT_PTR)GetDlgItem(hPage, IDC_S_BALLOON);
            balloonUp = !balloonUp;
            if (balloonUp) {
                RECT rc;
                GetWindowRect(GetDlgItem(hPage, IDC_S_BALLOON), &rc);
                SendMessageW(g_tipBalloon, TTM_TRACKPOSITION, 0,
                             MAKELPARAM((rc.left + rc.right) / 2, rc.bottom));
            }
            SendMessageW(g_tipBalloon, TTM_TRACKACTIVATE, balloonUp, (LPARAM)&ti);
            return TRUE;
        }
        case IDC_S_POPUP: {
            RECT rc;
            GetWindowRect(GetDlgItem(hPage, IDC_S_POPUP), &rc);
            SendMessageW(g_hMain, WM_CONTEXTMENU, (WPARAM)hPage,
                         MAKELPARAM(rc.left, rc.bottom));
            return TRUE;
        }
        }
        return FALSE;

    case WM_NOTIFY: {
        NMHDR *nm = (NMHDR *)lp;
        if (nm->code == TBN_DROPDOWN) {
            NMTOOLBARW *tb = (NMTOOLBARW *)lp;
            RECT rc;
            SendMessageW(tb->hdr.hwndFrom, TB_GETRECT, tb->iItem, (LPARAM)&rc);
            MapWindowPoints(tb->hdr.hwndFrom, NULL, (POINT *)&rc, 2);
            HMENU m = CreatePopupMenu();
            AppendMenuW(m, MF_STRING, 0, L"Tool bar drop-down");
            AppendMenuW(m, MF_STRING | MF_CHECKED, 0, L"Checked");
            AppendMenuW(m, MF_SEPARATOR, 0, NULL);
            AppendMenuW(m, MF_STRING | MF_GRAYED, 0, L"Disabled");
            TrackPopupMenu(m, TPM_LEFTALIGN, rc.left, rc.bottom, 0, hPage, NULL);
            DestroyMenu(m);
            return TRUE;
        }
        if (nm->code == TTN_GETDISPINFOW) {
            NMTTDISPINFOW *di = (NMTTDISPINFOW *)lp;
            di->lpszText = (LPWSTR)L"Tool bar button tool tip";
            di->hinst    = NULL;
            return TRUE;
        }
        return FALSE;
    }
    }
    return FALSE;
}
