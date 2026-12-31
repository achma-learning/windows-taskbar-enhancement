/* launcher-tray.cpp — a menu of web apps, one click from the notification area.
 *
 * One source, two programs: AI Hub (catalog-ai.h) and Google Hub
 * (catalog-google.h, built with -DGOOGLE_HUB). To add an entry, edit the catalogue.
 *
 *   Left click   → favourites, then every entry
 *   Hotkey       → your default entry, from anywhere (Ctrl+Alt+A / Ctrl+Alt+G)
 *   Right click  → default, favourites, app-window mode, left-click behaviour,
 *                  hotkey, your own links, start with Windows
 *
 * "App window" opens the site through a Chromium browser's --app= mode (Edge,
 * Chrome, Brave, Vivaldi): its own window and taskbar button, no tabs. With no
 * Chromium browser installed it opens a tab in the default browser.
 *
 * Your own links go in %APPDATA%\AchmaTray\<app>.ini:
 *     [custom]
 *     My GPT=https://chatgpt.com/g/g-xxxx
 */
#include "common.h"
#include <objidl.h>
#include <algorithm>
#include <gdiplus.h>
#include <shlwapi.h>
#include "resource.h"

using namespace Gdiplus;

#define TRAY_ID    1
#define WM_TRAY    (WM_APP + 1)
#define WM_POKE    (WM_APP + 9)
#define HOTKEY_ID  1

/* ── the catalogue ─────────────────────────────────────────────────── */
struct Builtin { const wchar_t *id, *name, *provider, *group, *url, *app; COLORREF color; BOOL fav; };
#ifdef GOOGLE_HUB
#include "catalog-google.h"
#else
#include "catalog-ai.h"
#endif
struct Service { wchar_t id[32], name[64], provider[48], url[512]; const wchar_t *group, *app; COLORREF color; BOOL fav; };
#include "google-icons.h"
static const int NBUILTIN = (int)(sizeof BUILTIN / sizeof BUILTIN[0]);

#define MAX_SERVICES 128
#define LIST_CAP 4096        /* favourites, as text */
static Service g_svc[MAX_SERVICES];
static int g_nsvc;
static HBITMAP g_bmp[MAX_SERVICES];

/* command ids */
enum {
    ID_OPEN_DEFAULT = 100, ID_HUBPAGE, ID_APPWIN, ID_HOTKEY, ID_LEFT_LIST, ID_LEFT_DEFAULT,
    ID_CUSTOM, ID_AUTOSTART, ID_EXIT,
    ID_LAUNCH0 = 1000, ID_DEFAULT0 = 2000, ID_FAV0 = 3000,
};

static struct {
    HINSTANCE inst;
    HWND main;
    Ini ini;
    UINT msgTaskbarCreated;
    double s;
    HICON icon;
    wchar_t def[32];        /* default assistant id */
    BOOL appWindow, hotkey, leftOpensDefault;
    BOOL hotkeyOk;
    ULONG_PTR gdip;
} G;

static inline int S(double v) { return (int)floor(v * G.s + 0.5); }

/* ── settings ──────────────────────────────────────────────────────── */

static int FindService(const wchar_t *id) {
    for (int i = 0; i < g_nsvc; i++) if (_wcsicmp(g_svc[i].id, id) == 0) return i;
    return -1;
}

static BOOL InList(const wchar_t *list, const wchar_t *id) {
    wchar_t pat[40]; _snwprintf(pat, 40, L",%ls,", id); pat[39] = 0;
    wchar_t wrapped[LIST_CAP + 4]; _snwprintf(wrapped, LIST_CAP + 4, L",%ls,", list); wrapped[LIST_CAP + 3] = 0;
    return wcsstr(wrapped, pat) != NULL;
}

static void MakeMenuBitmaps(void);

/* Re-read every time a menu opens, so an edit to the .ini shows up without
   a restart. Cheap: one small file. */
static void LoadSettings(void) {
    Ini &I = G.ini;
    g_nsvc = 0;
    wchar_t favs[LIST_CAP];
    I.GetStr(L"hub", L"favorites", L"\x01", favs, LIST_CAP);
    BOOL haveFavs = favs[0] != 1;
    /* Entries added by an update are not in a favourites list saved before it.
       "known" says which entries that list was a choice about; the others keep
       their built-in default instead of silently counting as "not a favourite". */
    wchar_t known[LIST_CAP];
    I.GetStr(L"hub", L"known", L"chatgpt,claude,gemini,deepseek,perplexity,notebooklm,grok,kimi,mistral,"
             L"qwen,aistudio,copilot,metaai,huggingchat,poe", known, LIST_CAP);
    for (int i = 0; i < NBUILTIN && g_nsvc < MAX_SERVICES; i++) {
        Service &s = g_svc[g_nsvc++];
        wcopy(s.id, 32, BUILTIN[i].id); wcopy(s.name, 64, BUILTIN[i].name);
        wcopy(s.provider, 48, BUILTIN[i].provider); wcopy(s.url, 512, BUILTIN[i].url);
        s.color = BUILTIN[i].color; s.group = BUILTIN[i].group; s.app = BUILTIN[i].app;
        s.fav = haveFavs && InList(known, s.id) ? InList(favs, s.id) : BUILTIN[i].fav;
    }
    /* [custom] Name=URL — only http(s) URLs are accepted */
    wchar_t sec[8192];
    DWORD n = GetPrivateProfileSectionW(L"custom", sec, 8192, I.path);
    static const COLORREF palette[] = { RGB(0x7c,0x5c,0xff), RGB(0x00,0xb4,0xff), RGB(0xe8,0xa3,0x3d), RGB(0x4f,0xb0,0x9a), RGB(0xc9,0x6a,0x4e) };
    int k = 0;
    for (wchar_t *p = sec; n && *p && g_nsvc < MAX_SERVICES; p += wcslen(p) + 1) {
        if (*p == L';' || *p == L'#') continue;
        wchar_t *eq = wcschr(p, L'=');
        if (!eq) continue;
        *eq = 0;
        const wchar_t *name = p, *url = eq + 1;
        while (*url == L' ') url++;
        if (_wcsnicmp(url, L"https://", 8) && _wcsnicmp(url, L"http://", 7)) { *eq = L'='; continue; }
        Service &s = g_svc[g_nsvc++];
        _snwprintf(s.id, 32, L"custom%d", k); s.id[31] = 0;
        wcopy(s.name, 64, name); wcopy(s.provider, 48, L"custom"); wcopy(s.url, 512, url); s.group = NULL; s.app = NULL;
        /* trim trailing spaces from the name */
        for (int j = (int)wcslen(s.name) - 1; j >= 0 && s.name[j] == L' '; j--) s.name[j] = 0;
        s.color = palette[k % 5];
        s.fav = haveFavs ? InList(favs, s.id) : TRUE;
        *eq = L'=';
        k++;
    }
    I.GetStr(L"hub", L"default", DEFAULT_ID, G.def, 32);
    if (FindService(G.def) < 0) wcopy(G.def, 32, DEFAULT_ID);
    G.appWindow = I.GetInt(L"hub", L"app_window", 1);
    G.hotkey = I.GetInt(L"hub", L"hotkey", 1);
    G.leftOpensDefault = I.GetInt(L"hub", L"left_click_opens_default", 0);
    MakeMenuBitmaps();
}

static void SaveFavorites(void) {
    wchar_t list[LIST_CAP] = L"";
    for (int i = 0; i < g_nsvc; i++) {
        if (!g_svc[i].fav) continue;
        if (wcslen(list) + wcslen(g_svc[i].id) + 2 >= LIST_CAP) break;
        if (list[0]) wcscat(list, L",");
        wcscat(list, g_svc[i].id);
    }
    G.ini.SetStr(L"hub", L"favorites", list);
    wchar_t known[LIST_CAP] = L"";
    for (int i = 0; i < NBUILTIN; i++) {
        if (wcslen(known) + wcslen(BUILTIN[i].id) + 2 >= LIST_CAP) break;
        if (known[0]) wcscat(known, L",");
        wcscat(known, BUILTIN[i].id);
    }
    G.ini.SetStr(L"hub", L"known", known);
}

/* ── browser: find a Chromium for --app= windows ───────────────────── */

static BOOL AppPath(const wchar_t *exe, wchar_t *out) {
    wchar_t key[200];
    _snwprintf(key, 200, L"SOFTWARE\\Microsoft\\Windows\\CurrentVersion\\App Paths\\%ls", exe); key[199] = 0;
    HKEY roots[] = { HKEY_CURRENT_USER, HKEY_LOCAL_MACHINE };
    for (HKEY root : roots) {
        DWORD size = MAX_PATH * sizeof(wchar_t), type = 0;
        if (RegGetValueW(root, key, NULL, RRF_RT_REG_SZ, &type, out, &size) == ERROR_SUCCESS &&
            GetFileAttributesW(out) != INVALID_FILE_ATTRIBUTES)
            return TRUE;
    }
    return FALSE;
}

/* Prefer the default browser if it is a Chromium; else Edge, Chrome, Brave. */
static BOOL FindAppBrowser(wchar_t *out) {
    wchar_t def[MAX_PATH]; DWORD n = MAX_PATH;
    if (SUCCEEDED(AssocQueryStringW(ASSOCF_NONE, ASSOCSTR_EXECUTABLE, L"http", L"open", def, &n))) {
        const wchar_t *base = wcsrchr(def, L'\\'); base = base ? base + 1 : def;
        static const wchar_t *chromium[] = { L"msedge.exe", L"chrome.exe", L"brave.exe", L"vivaldi.exe", L"chromium.exe", NULL };
        for (int i = 0; chromium[i]; i++)
            if (_wcsicmp(base, chromium[i]) == 0 && GetFileAttributesW(def) != INVALID_FILE_ATTRIBUTES) {
                wcopy(out, MAX_PATH, def);
                return TRUE;
            }
    }
    return AppPath(L"msedge.exe", out) || AppPath(L"chrome.exe", out) || AppPath(L"brave.exe", out);
}

static void Launch(int i) {
    if (i < 0 || i >= g_nsvc) return;
    const wchar_t *url = g_svc[i].url;
    if (g_svc[i].app) {     /* installed program first, its web page otherwise */
        wchar_t path[MAX_PATH];
        DWORD n = ExpandEnvironmentStringsW(g_svc[i].app, path, MAX_PATH);
        if (n && n <= MAX_PATH && GetFileAttributesW(path) != INVALID_FILE_ATTRIBUTES &&
            (INT_PTR)ShellExecuteW(NULL, L"open", path, NULL, NULL, SW_SHOWNORMAL) > 32) return;
    }
    if (G.appWindow) {
        wchar_t exe[MAX_PATH], args[600];
        if (FindAppBrowser(exe)) {
            _snwprintf(args, 600, L"--app=\"%ls\"", url); args[599] = 0;
            if ((INT_PTR)ShellExecuteW(NULL, L"open", exe, args, NULL, SW_SHOWNORMAL) > 32) return;
        }
    }
    ShellExecuteW(NULL, L"open", url, NULL, NULL, SW_SHOWNORMAL);
}

/* ── icons ─────────────────────────────────────────────────────────── */

static void RoundRectPath(GraphicsPath &p, float x, float y, float w, float h, float r) {
    p.AddArc(x, y, 2 * r, 2 * r, 180, 90);
    p.AddArc(x + w - 2 * r, y, 2 * r, 2 * r, 270, 90);
    p.AddArc(x + w - 2 * r, y + h - 2 * r, 2 * r, 2 * r, 0, 90);
    p.AddArc(x, y + h - 2 * r, 2 * r, 2 * r, 90, 90);
    p.CloseFigure();
}

/* A 32-bpp premultiplied DIB, the only kind a menu draws with alpha. */
static HBITMAP ToMenuBitmap(Bitmap &src, int size) {
    BITMAPINFO bi = {};
    bi.bmiHeader.biSize = sizeof bi.bmiHeader;
    bi.bmiHeader.biWidth = size; bi.bmiHeader.biHeight = -size;
    bi.bmiHeader.biPlanes = 1; bi.bmiHeader.biBitCount = 32; bi.bmiHeader.biCompression = BI_RGB;
    void *bits = NULL;
    HBITMAP h = CreateDIBSection(NULL, &bi, DIB_RGB_COLORS, &bits, NULL, 0);
    if (!h) return NULL;
    BitmapData d;
    Rect r(0, 0, size, size);
    if (src.LockBits(&r, ImageLockModeRead, PixelFormat32bppPARGB, &d) == Ok) {
        for (int y = 0; y < size; y++)
            memcpy((BYTE *)bits + y * size * 4, (BYTE *)d.Scan0 + y * d.Stride, size * 4);
        src.UnlockBits(&d);
    }
    return h;
}

/* Google's own product icons, one picture with a cell for each. */
static Bitmap *GoogleIcons(void) {
    static Bitmap *sheet;
    if (sheet) return sheet;
    HRSRC r = FindResourceW(G.inst, MAKEINTRESOURCEW(IDR_GICONS), MAKEINTRESOURCEW(10) /* RT_RCDATA */);
    HGLOBAL g = r ? LoadResource(G.inst, r) : NULL;
    DWORD n = r ? SizeofResource(G.inst, r) : 0;
    HGLOBAL mem = g && n ? GlobalAlloc(GMEM_MOVEABLE, n) : NULL;
    if (!mem) return NULL;
    memcpy(GlobalLock(mem), LockResource(g), n);
    GlobalUnlock(mem);
    IStream *st = NULL;             /* stays open: GDI+ reads from it later */
    if (FAILED(CreateStreamOnHGlobal(mem, TRUE, &st))) return NULL;
    Bitmap *b = Bitmap::FromStream(st);
    if (b && b->GetLastStatus() == Ok) sheet = b;
    return sheet;
}

/* The product's icon, or a coloured tile with the initial, as on the hub page. */
static HBITMAP ServiceBitmap(const Service &s, int size) {
    for (const auto &gi : GICONS) {
        Bitmap *sheet = wcscmp(gi.id, s.id) ? NULL : GoogleIcons();
        if (!sheet) continue;
        Bitmap b(size, size, PixelFormat32bppPARGB);
        Graphics g(&b);
        g.Clear(Color(0, 0, 0, 0));
        g.SetInterpolationMode(InterpolationModeHighQualityBicubic);
        g.SetPixelOffsetMode(PixelOffsetModeHighQuality);
        g.DrawImage(sheet, Rect(0, 0, size, size), gi.cell % GICON_COLS * GICON_CELL, gi.cell / GICON_COLS * GICON_CELL,
                    GICON_CELL, GICON_CELL, UnitPixel);
        return ToMenuBitmap(b, size);
    }
    Bitmap b(size, size, PixelFormat32bppPARGB);
    Graphics g(&b);
    g.SetSmoothingMode(SmoothingModeAntiAlias);
    g.SetTextRenderingHint(TextRenderingHintAntiAliasGridFit);
    g.Clear(Color(0, 0, 0, 0));
    GraphicsPath p;
    RoundRectPath(p, 0.5f, 0.5f, size - 1.0f, size - 1.0f, size * 0.26f);
    SolidBrush fill(Color(255, GetRValue(s.color), GetGValue(s.color), GetBValue(s.color)));
    g.FillPath(&fill, &p);
    wchar_t ch[2] = { s.name[0], 0 };
    FontFamily fam(L"Segoe UI");
    Font f(fam.IsAvailable() ? L"Segoe UI" : L"Tahoma", size * 0.62f, FontStyleBold, UnitPixel);
    StringFormat sf;
    sf.SetAlignment(StringAlignmentCenter);
    sf.SetLineAlignment(StringAlignmentCenter);
    SolidBrush white(Color(255, 255, 255, 255));
    g.DrawString(ch, 1, &f, RectF(0, size * 0.03f, (float)size, (float)size), &sf, &white);
    return ToMenuBitmap(b, size);
}

static void MakeMenuBitmaps(void) {
    for (int i = 0; i < MAX_SERVICES; i++) if (g_bmp[i]) { DeleteObject(g_bmp[i]); g_bmp[i] = NULL; }
    int size = GetSystemMetrics(SM_CYMENUCHECK);
    if (size < S(20)) size = S(20);     /* logos need more room than ticks */
    for (int i = 0; i < g_nsvc; i++) g_bmp[i] = ServiceBitmap(g_svc[i], size);
}

#ifdef GOOGLE_HUB
/* The icon in the .ico file, at the exact size the tray wants. */
static HICON MakeTrayIcon(int size) {
    return (HICON)LoadImageW(G.inst, MAKEINTRESOURCEW(IDI_APP), IMAGE_ICON, size, size, 0);
}
#else
/* The tray icon: violet→blue tile with a four-point spark (the hub's ✦). */
static HICON MakeTrayIcon(int size) {
    Bitmap b(size, size, PixelFormat32bppARGB);
    Graphics g(&b);
    g.SetSmoothingMode(SmoothingModeAntiAlias);
    g.Clear(Color(0, 0, 0, 0));
    float z = (float)size;
    GraphicsPath p;
    RoundRectPath(p, 0.5f, 0.5f, z - 1, z - 1, z * 0.28f);
    LinearGradientBrush lg(PointF(0, 0), PointF(z, z), Color(255, 0x7c, 0x5c, 0xff), Color(255, 0x4f, 0x8c, 0xff));
    g.FillPath(&lg, &p);
    float c = z / 2, R = z * 0.34f, r = z * 0.085f;
    PointF star[8] = { PointF(c, c - R), PointF(c + r, c - r), PointF(c + R, c), PointF(c + r, c + r),
                       PointF(c, c + R), PointF(c - r, c + r), PointF(c - R, c), PointF(c - r, c - r) };
    SolidBrush w(Color(255, 255, 255, 255));
    g.FillPolygon(&w, star, 8);
    HICON ic = NULL;
    b.GetHICON(&ic);
    return ic;
}
#endif

/* ── hotkey ────────────────────────────────────────────────────────── */

static void ApplyHotkey(BOOL announceFailure) {
    UnregisterHotKey(G.main, HOTKEY_ID);
    G.hotkeyOk = FALSE;
    if (!G.hotkey) return;
    /* MOD_NOREPEAT is Windows 7+; holding the keys must not open ten windows */
    G.hotkeyOk = RegisterHotKey(G.main, HOTKEY_ID, MOD_CONTROL | MOD_ALT | 0x4000, HOTKEY_VK);
    if (!G.hotkeyOk && announceFailure)
        TrayBalloon(G.main, TRAY_ID, HOTKEY_TEXT L" is taken",
                    L"Another program already uses " HOTKEY_TEXT L". The tray menu still works.", FALSE);
}

static void UpdateTip(void) {
    int d = FindService(G.def);
    wchar_t tip[128];
    if (G.hotkey && G.hotkeyOk) _snwprintf(tip, 128, APP_NAME L" — click to launch\n" HOTKEY_TEXT L": %ls", d >= 0 ? g_svc[d].name : L"");
    else _snwprintf(tip, 128, APP_NAME L" — click to launch");
    tip[127] = 0;
    TrayUpdate(G.main, TRAY_ID, NULL, tip);
}

/* ── menus ─────────────────────────────────────────────────────────── */

static void AddItem(HMENU m, UINT id, const wchar_t *text, int svc, UINT state) {
    MENUITEMINFOW mi = {};
    mi.cbSize = sizeof mi;
    mi.fMask = MIIM_ID | MIIM_STRING | MIIM_STATE | MIIM_FTYPE | (svc >= 0 && g_bmp[svc] ? MIIM_BITMAP : 0);
    mi.fType = MFT_STRING;
    mi.wID = id;
    mi.dwTypeData = (LPWSTR)text;
    mi.fState = state;
    if (svc >= 0) mi.hbmpItem = g_bmp[svc];
    InsertMenuItemW(m, GetMenuItemCount(m), TRUE, &mi);
}

static void BreakColumn(HMENU m, int pos) {
    MENUITEMINFOW mi = {};
    mi.cbSize = sizeof mi; mi.fMask = MIIM_FTYPE; mi.fType = MFT_STRING | MFT_MENUBARBREAK;
    SetMenuItemInfoW(m, pos, TRUE, &mi);
}

static void AddLabel(HMENU m, const wchar_t *text) {
    AddItem(m, 0, text, -1, MFS_DISABLED);
}

static UINT Track(HMENU m, POINT pt) {
    SetForegroundWindow(G.main);    /* or the menu will not close on an outside click */
    UINT flags = TPM_RIGHTBUTTON | TPM_RETURNCMD | TPM_NONOTIFY;
    flags |= GetSystemMetrics(SM_MENUDROPALIGNMENT) ? TPM_RIGHTALIGN : TPM_LEFTALIGN;
    UINT cmd = (UINT)TrackPopupMenu(m, flags, pt.x, pt.y, 0, G.main, NULL);
    PostMessageW(G.main, WM_NULL, 0, 0);
    return cmd;
}

/* Left click: favourites, then everything else. */
static void ShowLauncher(POINT pt) {
    LoadSettings();
    HMENU m = CreatePopupMenu();
    int d = FindService(G.def);
    BOOL anyFav = FALSE;
#ifdef GOOGLE_HUB
    const wchar_t *last = NULL;
#endif
    for (int i = 0; i < g_nsvc; i++) {
        if (!g_svc[i].fav) continue;
#ifdef GOOGLE_HUB   /* a line where the next group starts */
        const wchar_t *gr = g_svc[i].group;
        if (anyFav && gr != last && !(gr && last && !wcscmp(gr, last))) AppendMenuW(m, MF_SEPARATOR, 0, NULL);
        last = gr;
#endif
        AddItem(m, ID_LAUNCH0 + i, g_svc[i].name, i, i == d ? MFS_DEFAULT : 0);
        anyFav = TRUE;
    }
    if (anyFav) AppendMenuW(m, MF_SEPARATOR, 0, NULL);
    /* one submenu per group, in catalogue order; ungrouped entries share the first */
    const wchar_t *done[16]; int nd = 0;
    for (int pass = 0; pass < 2; pass++)
        for (int i = 0; i < g_nsvc; i++) {
            const wchar_t *gr = g_svc[i].group;
            if ((pass == 0) != (gr == NULL)) continue;
            BOOL seen = FALSE;
            for (int k = 0; k < nd; k++) if (done[k] == gr || (done[k] && gr && !wcscmp(done[k], gr))) seen = TRUE;
            if (seen || nd == 16) continue;
            done[nd++] = gr;
            HMENU sub = CreatePopupMenu();
            for (int j = i; j < g_nsvc; j++) {
                const wchar_t *gj = g_svc[j].group;
                if (gj != gr && !(gj && gr && !wcscmp(gj, gr))) continue;
                wchar_t t[128];
                _snwprintf(t, 128, g_svc[j].provider[0] ? L"%ls\t%ls" : L"%ls", g_svc[j].name, g_svc[j].provider); t[127] = 0;
                AddItem(sub, ID_LAUNCH0 + j, t, j, j == d ? MFS_DEFAULT : 0);
            }
            AppendMenuW(m, MF_POPUP, (UINT_PTR)sub, gr ? gr : LIST_LABEL);
        }
#ifdef HUB_PAGE
    AppendMenuW(m, MF_STRING, ID_HUBPAGE, L"Open " APP_NAME L" page");
#endif
    UINT cmd = Track(m, pt);
    DestroyMenu(m);
    if (cmd) SendMessageW(G.main, WM_COMMAND, cmd, 0);
}

/* Right click: settings. */
static void ShowOptions(POINT pt) {
    LoadSettings();
    int d = FindService(G.def);
    wchar_t exe[MAX_PATH];
    BOOL chromium = FindAppBrowser(exe);

    HMENU defs = CreatePopupMenu(), favs = CreatePopupMenu();
    for (int i = 0; i < g_nsvc; i++) {
        /* no brand tiles here: a tile would sit where the tick goes and hide it */
        AddItem(defs, ID_DEFAULT0 + i, g_svc[i].name, -1, 0);
        AddItem(favs, ID_FAV0 + i, g_svc[i].name, -1, g_svc[i].fav ? MFS_CHECKED : 0);
        if (i && i % 18 == 0) {     /* columns, not one list taller than the screen */
            BreakColumn(defs, i); BreakColumn(favs, i);
        }
    }
    /* radio bullets instead of ticks for the one-of-many list */
    if (d >= 0) CheckMenuRadioItem(defs, ID_DEFAULT0, ID_DEFAULT0 + g_nsvc - 1, ID_DEFAULT0 + d, MF_BYCOMMAND);

    HMENU left = CreatePopupMenu();
    AppendMenuW(left, MF_STRING, ID_LEFT_LIST, L"Shows the launcher list");
    wchar_t t[160];
    _snwprintf(t, 160, L"Opens %ls directly", d >= 0 ? g_svc[d].name : L"the default"); t[159] = 0;
    AppendMenuW(left, MF_STRING, ID_LEFT_DEFAULT, t);
    CheckMenuRadioItem(left, ID_LEFT_LIST, ID_LEFT_DEFAULT, G.leftOpensDefault ? ID_LEFT_DEFAULT : ID_LEFT_LIST, MF_BYCOMMAND);

    HMENU m = CreatePopupMenu();
    _snwprintf(t, 160, L"Open %ls%ls", d >= 0 ? g_svc[d].name : L"", G.hotkey && G.hotkeyOk ? L"\t" HOTKEY_TEXT : L"");
    t[159] = 0;
    AddItem(m, ID_OPEN_DEFAULT, t, d, MFS_DEFAULT);
#ifdef HUB_PAGE
    AppendMenuW(m, MF_STRING, ID_HUBPAGE, L"Open " APP_NAME L" page");
#endif
    AppendMenuW(m, MF_SEPARATOR, 0, NULL);
    AddLabel(m, L"Settings");
    AppendMenuW(m, MF_POPUP, (UINT_PTR)defs, L"Default " WORD_ONE);
    AppendMenuW(m, MF_POPUP, (UINT_PTR)favs, L"Favourites");
    AppendMenuW(m, MF_POPUP, (UINT_PTR)left, L"Left click");
    AppendMenuW(m, MF_STRING | (chromium ? (G.appWindow ? MF_CHECKED : 0) : MF_GRAYED), ID_APPWIN,
                chromium ? L"Open as app window (no tabs)" : L"Open as app window (needs Edge or Chrome)");
    AppendMenuW(m, MF_STRING | (G.hotkey ? MF_CHECKED : 0), ID_HOTKEY,
                G.hotkey && !G.hotkeyOk ? L"Hotkey " HOTKEY_TEXT L" (taken by another app)" : L"Hotkey " HOTKEY_TEXT);
    AppendMenuW(m, MF_STRING, ID_CUSTOM, L"Add your own " WORD_MANY L"…");
    AppendMenuW(m, MF_SEPARATOR, 0, NULL);
    AppendMenuW(m, MF_STRING | (AutostartGet(RUN_NAME) ? MF_CHECKED : 0), ID_AUTOSTART, L"Start with Windows");
    AppendMenuW(m, MF_STRING, ID_EXIT, L"Exit");
    UINT cmd = Track(m, pt);
    DestroyMenu(m);
    if (cmd) SendMessageW(G.main, WM_COMMAND, cmd, 0);
}

/* Open the .ini in Notepad, with a commented example the first time. */
static void EditCustom(void) {
    wchar_t probe[8];
    if (GetPrivateProfileSectionW(L"custom", probe, 8, G.ini.path) == 0) {
        /* written as commented-out lines: delete the leading ; to enable one */
        WritePrivateProfileStringW(L"custom", CUSTOM_EX1, CUSTOM_URL1, G.ini.path);
    }
    ShellExecuteW(NULL, L"open", L"notepad.exe", G.ini.path, NULL, SW_SHOWNORMAL);
}

/* ── main window ───────────────────────────────────────────────────── */

static LRESULT CALLBACK MainProc(HWND h, UINT m, WPARAM wp, LPARAM lp) {
    if (m == G.msgTaskbarCreated && m) {
        TrayAdd(h, TRAY_ID, WM_TRAY, G.icon, APP_NAME);
        UpdateTip();
        return 0;
    }
    switch (m) {
    case WM_TRAY:
        switch (LOWORD(lp)) {
        case WM_LBUTTONUP: {
            POINT pt; GetCursorPos(&pt);
            if (G.leftOpensDefault) { LoadSettings(); Launch(FindService(G.def)); }
            else ShowLauncher(pt);
            break;
        }
        case WM_RBUTTONUP: case WM_CONTEXTMENU: {
            POINT pt; GetCursorPos(&pt);
            ShowOptions(pt);
            break;
        }
        }
        return 0;
    case WM_HOTKEY:
        if (wp == HOTKEY_ID) { LoadSettings(); Launch(FindService(G.def)); }
        return 0;
    case WM_POKE: {     /* launched again while running: open the launcher where the mouse is */
        POINT pt; GetCursorPos(&pt);
        ShowLauncher(pt);
        return 0;
    }
    case WM_COMMAND: {
        UINT id = LOWORD(wp);
        if (id >= ID_LAUNCH0 && id < ID_LAUNCH0 + MAX_SERVICES) { Launch(id - ID_LAUNCH0); return 0; }
        if (id >= ID_DEFAULT0 && id < ID_DEFAULT0 + MAX_SERVICES) {
            int i = id - ID_DEFAULT0;
            if (i < g_nsvc) { G.ini.SetStr(L"hub", L"default", g_svc[i].id); wcopy(G.def, 32, g_svc[i].id); UpdateTip(); }
            return 0;
        }
        if (id >= ID_FAV0 && id < ID_FAV0 + MAX_SERVICES) {
            int i = id - ID_FAV0;
            if (i < g_nsvc) { g_svc[i].fav = !g_svc[i].fav; SaveFavorites(); }
            return 0;
        }
        switch (id) {
        case ID_OPEN_DEFAULT: Launch(FindService(G.def)); break;
#ifdef HUB_PAGE
        case ID_HUBPAGE:
            if (!OpenEmbeddedPage(IDR_PAGE, HUB_PAGE))
                MessageBoxW(NULL, L"Could not open the page.", APP_NAME, MB_ICONWARNING);
            break;
#endif
        case ID_APPWIN: G.appWindow = !G.appWindow; G.ini.SetInt(L"hub", L"app_window", G.appWindow); break;
        case ID_HOTKEY:
            G.hotkey = !G.hotkey; G.ini.SetInt(L"hub", L"hotkey", G.hotkey);
            ApplyHotkey(TRUE); UpdateTip();
            break;
        case ID_LEFT_LIST: G.leftOpensDefault = FALSE; G.ini.SetInt(L"hub", L"left_click_opens_default", 0); break;
        case ID_LEFT_DEFAULT: G.leftOpensDefault = TRUE; G.ini.SetInt(L"hub", L"left_click_opens_default", 1); break;
        case ID_CUSTOM: EditCustom(); break;
        case ID_AUTOSTART: AutostartSet(RUN_NAME, !AutostartGet(RUN_NAME)); break;
        case ID_EXIT: DestroyWindow(h); break;
        }
        return 0;
    }
    case WM_DESTROY:
        UnregisterHotKey(h, HOTKEY_ID);
        TrayRemove(h, TRAY_ID);
        PostQuitMessage(0);
        return 0;
    }
    return DefWindowProcW(h, m, wp, lp);
}

int WINAPI wWinMain(HINSTANCE inst, HINSTANCE, LPWSTR, int) {
    if (AlreadyRunning(MUTEX_NAME, WND_CLASS, WM_POKE)) return 0;
    EnableDpiAwareness();
    GdiplusStartupInput gsi;
    GdiplusStartup(&G.gdip, &gsi, NULL);

    G.inst = inst;
    G.s = SystemDpi() / 96.0;
    G.ini.Open(INI_NAME);
    LoadSettings();

    WNDCLASSEXW wc = { sizeof wc };
    wc.hInstance = inst;
    wc.lpfnWndProc = MainProc;
    wc.lpszClassName = WND_CLASS;
    wc.hIcon = (HICON)LoadImageW(inst, MAKEINTRESOURCEW(IDI_APP), IMAGE_ICON, GetSystemMetrics(SM_CXICON), GetSystemMetrics(SM_CYICON), 0);
    RegisterClassExW(&wc);
    G.main = CreateWindowExW(0, WND_CLASS, APP_NAME, 0, 0, 0, 0, 0, NULL, NULL, inst, NULL);
    G.msgTaskbarCreated = RegisterWindowMessageW(L"TaskbarCreated");

    G.icon = MakeTrayIcon(GetSystemMetrics(SM_CXSMICON));
    TrayAdd(G.main, TRAY_ID, WM_TRAY, G.icon, APP_NAME);
    ApplyHotkey(TRUE);
    UpdateTip();

    MSG msg;
    while (GetMessageW(&msg, NULL, 0, 0) > 0) {
        TranslateMessage(&msg);
        DispatchMessageW(&msg);
    }
    if (G.icon) DestroyIcon(G.icon);
    for (int i = 0; i < MAX_SERVICES; i++) if (g_bmp[i]) DeleteObject(g_bmp[i]);
    GdiplusShutdown(G.gdip);
    return 0;
}
