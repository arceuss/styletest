#ifndef STYLETEST_APP_H
#define STYLETEST_APP_H

#define WIN32_LEAN_AND_MEAN
#define OEMRESOURCE
#include <windows.h>
#include <commctrl.h>
#include <uxtheme.h>
#include <shlwapi.h>

#include "resource.h"

#define PAGE_COUNT      6
#define IDC_STATUSBAR   1001
#define WM_APP_TICK     (WM_APP + 1)

extern HINSTANCE g_hInst;
extern HWND      g_hMain;

/* comctl32 6.10 ships with Windows Vista; 6.00 is the Windows XP build.
   Everything gated on this is created at run time, never imported. */
BOOL     HasVistaComctl(void);

HFONT    DialogFont(HWND hDlg);
HICON    StockIcon(LPCWSTR name, int cx, int cy);

HIMAGELIST StockImageList(int cx, int cy);
void     PageInit(HWND hPage);
void     SinkGroupBoxes(HWND hPage);
void     StatusText(int part, const wchar_t *text);

/* page procedures */
INT_PTR CALLBACK PageButtonsProc(HWND, UINT, WPARAM, LPARAM);
INT_PTR CALLBACK PageTextProc(HWND, UINT, WPARAM, LPARAM);
INT_PTR CALLBACK PageListsProc(HWND, UINT, WPARAM, LPARAM);
INT_PTR CALLBACK PageRangeProc(HWND, UINT, WPARAM, LPARAM);
INT_PTR CALLBACK PageBarsProc(HWND, UINT, WPARAM, LPARAM);
INT_PTR CALLBACK PageDialogsProc(HWND, UINT, WPARAM, LPARAM);

/* applies the "Explorer" theme class to every list and tree view */
void     ApplyExplorerTheme(BOOL on);

/* dialogs.cpp */
void     ShowAboutDialog(HWND owner);
void     BroadcastThemeChanged(void);
void     OpenThemesFolder(void);

#endif /* STYLETEST_APP_H */
