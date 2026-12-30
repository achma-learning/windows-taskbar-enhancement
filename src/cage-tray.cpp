/* cage-tray.cpp — Faraday Cage: cut the PC off the network from the tray.
 *
 *   Recommended   nothing can connect in; your own apps keep working
 *   Full          nothing in, nothing out
 *
 * Unlike Laptop Jail this is a switch: it can be lifted at any time. The
 * achma-guard service holds it, through Windows Firewall.
 */
#define APP_NAME   L"Faraday Cage"
#define RUN_NAME   L"AchmaCageTray"
#define WND_CLASS  L"AchmaCageTray.Main"
#define MUTEX_NAME L"Local\\AchmaCageTray.Single"
#define INI_NAME   L"cage-tray.ini"
#include "guard-tray.h"

enum { ID_OFF = ID_APP0, ID_IN, ID_FULL, ID_FULLT0 = ID_APP0 + 50 };
static const int MINUTES[] = { 15, 30, 60, 120, 240 };

static void DrawIcon(Graphics &g, float z) {
    int mode = G.online ? G.st.cage : 0;
    COLORREF col = !G.online ? C_LINE2 : mode == 2 ? C_TERRA : mode == 1 ? C_VERD : C_DIM;
    Tile(g, z, mode ? col : C_LINE2);
    /* a domed cage: grey off, green recommended, terracotta full */
    float l = z * 0.22f, w = z * 0.56f, top = z * 0.18f, bot = z * 0.80f;
    Pen p(C(col), z * 0.075f);
    g.DrawArc(&p, l, top, w, w, 180, 180);
    for (int i = 0; i < 3; i++) {
        float x = l + w * i / 2;
        g.DrawLine(&p, x, i == 1 ? top : top + w / 2, x, bot);
    }
    g.DrawLine(&p, l, bot, l + w, bot);
    if (mode == 2) g.DrawLine(&p, l, z * 0.56f, l + w, z * 0.56f);
}

static void FillTip(wchar_t *tip, size_t cap) {
    wchar_t t[64], left[80] = L"";
    if (G.st.cageleft > 0) { FmtSecs(Left(G.st.cageleft), t, 64); _snwprintf(left, 80, L", %ls left", t); left[79] = 0; }
    _snwprintf(tip, cap, L"Faraday Cage — %ls%ls", !G.online ? L"guard service not running" :
               G.st.cage == 2 ? L"full: no connections" : G.st.cage == 1 ? L"recommended: incoming blocked" : L"off",
               G.online ? left : L"");
    tip[cap - 1] = 0;
}

static void BuildMenu(HMENU m) {
    AppendMenuW(m, MF_STRING, ID_OFF, L"Off");
    AppendMenuW(m, MF_STRING, ID_IN, L"Recommended: block incoming, internet still works");
    AppendMenuW(m, MF_STRING, ID_FULL, L"Full: block everything, in and out");
    CheckMenuRadioItem(m, ID_OFF, ID_FULL, ID_OFF + G.st.cage, MF_BYCOMMAND);
    HMENU t = CreatePopupMenu();
    for (int i = 0; i < (int)ARRAYSIZE(MINUTES); i++) {
        wchar_t d[64]; FmtSecs(MINUTES[i] * 60, d, 64);
        AppendMenuW(t, MF_STRING, ID_FULLT0 + i, d);
    }
    AppendMenuW(m, MF_POPUP, (UINT_PTR)t, L"Full, for a set time");
}

static void OnCommand(UINT id) {
    if (id == ID_OFF) Do("CAGE OFF 0");
    else if (id == ID_IN) Do("CAGE INBOUND 0");
    else if (id == ID_FULL) Do("CAGE FULL 0");
    else if (id >= ID_FULLT0 && id < ID_FULLT0 + ARRAYSIZE(MINUTES)) {
        char c[40]; _snprintf(c, 40, "CAGE FULL %d", MINUTES[id - ID_FULLT0]); c[39] = 0;
        Do(c);
    }
}

static void OnChange(const GuardStatus &was) {
    if (was.cage == G.st.cage) return;
    static const wchar_t *title[] = { L"Cage lifted", L"Incoming connections blocked", L"Everything is cut off" };
    static const wchar_t *text[]  = { L"The network is back to how it was before.",
                                      L"Your own apps and the internet keep working.",
                                      L"No connections in or out. Click the cage icon to lift it." };
    int c = G.st.cage < 0 || G.st.cage > 2 ? 0 : G.st.cage;
    TrayBalloon(G.main, TRAY_ID, title[c], text[c], FALSE);
}
