/* guard-tray.h — what Laptop Jail and Faraday Cage share: the hidden window,
   the tray icon, the menu loop and the link to the service. Each program
   defines its names, then DrawIcon / FillTip / BuildMenu / OnCommand. */
#pragma once
#include "common.h"
#include <objidl.h>
#include <algorithm>
#include <gdiplus.h>
#include "resource.h"
#include "guard-ipc.h"
using namespace Gdiplus;

#define TRAY_ID   1
#define WM_TRAY   (WM_APP + 1)
#define WM_POKE   (WM_APP + 9)
#define MB_ASK    (MB_YESNO | MB_ICONQUESTION | MB_DEFBUTTON2 | MB_SETFOREGROUND)
#define NO_SERVICE_TEXT L"The Achma Guard service is not running, so nothing can be changed.\n\n" \
                        L"Run the Achma Taskbar installer again to repair it."

enum { ID_AUTOSTART = 100, ID_EXIT, ID_APP0 = 1000 };

static struct {
    HWND main;
    Ini ini;
    HICON icon;
    UINT msgTaskbarCreated;
    BOOL online, everOnline;
    GuardStatus st;
    ULONGLONG at;           /* when st was read */
    BOOL menuOpen;
} G;

static void DrawIcon(Graphics &g, float z);
static void FillTip(wchar_t *tip, size_t cap);
static void BuildMenu(HMENU m);
static void OnCommand(UINT id);
static void OnChange(const GuardStatus &was);

static inline Color C(COLORREF c) { return Color(255, GetRValue(c), GetGValue(c), GetBValue(c)); }
#define C_INK3   RGB(0x1D, 0x24, 0x30)
#define C_LINE2  RGB(0x33, 0x3D, 0x4D)
#define C_TADEL  RGB(0xE9, 0xE5, 0xDB)
#define C_DIM    RGB(0x81, 0x8C, 0x9E)
#define C_SAFF   RGB(0xE8, 0xA3, 0x3D)
#define C_VERD   RGB(0x4F, 0xB0, 0x9A)
#define C_TERRA  RGB(0xC9, 0x6A, 0x4E)

static inline void Tile(Graphics &g, float z, COLORREF border) {
    GraphicsPath p;
    float r = z * 0.22f, a = 0.5f, w = z - 1;
    p.AddArc(a, a, 2 * r, 2 * r, 180, 90);             p.AddArc(a + w - 2 * r, a, 2 * r, 2 * r, 270, 90);
    p.AddArc(a + w - 2 * r, a + w - 2 * r, 2 * r, 2 * r, 0, 90); p.AddArc(a, a + w - 2 * r, 2 * r, 2 * r, 90, 90);
    p.CloseFigure();
    SolidBrush b(C(C_INK3)); g.FillPath(&b, &p);
    Pen pen(C(border), z / 16); g.DrawPath(&pen, &p);
}

/* seconds left now, counted from the last answer */
static inline int Left(int secs) {
    int gone = (int)((GetTickCount64() - G.at) / 1000);
    return secs > gone ? secs - gone : 0;
}

static inline void FmtSecs(int s, wchar_t *out, size_t cap) {
    int m = (s + 59) / 60;
    if (m >= 60 && m % 60 == 0) _snwprintf(out, cap, m == 60 ? L"1 hour" : L"%d hours", m / 60);
    else if (m >= 60) _snwprintf(out, cap, L"%d h %02d min", m / 60, m % 60);
    else _snwprintf(out, cap, L"%d min", m);
    out[cap - 1] = 0;
}

static void Redraw(void) {
    int size = GetSystemMetrics(SM_CXSMICON);
    Bitmap b(size, size, PixelFormat32bppARGB);
    Graphics g(&b);
    g.SetSmoothingMode(SmoothingModeAntiAlias);
    g.Clear(Color(0, 0, 0, 0));
    DrawIcon(g, (float)size);
    HICON ic = NULL;
    b.GetHICON(&ic);
    wchar_t tip[128] = L"";
    FillTip(tip, 128);
    TrayUpdate(G.main, TRAY_ID, ic, tip);
    if (G.icon) DestroyIcon(G.icon);
    G.icon = ic;
}

static BOOL Ask(const char *cmd, char *reply, DWORD cap) {
    GuardStatus was = G.st, now = {};
    BOOL had = G.everOnline;
    G.online = GuardCall(cmd, reply, cap);
    if (G.online && GuardParse(reply, &now)) {
        G.st = now; G.at = GetTickCount64(); G.everOnline = TRUE;
        if (had) OnChange(was);
    }
    Redraw();
    return G.online;
}

static void Refresh(void) { char r[512]; Ask("STATUS", r, sizeof r); }

/* Send a command; show the reason if it did not work. */
static BOOL Do(const char *cmd) {
    char r[512];
    if (!Ask(cmd, r, sizeof r)) { MessageBoxW(NULL, NO_SERVICE_TEXT, APP_NAME, MB_ICONWARNING | MB_SETFOREGROUND); return FALSE; }
    if (!strncmp(r, "OK", 2)) return TRUE;
    wchar_t w[512]; u8to16(strncmp(r, "ERR ", 4) ? r : r + 4, w, 512);
    w[0] = (wchar_t)towupper(w[0]);
    wcsncat(w, L".", 511 - wcslen(w));
    MessageBoxW(NULL, w, APP_NAME, MB_ICONWARNING | MB_SETFOREGROUND);
    return FALSE;
}

static void ShowMenu(void) {
    if (G.menuOpen) return;
    G.menuOpen = TRUE;
    Refresh();
    HMENU m = CreatePopupMenu();
    if (G.online) BuildMenu(m);
    else AppendMenuW(m, MF_STRING | MF_GRAYED, 0, L"Guard service not running — run the installer again");
    AppendMenuW(m, MF_SEPARATOR, 0, NULL);
    AppendMenuW(m, MF_STRING | (AutostartGet(RUN_NAME) ? MF_CHECKED : 0), ID_AUTOSTART, L"Start with Windows");
    AppendMenuW(m, MF_STRING, ID_EXIT, L"Close this icon");
    POINT pt; GetCursorPos(&pt);
    SetForegroundWindow(G.main);
    UINT cmd = (UINT)TrackPopupMenu(m, TPM_RIGHTBUTTON | TPM_RETURNCMD | TPM_NONOTIFY, pt.x, pt.y, 0, G.main, NULL);
    PostMessageW(G.main, WM_NULL, 0, 0);
    DestroyMenu(m);
    if (cmd == ID_AUTOSTART) AutostartSet(RUN_NAME, !AutostartGet(RUN_NAME));
    else if (cmd == ID_EXIT) DestroyWindow(G.main);
    else if (cmd) OnCommand(cmd);
    G.menuOpen = FALSE;
}

static LRESULT CALLBACK MainProc(HWND h, UINT m, WPARAM wp, LPARAM lp) {
    if (m == G.msgTaskbarCreated && m) { TrayAdd(h, TRAY_ID, WM_TRAY, G.icon, APP_NAME); Redraw(); return 0; }
    switch (m) {
    case WM_TRAY:
        if (LOWORD(lp) == WM_LBUTTONUP || LOWORD(lp) == WM_RBUTTONUP) ShowMenu();
        return 0;
    case WM_POKE: ShowMenu(); return 0;
    case WM_TIMER: Refresh(); return 0;
    case WM_DESTROY: TrayRemove(h, TRAY_ID); PostQuitMessage(0); return 0;
    }
    return DefWindowProcW(h, m, wp, lp);
}

int WINAPI wWinMain(HINSTANCE inst, HINSTANCE, LPWSTR, int) {
    if (AlreadyRunning(MUTEX_NAME, WND_CLASS, WM_POKE)) return 0;
    EnableDpiAwareness();
    GdiplusStartupInput gsi; ULONG_PTR gdip;
    GdiplusStartup(&gdip, &gsi, NULL);
    G.ini.Open(INI_NAME);
    WNDCLASSEXW wc = { sizeof wc };
    wc.hInstance = inst; wc.lpfnWndProc = MainProc; wc.lpszClassName = WND_CLASS;
    wc.hIcon = (HICON)LoadImageW(inst, MAKEINTRESOURCEW(IDI_APP), IMAGE_ICON, GetSystemMetrics(SM_CXICON), GetSystemMetrics(SM_CYICON), 0);
    RegisterClassExW(&wc);
    G.main = CreateWindowExW(0, WND_CLASS, APP_NAME, 0, 0, 0, 0, 0, NULL, NULL, inst, NULL);
    G.msgTaskbarCreated = RegisterWindowMessageW(L"TaskbarCreated");
    TrayAdd(G.main, TRAY_ID, WM_TRAY, wc.hIcon, APP_NAME);
    Refresh();
    SetTimer(G.main, 1, 5000, NULL);
    MSG msg;
    while (GetMessageW(&msg, NULL, 0, 0) > 0) { TranslateMessage(&msg); DispatchMessageW(&msg); }
    if (G.icon) DestroyIcon(G.icon);
    GdiplusShutdown(gdip);
    return 0;
}
