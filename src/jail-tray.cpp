/* jail-tray.cpp — Laptop Jail: lock distracting sites for a time you choose.
 *
 * The idea is the kitchen-safe phone box with a timer and two keys. You set the
 * time, close the lid, and that is it: no "off" button. The two keys are for a
 * real need: two per calendar month, and the box opens 5 minutes after you use
 * one, long enough for an impulse to pass.
 *
 * The lock itself is held by the achma-guard service, not by this icon.
 */
#define APP_NAME   L"Laptop Jail"
#define RUN_NAME   L"AchmaJailTray"
#define WND_CLASS  L"AchmaJailTray.Main"
#define MUTEX_NAME L"Local\\AchmaJailTray.Single"
#define INI_NAME   L"jail-tray.ini"
#include "guard-tray.h"

struct Category { const wchar_t *key, *label; BOOL on; const char *sites; };
static const Category CATS[] = {
 { L"social", L"Social media", TRUE,
   "facebook.com,web.facebook.com,fb.com,fb.watch,instagram.com,tiktok.com,vm.tiktok.com,twitter.com,mobile.twitter.com,x.com,t.co,"
   "threads.net,threads.com,snapchat.com,web.snapchat.com,reddit.com,old.reddit.com,new.reddit.com,redd.it,pinterest.com,"
   "fr.pinterest.com,linkedin.com,ma.linkedin.com,tumblr.com,quora.com,fr.quora.com,bsky.app,mastodon.social,vk.com,9gag.com,"
   "discord.com,discordapp.com,gateway.discord.gg,discord.gg" },
 { L"video", L"YouTube, streaming", TRUE,
   "youtube.com,music.youtube.com,studio.youtube.com,tv.youtube.com,youtu.be,youtube-nocookie.com,youtubekids.com,netflix.com,"
   "twitch.tv,player.twitch.tv,kick.com,dailymotion.com,vimeo.com,player.vimeo.com,primevideo.com,disneyplus.com,shahid.mbc.net,"
   "shahid.net,crunchyroll.com,rumble.com,odysee.com" },
 { L"github", L"GitHub", TRUE, "github.com,gist.github.com,github.dev,gitlab.com" },
 { L"news", L"News, forums", TRUE,
   "hespress.com,fr.hespress.com,en.hespress.com,le360.ma,fr.le360.ma,news.ycombinator.com,goud.ma,chouftv.ma,hibapress.com,"
   "koora.com,kooora.com,elbotola.com,msn.com" },
 { L"shopping", L"Shopping", TRUE,
   "jumia.ma,avito.ma,amazon.com,amazon.fr,amazon.es,aliexpress.com,fr.aliexpress.com,ar.aliexpress.com,temu.com,shein.com,fr.shein.com,ebay.com,ebay.fr" },
 { L"games", L"Games", TRUE,
   "store.steampowered.com,steamcommunity.com,epicgames.com,store.epicgames.com,roblox.com,chess.com,lichess.org,poki.com,crazygames.com,y8.com" },
 { L"messaging", L"WhatsApp, Telegram, Messenger", FALSE,
   "web.whatsapp.com,whatsapp.com,web.telegram.org,telegram.org,t.me,messenger.com" },
};
static const int NCATS = (int)(sizeof CATS / sizeof CATS[0]);
static const int MINUTES[] = { 25, 50, 90, 120, 180, 240, 480 };
enum { ID_LOCK0 = ID_APP0, ID_CAT0 = ID_APP0 + 100, ID_KEY = ID_APP0 + 200, ID_LIST };

static BOOL CatOn(int i) { return G.ini.GetInt(L"categories", CATS[i].key, CATS[i].on); }

/* Keys of an .ini section, one site per line. "site" or "site=1" both work. */
static void AddSection(const wchar_t *name, char *out, size_t cap) {
    static wchar_t sec[16384];
    DWORD n = GetPrivateProfileSectionW(name, sec, 16384, G.ini.path);
    for (wchar_t *p = sec; n && *p; p += wcslen(p) + 1) {
        if (*p == L';' || *p == L'#') continue;
        char d[300] = "";
        WideCharToMultiByte(CP_UTF8, 0, p, -1, d, sizeof d - 1, NULL, NULL);
        char *eq = strchr(d, '='); if (eq) *eq = 0;
        if (strlen(out) + strlen(d) + 2 >= cap) return;
        strcat(out, d); strcat(out, ",");
    }
}

static void BuildList(char *out, size_t cap) {
    static char all[24000], allow[8000];
    all[0] = allow[0] = 0; out[0] = 0;
    for (int i = 0; i < NCATS; i++)
        if (CatOn(i)) { strcat(all, CATS[i].sites); strcat(all, ","); }
    AddSection(L"block", all, sizeof all);
    strcpy(allow, ","); AddSection(L"allow", allow, sizeof allow);
    for (char *t = strtok(all, ","); t; t = strtok(NULL, ",")) {
        char pat[320]; _snprintf(pat, sizeof pat, ",%s,", t); pat[sizeof pat - 1] = 0;
        if (strstr(allow, pat) || strlen(out) + strlen(t) + 2 >= cap) continue;
        if (out[0]) strcat(out, ",");
        strcat(out, t);
    }
}

static void Lock(int minutes) {
    wchar_t t[64], q[600];
    FmtSecs(minutes * 60, t, 64);
    BOOL more = G.st.jail > 0;
    _snwprintf(q, 600, more
        ? L"Make the lock last %ls from now?\n\nIt can get longer, never shorter."
        : L"Lock the distracting sites for %ls?\n\nThere is no off button. Restarting the PC does not end it. "
          L"The only early way out is an emergency key: %d left this month, and it opens after 5 minutes.\n\n"
          L"Finish or save what you are doing on those sites first.", t, G.st.keys);
    q[599] = 0;
    if (MessageBoxW(NULL, q, APP_NAME, MB_ASK) != IDYES) return;
    static char cmd[GUARD_MSG_MAX - 64], list[GUARD_MSG_MAX - 128];
    BuildList(list, sizeof list);
    _snprintf(cmd, sizeof cmd, "JAIL %d %s", minutes, list); cmd[sizeof cmd - 1] = 0;
    if (Do(cmd) && !more)
        TrayBalloon(G.main, TRAY_ID, L"Locked. Good focus.", L"Reload or close tabs that were already open on those sites.", FALSE);
}

static void DrawIcon(Graphics &g, float z) {
    BOOL locked = G.online && G.st.jail > 0;
    COLORREF col = !G.online ? C_LINE2 : !locked ? C_DIM : G.st.release ? C_VERD : C_SAFF;
    Tile(g, z, locked ? col : C_LINE2);
    float bx = z * 0.24f, bw = z * 0.52f, by = z * 0.46f, bh = z * 0.34f;
    Pen sh(C(col), z * 0.10f);
    float sx = locked ? z * 0.34f : z * 0.42f;                  /* open shackle sits to the side */
    g.DrawArc(&sh, sx, z * 0.18f, z * 0.32f, z * 0.36f, 180, 180);
    g.DrawLine(&sh, sx, z * 0.35f, sx, locked ? by + 1 : z * 0.42f);
    g.DrawLine(&sh, sx + z * 0.32f, z * 0.35f, sx + z * 0.32f, by + 1);
    SolidBrush back(C(locked ? C_LINE2 : col)), front(C(col));
    g.FillRectangle(&back, bx, by, bw, bh);
    if (locked) {       /* the body empties as time passes */
        float f = G.st.total > 0 ? (float)Left(G.st.jail) / G.st.total : 1;
        if (f > 1) f = 1;
        g.FillRectangle(&front, bx, by + bh * (1 - f), bw, bh * f);
    }
}

static void FillTip(wchar_t *tip, size_t cap) {
    wchar_t t[64]; FmtSecs(Left(G.st.jail), t, 64);
    if (!G.online) _snwprintf(tip, cap, L"Laptop Jail — guard service not running");
    else if (G.st.jail <= 0) _snwprintf(tip, cap, L"Laptop Jail — open");
    else _snwprintf(tip, cap, G.st.release ? L"Laptop Jail — key used, opens in %ls" : L"Laptop Jail — locked, %ls left", t);
    tip[cap - 1] = 0;
}

static void BuildMenu(HMENU m) {
    wchar_t t[160], d[64];
    BOOL locked = G.st.jail > 0;
    FmtSecs(Left(G.st.jail), d, 64);
    _snwprintf(t, 160, !locked ? L"Open" : G.st.release ? L"Key used: opens in %ls" : L"Locked: %ls left", d); t[159] = 0;
    AppendMenuW(m, MF_STRING | MF_GRAYED, 0, t);
    AppendMenuW(m, MF_SEPARATOR, 0, NULL);
    if (!G.st.release) {
        HMENU l = locked ? CreatePopupMenu() : m;
        for (int i = 0; i < (int)ARRAYSIZE(MINUTES); i++) {
            if (locked && MINUTES[i] * 60 <= G.st.jail) continue;
            FmtSecs(MINUTES[i] * 60, d, 64);
            _snwprintf(t, 160, locked ? L"%ls from now" : L"Lock for %ls", d); t[159] = 0;
            AppendMenuW(l, MF_STRING, ID_LOCK0 + i, t);
        }
        if (locked) {
            AppendMenuW(m, MF_POPUP | (GetMenuItemCount(l) ? 0 : MF_GRAYED), (UINT_PTR)l, L"Lock longer");
            _snwprintf(t, 160, L"Use an emergency key… (%d left this month)", G.st.keys); t[159] = 0;
            AppendMenuW(m, MF_STRING | (G.st.keys > 0 && G.st.jail > KEY_DELAY_SEC ? 0 : MF_GRAYED), ID_KEY, t);
        }
        AppendMenuW(m, MF_SEPARATOR, 0, NULL);
    }
    HMENU c = CreatePopupMenu();
    for (int i = 0; i < NCATS; i++)
        AppendMenuW(c, MF_STRING | (CatOn(i) ? MF_CHECKED : 0) | (locked ? MF_GRAYED : 0), ID_CAT0 + i, CATS[i].label);
    AppendMenuW(c, MF_SEPARATOR, 0, NULL);
    AppendMenuW(c, MF_STRING, ID_LIST, L"Add or allow a site…");
    AppendMenuW(m, MF_POPUP, (UINT_PTR)c, L"What gets locked");
}

static void OnCommand(UINT id) {
    if (id >= ID_LOCK0 && id < ID_LOCK0 + ARRAYSIZE(MINUTES)) Lock(MINUTES[id - ID_LOCK0]);
    else if (id >= ID_CAT0 && id < ID_CAT0 + (UINT)NCATS) {
        int i = id - ID_CAT0;
        G.ini.SetInt(L"categories", CATS[i].key, !CatOn(i));
    } else if (id == ID_KEY) {
        wchar_t q[300];
        _snwprintf(q, 300, L"Use an emergency key?\n\nThe lock opens in 5 minutes. You will have %d left this month.", G.st.keys - 1);
        q[299] = 0;
        if (MessageBoxW(NULL, q, APP_NAME, MB_ASK) == IDYES) Do("KEY");
    } else if (id == ID_LIST) {
        wchar_t probe[8];
        if (!GetPrivateProfileSectionW(L"block", probe, 8, G.ini.path)) {
            WritePrivateProfileStringW(L"block", L"; one site per line, without the ;", L"1", G.ini.path);
            WritePrivateProfileStringW(L"block", L"; example.com", L"1", G.ini.path);
            WritePrivateProfileStringW(L"allow", L"; never lock these, even if a category has them", L"1", G.ini.path);
            WritePrivateProfileStringW(L"allow", L"; linkedin.com", L"1", G.ini.path);
        }
        ShellExecuteW(NULL, L"open", L"notepad.exe", G.ini.path, NULL, SW_SHOWNORMAL);
    }
}

static void OnChange(const GuardStatus &was) {
    if (was.jail > 0 && G.st.jail <= 0) TrayBalloon(G.main, TRAY_ID, L"The jail is open", L"Time is up. Well done.", TRUE);
}
