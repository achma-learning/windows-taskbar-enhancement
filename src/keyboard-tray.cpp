/* keyboard-tray.cpp — opens and closes NohBoard, the keyboard visualizer, and
 * keeps it at the latest release of achma-learning/NohBoard-by-achma.
 *
 * NohBoard is a separate program with its own installer and settings. This icon
 * finds it, starts it and asks it to close. Left-click: open or close.
 * Right-click: menu. The icon is green while NohBoard is open.
 */
#include "common.h"
#include "tile.h"
#include <tlhelp32.h>
#include <commdlg.h>
#include <wincrypt.h>
#include "version.h"
#include "resource.h"

#define APP_NAME  L"Keyboard"
#define RUN_NAME  L"AchmaKeyboardTray"
#define WND_CLASS L"AchmaKeyboardTray.Main"
#define TRAY_ID   1
#define WM_TRAY   (WM_APP + 1)
#define WM_POKE   (WM_APP + 9)
#define NB_EXE    L"NohBoard.exe"
#define NB_KEY    L"Software\\Microsoft\\Windows\\CurrentVersion\\Uninstall\\{8E9B7D4A-3B42-4F55-9A1C-4A2F0E8B6C91}_is1"
#define NB_API    L"https://api.github.com/repos/achma-learning/NohBoard-by-achma/releases/latest"
#define NB_FILES  "https://github.com/achma-learning/NohBoard-by-achma/releases/download/"
#define WM_DONE   (WM_APP + 2)      /* the update thread finished: wp = result */
#define FIRST_CHECK 10000ull
#define NEXT_CHECK  (24 * 3600000ull)
#define RETRY       3600000ull

enum { ID_TOGGLE = 1, ID_FIND, ID_GET, ID_KEEP, ID_AUTOSTART, ID_EXIT };
enum { R_LATEST, R_UPDATED, R_WAITING, R_OFFLINE, R_BAD, R_FAILED };

static struct {
    HWND main;
    Ini ini;
    HICON icon;
    UINT msgTaskbarCreated;
    int shown;              /* what the icon shows: -1 nothing yet, 0 closed, 1 open */
    BOOL menuOpen;
    ULONGLONG lastToggle;
    ULONGLONG due;          /* when to look for a new release */
    BOOL busy, asked;       /* the update thread runs; the user asked for it */
    volatile LONG installing;
    BOOL openAfter;
    wchar_t version[32];    /* written by the thread, read after WM_DONE */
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

/* ── the latest release ────────────────────────────────────────────── */

static BOOL InstalledVersion(char *out, DWORD cap) {
    HKEY k;
    out[0] = 0;
    if (RegOpenKeyExW(HKEY_CURRENT_USER, NB_KEY, 0, KEY_QUERY_VALUE, &k) != ERROR_SUCCESS) return FALSE;
    DWORD type = 0, size = cap - 1;
    LONG r = RegQueryValueExA(k, "DisplayVersion", NULL, &type, (BYTE *)out, &size);
    RegCloseKey(k);
    if (r != ERROR_SUCCESS || type != REG_SZ) { out[0] = 0; return FALSE; }
    out[size] = 0;
    return TRUE;
}

/* Only the per-user copy made by NohBoard's own installer is updated, or a missing
   one installed. A copy chosen by hand, or one for all users, is left alone. */
static BOOL CanUpdate(void) {
    wchar_t exe[MAX_PATH], own[MAX_PATH];
    if (!FindNohBoard(exe)) return TRUE;
    return FromUninstall(HKEY_CURRENT_USER, 0, own) && !_wcsicmp(exe, own);
}

static BOOL Download(const char *url, const wchar_t *file) {
    BOOL ok = FALSE;
    HINTERNET net = InternetOpenW(L"AchmaTray/1.0", INTERNET_OPEN_TYPE_PRECONFIG, NULL, NULL, 0);
    if (!net) return FALSE;
    DWORD to = 30000;
    InternetSetOptionW(net, INTERNET_OPTION_CONNECT_TIMEOUT, &to, sizeof to);
    InternetSetOptionW(net, INTERNET_OPTION_RECEIVE_TIMEOUT, &to, sizeof to);
    HINTERNET req = InternetOpenUrlA(net, url, NULL, 0, INTERNET_FLAG_SECURE | INTERNET_FLAG_RELOAD |
                                     INTERNET_FLAG_NO_CACHE_WRITE | INTERNET_FLAG_NO_UI | INTERNET_FLAG_NO_COOKIES, 0);
    if (req) {
        DWORD status = 0, len = sizeof status;
        HttpQueryInfoW(req, HTTP_QUERY_STATUS_CODE | HTTP_QUERY_FLAG_NUMBER, &status, &len, NULL);
        HANDLE h = status == 200 ? CreateFileW(file, GENERIC_WRITE, 0, NULL, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, NULL)
                                 : INVALID_HANDLE_VALUE;
        if (h != INVALID_HANDLE_VALUE) {
            static BYTE buf[65536];         /* one thread at a time */
            ULONGLONG total = 0;
            for (;;) {
                DWORD got = 0, put = 0;
                if (!InternetReadFile(req, buf, sizeof buf, &got)) break;
                if (!got) { ok = total > 0; break; }
                total += got;
                if (total > (500ull << 20) || !WriteFile(h, buf, got, &put, NULL) || put != got) break;
            }
            CloseHandle(h);
        }
        InternetCloseHandle(req);
    }
    InternetCloseHandle(net);
    return ok;
}

static BOOL Sha256(HANDLE h, char *hex) {
    HCRYPTPROV p = 0; HCRYPTHASH c = 0;
    BOOL ok = FALSE;
    if (!CryptAcquireContextW(&p, NULL, MS_ENH_RSA_AES_PROV_W, PROV_RSA_AES, CRYPT_VERIFYCONTEXT)) return FALSE;
    if (CryptCreateHash(p, CALG_SHA_256, 0, 0, &c)) {
        static BYTE buf[65536];
        DWORD got;
        while ((ok = ReadFile(h, buf, sizeof buf, &got, NULL)) && got)
            if (!CryptHashData(c, buf, got, 0)) { ok = FALSE; break; }
        BYTE d[32]; DWORD n = sizeof d;
        ok = ok && CryptGetHashParam(c, HP_HASHVAL, d, &n, 0) && n == 32;
        if (ok) for (int i = 0; i < 32; i++) _snprintf(hex + 2 * i, 3, "%02x", d[i]);
        hex[64] = 0;
        CryptDestroyHash(c);
    }
    CryptReleaseContext(p, 0);
    return ok;
}

static int Update(void) {
    char *json = HttpGet(NB_API), have[32];
    if (!json) return R_OFFLINE;
    Release r;
    BOOL good = ParseRelease(json, NB_FILES, &r);
    free(json);
    if (!good) return R_BAD;
    u8to16(r.version, G.version, ARRAYSIZE(G.version));
    wchar_t own[MAX_PATH];
    if (FromUninstall(HKEY_CURRENT_USER, 0, own) && InstalledVersion(have, sizeof have) && CompareVersions(have, r.version) >= 0) return R_LATEST;
    if (Running().n) return R_WAITING;

    wchar_t dir[MAX_PATH], file[MAX_PATH], cmd[MAX_PATH + 100];
    DataDir(dir, MAX_PATH);
    _snwprintf(file, MAX_PATH, L"%ls\\NohBoard-Setup.exe", dir); file[MAX_PATH - 1] = 0;
    if (!Download(r.url, file)) { DeleteFileW(file); return R_OFFLINE; }
    /* held open without write sharing, so what was checked is what runs */
    HANDLE h = CreateFileW(file, GENERIC_READ, FILE_SHARE_READ, NULL, OPEN_EXISTING, 0, NULL);
    char hex[65] = "";
    int result = R_BAD;
    if (h != INVALID_HANDLE_VALUE && Sha256(h, hex) && !strcmp(hex, r.sha256)) {
        InterlockedExchange(&G.installing, 1);
        if (Running().n) result = R_WAITING;        /* opened while downloading */
        else {
            _snwprintf(cmd, ARRAYSIZE(cmd), L"\"%ls\" /VERYSILENT /SUPPRESSMSGBOXES /NORESTART /CURRENTUSER", file);
            cmd[ARRAYSIZE(cmd) - 1] = 0;
            STARTUPINFOW si = {}; si.cb = sizeof si;
            PROCESS_INFORMATION pi;
            DWORD code = 1;
            if (CreateProcessW(file, cmd, NULL, NULL, FALSE, 0, NULL, NULL, &si, &pi)) {
                WaitForSingleObject(pi.hProcess, INFINITE);
                GetExitCodeProcess(pi.hProcess, &code);
                CloseHandle(pi.hProcess); CloseHandle(pi.hThread);
            }
            result = code == 0 ? R_UPDATED : R_FAILED;
        }
        InterlockedExchange(&G.installing, 0);
    }
    if (h != INVALID_HANDLE_VALUE) CloseHandle(h);
    DeleteFileW(file);
    return result;
}

static DWORD WINAPI UpdateThread(LPVOID) {
    PostMessageW(G.main, WM_DONE, (WPARAM)Update(), 0);
    return 0;
}

static void StartUpdate(BOOL asked) {
    if (asked) G.asked = TRUE;
    if (G.busy) return;
    HANDLE t = CreateThread(NULL, 0, UpdateThread, NULL, 0, NULL);
    if (t) { G.busy = TRUE; CloseHandle(t); }
}

static BOOL KeepLatest(void) { return G.ini.GetInt(L"nohboard", L"keep_latest", 1); }

static void Toggle(void);
static void Redraw(void);

static void Done(int r) {
    wchar_t t[160] = L"";
    BOOL asked = G.asked;
    G.busy = G.asked = FALSE;
    G.due = GetTickCount64() + (r == R_OFFLINE || r == R_BAD || r == R_FAILED ? RETRY : r == R_WAITING ? FIRST_CHECK : NEXT_CHECK);
    if (r == R_UPDATED) _snwprintf(t, 160, L"NohBoard %ls is installed.", G.version);
    else if (asked && r == R_LATEST) _snwprintf(t, 160, L"You have the latest NohBoard (%ls).", G.version);
    else if (asked && r == R_WAITING) _snwprintf(t, 160, L"NohBoard %ls is ready. It installs after you close NohBoard.", G.version);
    else if (asked && r == R_OFFLINE) wcopy(t, 160, L"GitHub could not be reached. The icon tries again later.");
    else if (asked) wcopy(t, 160, L"The new NohBoard could not be installed. Your copy was not changed.");
    t[159] = 0;
    if (t[0]) TrayBalloon(G.main, TRAY_ID, APP_NAME, t, FALSE);
    if (G.openAfter) { G.openAfter = FALSE; G.lastToggle = 0; if (!Running().n) Toggle(); }
}

/* Every 2 s. A check waits until NohBoard is closed, as it cannot be replaced while open. */
static void Tick(void) {
    static BOOL wasOpen;
    wchar_t exe[MAX_PATH];
    BOOL open = Running().n > 0;
    ULONGLONG now = GetTickCount64();
    if (wasOpen && !open && G.due < now + FIRST_CHECK) G.due = now + FIRST_CHECK;
    wasOpen = open;
    if (!open && !G.busy && now >= G.due && KeepLatest()) {
        /* removed on purpose? then only the menu brings it back */
        if (FindNohBoard(exe) && CanUpdate()) StartUpdate(FALSE);
        else G.due = now + RETRY;
    }
    Redraw();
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
    if (G.installing) {
        G.openAfter = TRUE;
        TrayBalloon(G.main, TRAY_ID, APP_NAME, L"NohBoard is being updated. It opens in a moment.", FALSE);
        return;
    }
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
    }
    if (CanUpdate())
        AppendMenuW(m, MF_STRING | (G.busy ? MF_GRAYED : 0), ID_GET, G.busy ? L"Looking for a new version…" :
                    have ? L"Check for a new version" : L"Install NohBoard");
    AppendMenuW(m, MF_STRING | (KeepLatest() ? MF_CHECKED : 0), ID_KEEP, L"Always use the latest NohBoard");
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
    case ID_GET:       StartUpdate(TRUE); break;
    case ID_KEEP:      G.ini.SetInt(L"nohboard", L"keep_latest", !KeepLatest()); G.due = 0; break;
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
    case WM_TIMER: Tick(); return 0;
    case WM_DONE: Done((int)wp); return 0;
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
    G.due = GetTickCount64() + FIRST_CHECK;
    SetTimer(G.main, 1, 2000, NULL);
    MSG msg;
    while (GetMessageW(&msg, NULL, 0, 0) > 0) { TranslateMessage(&msg); DispatchMessageW(&msg); }
    if (G.icon) DestroyIcon(G.icon);
    GdiplusShutdown(gdip);
    return 0;
}
