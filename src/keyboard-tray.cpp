/* keyboard-tray.cpp — opens and closes NohBoard, the keyboard visualizer.
 *
 * NohBoard is a separate program with its own installer and settings. This icon
 * only finds it, starts it and asks it to close. Left-click: open or close.
 * Right-click: menu. The icon is green while NohBoard is open.
 */
#include "common.h"
#include "tile.h"
#include <tlhelp32.h>
#include <commdlg.h>
#include "resource.h"

#define APP_NAME  L"Keyboard"
#define RUN_NAME  L"AchmaKeyboardTray"
#define WND_CLASS L"AchmaKeyboardTray.Main"
#define TRAY_ID   1
#define WM_TRAY   (WM_APP + 1)
#define WM_POKE   (WM_APP + 9)
#define NB_EXE    L"NohBoard.exe"
#define NB_KEY    L"Software\\Microsoft\\Windows\\CurrentVersion\\Uninstall\\{8E9B7D4A-3B42-4F55-9A1C-4A2F0E8B6C91}_is1"
#define NB_PAGE   L"https://github.com/achma-learning/NohBoard-by-achma/releases/latest"

enum { ID_TOGGLE = 1, ID_FIND, ID_GET, ID_AUTOSTART, ID_EXIT };

static struct {
    HWND main;
    Ini ini;
    HICON icon;
    UINT msgTaskbarCreated;
    int shown;              /* what the icon shows: -1 nothing yet, 0 closed, 1 open */
    BOOL menuOpen;
    ULONGLONG lastToggle;
} G;

/* ── finding NohBoard ──────────────────────────────────────────────── */

static BOOL IsFile(const wchar_t *p) {
    DWORD a = GetFileAttributesW(p);
    return a != INVALID_FILE_ATTRIBUTES && !(a & FILE_ATTRIBUTE_DIRECTORY);
}

static BOOL FromUninstall(HKEY root, REGSAM view, wchar_t *out) {
    HKEY k;
    if (RegOpenKeyExW(root, NB_KEY, 0, KEY_QUERY_VALUE | view, &k) != ERROR_SUCCESS) return FALSE;
    wchar_t dir[MAX_PATH] = L"";
    DWORD type = 0, size = sizeof dir - sizeof(wchar_t);
    LONG r = RegQueryValueExW(k, L"InstallLocation", NULL, &type, (BYTE *)dir, &size);
    RegCloseKey(k);
    if (r != ERROR_SUCCESS || type != REG_SZ || !dir[0]) return FALSE;
    size_t n = wcslen(dir);
    _snwprintf(out, MAX_PATH, L"%ls%ls" NB_EXE, dir, dir[n - 1] == L'\\' ? L"" : L"\\");
    out[MAX_PATH - 1] = 0;
    return IsFile(out);
}

/* A copy chosen by hand (the portable version) wins over the installed one. */
static BOOL FindNohBoard(wchar_t *out) {
    G.ini.GetStr(L"nohboard", L"path", L"", out, MAX_PATH);
    if (out[0] && IsFile(out)) return TRUE;
    return FromUninstall(HKEY_CURRENT_USER, 0, out)
        || FromUninstall(HKEY_LOCAL_MACHINE, KEY_WOW64_64KEY, out)
        || FromUninstall(HKEY_LOCAL_MACHINE, KEY_WOW64_32KEY, out);
}

/* ── is it running, and its window ─────────────────────────────────── */

#define MAX_PIDS 16
struct Pids { DWORD id[MAX_PIDS]; int n; int closed; };

static Pids Running(void) {
    Pids p = {};
    DWORD mine = 0, s;
    ProcessIdToSessionId(GetCurrentProcessId(), &mine);
    HANDLE h = CreateToolhelp32Snapshot(TH32CS_SNAPPROCESS, 0);
    if (h == INVALID_HANDLE_VALUE) return p;
    PROCESSENTRY32W e; e.dwSize = sizeof e;
    for (BOOL ok = Process32FirstW(h, &e); ok; ok = Process32NextW(h, &e))
        if (!_wcsicmp(e.szExeFile, NB_EXE) && p.n < MAX_PIDS && ProcessIdToSessionId(e.th32ProcessID, &s) && s == mine)
            p.id[p.n++] = e.th32ProcessID;
    CloseHandle(h);
    return p;
}

static BOOL CALLBACK CloseProc(HWND w, LPARAM lp) {
    Pids *p = (Pids *)lp;
    DWORD id = 0;
    GetWindowThreadProcessId(w, &id);
    /* main windows only: closing one lets NohBoard save its settings, or ask about unsaved edits */
    if (IsWindowVisible(w) && !GetWindow(w, GW_OWNER))
        for (int i = 0; i < p->n; i++)
            if (p->id[i] == id && PostMessageW(w, WM_CLOSE, 0, 0)) p->closed++;
    return TRUE;
}

/* ── icon ──────────────────────────────────────────────────────────── */

static void Redraw(void) {
    int on = Running().n > 0;
    if (on == G.shown) return;
    G.shown = on;
    int size = GetSystemMetrics(SM_CXSMICON);
    float z = (float)size;
    Bitmap b(size, size, PixelFormat32bppARGB);
    Graphics g(&b);
    g.SetSmoothingMode(SmoothingModeAntiAlias);
    g.Clear(Color(0, 0, 0, 0));
    COLORREF col = on ? C_VERD : C_TADEL;
    Tile(g, z, on ? col : C_LINE2);
    SolidBrush body(C(col)), key(C(C_INK3));
    g.FillRectangle(&body, z * 0.14f, z * 0.29f, z * 0.72f, z * 0.44f);
    float k = z * 0.09f;
    for (int i = 0; i < 4; i++) g.FillRectangle(&key, z * (0.23f + 0.15f * i), z * 0.36f, k, k);
    g.FillRectangle(&key, z * 0.23f, z * 0.57f, k, k);
    g.FillRectangle(&key, z * 0.38f, z * 0.57f, z * 0.24f, k);
    g.FillRectangle(&key, z * 0.68f, z * 0.57f, k, k);
    HICON ic = NULL;
    b.GetHICON(&ic);
    TrayUpdate(G.main, TRAY_ID, ic, on ? L"Keyboard — open. Click to close it." : L"Keyboard — click to open NohBoard");
    if (G.icon) DestroyIcon(G.icon);
    G.icon = ic;
}

/* ── actions ───────────────────────────────────────────────────────── */

static void ShowMenu(void);

static void Toggle(void) {
    ULONGLONG now = GetTickCount64();
    if (now - G.lastToggle < 800) return;       /* a double-click is one click */
    G.lastToggle = now;
    Pids p = Running();
    if (p.n) { EnumWindows(CloseProc, (LPARAM)&p); return; }   /* no window yet: still starting */
    wchar_t exe[MAX_PATH], dir[MAX_PATH];
    if (!FindNohBoard(exe)) { ShowMenu(); return; }
    wcopy(dir, MAX_PATH, exe);
    *wcsrchr(dir, L'\\') = 0;
    if ((INT_PTR)ShellExecuteW(NULL, L"open", exe, NULL, dir, SW_SHOWNORMAL) <= 32)
        MessageBoxW(NULL, L"NohBoard could not be started.", APP_NAME, MB_ICONWARNING | MB_SETFOREGROUND);
    Redraw();
}

static void Choose(void) {
    wchar_t f[MAX_PATH] = L"";
    OPENFILENAMEW o = {};
    o.lStructSize = sizeof o; o.hwndOwner = G.main;
    o.lpstrFilter = L"NohBoard.exe\0NohBoard.exe\0"; o.lpstrFile = f; o.nMaxFile = MAX_PATH;
    o.lpstrTitle = L"Where is NohBoard.exe?";
    o.Flags = OFN_FILEMUSTEXIST | OFN_HIDEREADONLY | OFN_NOCHANGEDIR;
    if (!GetOpenFileNameW(&o)) return;
    G.ini.SetStr(L"nohboard", L"path", f);
    G.lastToggle = 0;
    if (!Running().n) Toggle();
}

static void ShowMenu(void) {
    if (G.menuOpen) return;
    G.menuOpen = TRUE;
    wchar_t exe[MAX_PATH];
    BOOL on = Running().n > 0, have = FindNohBoard(exe);
    HMENU m = CreatePopupMenu();
    if (on || have) {
        AppendMenuW(m, MF_STRING, ID_TOGGLE, on ? L"Close NohBoard" : L"Open NohBoard");
        SetMenuDefaultItem(m, ID_TOGGLE, FALSE);
    } else {
        AppendMenuW(m, MF_STRING | MF_GRAYED, 0, L"NohBoard is not installed");
        AppendMenuW(m, MF_STRING, ID_GET, L"Download NohBoard…");
    }
    AppendMenuW(m, MF_STRING, ID_FIND, L"Use another copy of NohBoard…");
    AppendMenuW(m, MF_SEPARATOR, 0, NULL);
    AppendMenuW(m, MF_STRING | (AutostartGet(RUN_NAME) ? MF_CHECKED : 0), ID_AUTOSTART, L"Start with Windows");
    AppendMenuW(m, MF_STRING, ID_EXIT, L"Close this icon");
    POINT pt; GetCursorPos(&pt);
    SetForegroundWindow(G.main);
    UINT cmd = (UINT)TrackPopupMenu(m, TPM_RIGHTBUTTON | TPM_RETURNCMD | TPM_NONOTIFY, pt.x, pt.y, 0, G.main, NULL);
    PostMessageW(G.main, WM_NULL, 0, 0);
    DestroyMenu(m);
    G.menuOpen = FALSE;
    switch (cmd) {
    case ID_TOGGLE:    G.lastToggle = 0; Toggle(); break;
    case ID_FIND:      Choose(); break;
    case ID_GET:       ShellExecuteW(NULL, L"open", NB_PAGE, NULL, NULL, SW_SHOWNORMAL); break;
    case ID_AUTOSTART: AutostartSet(RUN_NAME, !AutostartGet(RUN_NAME)); break;
    case ID_EXIT:      DestroyWindow(G.main); break;
    }
}

static LRESULT CALLBACK MainProc(HWND h, UINT m, WPARAM wp, LPARAM lp) {
    if (m == G.msgTaskbarCreated && m) { TrayAdd(h, TRAY_ID, WM_TRAY, G.icon, APP_NAME); G.shown = -1; Redraw(); return 0; }
    switch (m) {
    case WM_TRAY:
        if (LOWORD(lp) == WM_LBUTTONUP) Toggle();
        else if (LOWORD(lp) == WM_RBUTTONUP) ShowMenu();
        return 0;
    case WM_POKE: ShowMenu(); return 0;
    case WM_TIMER: Redraw(); return 0;
    case WM_DESTROY: TrayRemove(h, TRAY_ID); PostQuitMessage(0); return 0;
    }
    return DefWindowProcW(h, m, wp, lp);
}

int WINAPI wWinMain(HINSTANCE inst, HINSTANCE, LPWSTR, int) {
    if (AlreadyRunning(L"Local\\AchmaKeyboardTray.Single", WND_CLASS, WM_POKE)) return 0;
    EnableDpiAwareness();
    GdiplusStartupInput gsi; ULONG_PTR gdip;
    GdiplusStartup(&gdip, &gsi, NULL);
    G.ini.Open(L"keyboard-tray.ini");
    G.shown = -1;
    WNDCLASSEXW wc = { sizeof wc };
    wc.hInstance = inst; wc.lpfnWndProc = MainProc; wc.lpszClassName = WND_CLASS;
    wc.hIcon = (HICON)LoadImageW(inst, MAKEINTRESOURCEW(IDI_APP), IMAGE_ICON, GetSystemMetrics(SM_CXICON), GetSystemMetrics(SM_CYICON), 0);
    RegisterClassExW(&wc);
    G.main = CreateWindowExW(0, WND_CLASS, APP_NAME, 0, 0, 0, 0, 0, NULL, NULL, inst, NULL);
    G.msgTaskbarCreated = RegisterWindowMessageW(L"TaskbarCreated");
    TrayAdd(G.main, TRAY_ID, WM_TRAY, wc.hIcon, APP_NAME);
    Redraw();
    SetTimer(G.main, 1, 2000, NULL);
    MSG msg;
    while (GetMessageW(&msg, NULL, 0, 0) > 0) { TranslateMessage(&msg); DispatchMessageW(&msg); }
    if (G.icon) DestroyIcon(G.icon);
    GdiplusShutdown(gdip);
    return 0;
}
