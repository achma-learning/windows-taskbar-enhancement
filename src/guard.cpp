/* guard.cpp — achma-guard.exe, the Windows service behind Laptop Jail and
 * Faraday Cage.
 *
 * Changing the hosts file and the firewall needs admin rights; tray icons
 * should not have them. So this service (LocalSystem) makes the changes, and
 * the icons only ask, over a local pipe (guard-ipc.h). It is also what makes a
 * lock a lock: closing the icon or restarting the PC does not end it.
 *
 *   achma-guard --install      register and start the service   (admin)
 *   achma-guard --stop         stop it, network back to normal; a running lock
 *                              resumes at the next start          (admin)
 *   achma-guard --uninstall    stop, restore everything, unregister (admin)
 *   achma-guard --restore      emergency: undo every change now   (admin)
 *   achma-guard --send "CMD"   send one command, print the reply
 *
 * State: %ProgramData%\AchmaGuard\state.ini, writable by admins only.
 */
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <ole2.h>
#include <oleauto.h>
#include <shlobj.h>
#include <sddl.h>
#include <aclapi.h>
#include <netfw.h>
#include "guard-ipc.h"
#include "guard-core.h"

using std::string;
#define SVC_NAME  L"AchmaGuard"
#define SVC_TITLE L"Achma Guard (Laptop Jail and Faraday Cage)"
#define RULE_NAME L"Achma Faraday Cage - block all outbound"

enum { CAGE_OFF, CAGE_INBOUND, CAGE_FULL };

static struct {
    /* jail */
    LONGLONG jailLeft, jailTotal;       /* ms */
    std::vector<string> sites;
    BOOL release;                       /* a key was used, counting down */
    int keyMonth, keysUsed;
    /* cage */
    int cage; LONGLONG cageLeft;        /* ms, 0 = no time limit */
    BOOL prior; int priorOn[3], priorBlock[3];
} St;

static wchar_t g_dir[MAX_PATH], g_ini[MAX_PATH], g_hosts[MAX_PATH];
static HANDLE g_stop;
static BOOL g_shutdown;
static SERVICE_STATUS_HANDLE g_ssh;

/* ── state file ────────────────────────────────────────────────────── */

static BOOL InitPaths(BOOL create) {
    wchar_t pd[MAX_PATH], win[MAX_PATH];
    if (FAILED(SHGetFolderPathW(NULL, CSIDL_COMMON_APPDATA, NULL, 0, pd))) return FALSE;
    _snwprintf(g_dir, MAX_PATH, L"%ls\\AchmaGuard", pd);
    _snwprintf(g_ini, MAX_PATH, L"%ls\\state.ini", g_dir);
    GetSystemWindowsDirectoryW(win, MAX_PATH);
    /* drivers\etc is exempt from the 32-bit System32 redirection */
    _snwprintf(g_hosts, MAX_PATH, L"%ls\\System32\\drivers\\etc\\hosts", win);
    if (!create) return TRUE;
    /* ProgramData lets any user create folders, so set owner and rights even if
       the folder already exists: only SYSTEM and admins may write. */
    PSECURITY_DESCRIPTOR sd = NULL;
    if (!ConvertStringSecurityDescriptorToSecurityDescriptorW(
            L"O:BAG:BAD:P(A;OICI;FA;;;SY)(A;OICI;FA;;;BA)(A;OICI;FRFX;;;BU)", SDDL_REVISION_1, &sd, NULL)) return FALSE;
    SECURITY_ATTRIBUTES sa = { sizeof sa, sd, FALSE };
    BOOL ok = CreateDirectoryW(g_dir, &sa);
    if (!ok && GetLastError() == ERROR_ALREADY_EXISTS) {
        DWORD at = GetFileAttributesW(g_dir);
        /* made by someone who is not an admin? then nothing in it can be trusted */
        PSID owner = NULL; PSECURITY_DESCRIPTOR osd = NULL;
        BOOL ours = GetNamedSecurityInfoW(g_dir, SE_FILE_OBJECT, OWNER_SECURITY_INFORMATION, &owner, NULL, NULL, NULL, &osd) == ERROR_SUCCESS &&
                    owner && (IsWellKnownSid(owner, WinBuiltinAdministratorsSid) || IsWellKnownSid(owner, WinLocalSystemSid));
        if (osd) LocalFree(osd);
        ok = (at & FILE_ATTRIBUTE_DIRECTORY) && !(at & FILE_ATTRIBUTE_REPARSE_POINT) &&
             SetFileSecurityW(g_dir, OWNER_SECURITY_INFORMATION | DACL_SECURITY_INFORMATION | PROTECTED_DACL_SECURITY_INFORMATION, sd) &&
             (ours || DeleteFileW(g_ini) || GetLastError() == ERROR_FILE_NOT_FOUND);
    }
    LocalFree(sd);
    return ok;
}

static void PutS(const wchar_t *k, const wchar_t *v) { WritePrivateProfileStringW(L"state", k, v, g_ini); }
static void PutI(const wchar_t *k, LONGLONG v) { wchar_t b[32]; _snwprintf(b, 32, L"%I64d", v); PutS(k, b); }
static LONGLONG GetI(const wchar_t *k) {
    wchar_t b[32]; GetPrivateProfileStringW(L"state", k, L"0", b, 32, g_ini); return _wtoi64(b);
}
static LONGLONG WallMs(void) {
    FILETIME f; GetSystemTimeAsFileTime(&f);
    ULARGE_INTEGER u; u.LowPart = f.dwLowDateTime; u.HighPart = f.dwHighDateTime;
    return (LONGLONG)(u.QuadPart / 10000);
}

static void SaveClock(void) { PutI(L"jail_left", St.jailLeft); PutI(L"cage_left", St.cageLeft); PutI(L"saved_at", WallMs()); }

static void Save(void) {
    SaveClock();
    PutI(L"jail_total", St.jailTotal); PutI(L"release", St.release);
    PutI(L"key_month", St.keyMonth); PutI(L"keys_used", St.keysUsed);
    PutI(L"cage", St.cage); PutI(L"prior", St.prior);
    for (int i = 0; i < 3; i++) {
        wchar_t k[24];
        _snwprintf(k, 24, L"prior_on%d", i); PutI(k, St.priorOn[i]);
        _snwprintf(k, 24, L"prior_block%d", i); PutI(k, St.priorBlock[i]);
    }
    string s = core::JoinDomains(St.sites);
    std::wstring w(s.begin(), s.end());
    PutS(L"sites", w.c_str());
}

static void Load(void) {
    LONGLONG away = WallMs() - GetI(L"saved_at");       /* time spent switched off counts */
    if (away < 0) away = 0;
    St.jailTotal = GetI(L"jail_total"); St.release = (BOOL)GetI(L"release");
    St.keyMonth = (int)GetI(L"key_month"); St.keysUsed = (int)GetI(L"keys_used");
    St.cage = (int)GetI(L"cage"); St.prior = (BOOL)GetI(L"prior");
    if (St.cage < 0 || St.cage > 2) St.cage = 0;
    for (int i = 0; i < 3; i++) {
        wchar_t k[24];
        _snwprintf(k, 24, L"prior_on%d", i); St.priorOn[i] = (int)GetI(k);
        _snwprintf(k, 24, L"prior_block%d", i); St.priorBlock[i] = (int)GetI(k);
    }
    LONGLONG j = GetI(L"jail_left"), c = GetI(L"cage_left");
    if (j > JAIL_MAX_MIN * 60000LL) j = JAIL_MAX_MIN * 60000LL;
    St.jailLeft = j > away ? j - away : 0;
    if (c > 0) { St.cageLeft = c > away ? c - away : 0; if (!St.cageLeft) St.cage = CAGE_OFF; }
    static wchar_t w[GUARD_MSG_MAX];
    GetPrivateProfileStringW(L"state", L"sites", L"", w, GUARD_MSG_MAX, g_ini);
    string s;
    for (wchar_t *p = w; *p; p++) s += *p < 128 ? (char)*p : '?';
    St.sites = core::SplitDomains(s);
}

static int KeysLeft(void) {
    SYSTEMTIME t; GetLocalTime(&t);
    int month = t.wYear * 100 + t.wMonth;
    if (month > St.keyMonth) { St.keyMonth = month; St.keysUsed = 0; }  /* never on a clock set back */
    return St.keysUsed < KEYS_PER_MONTH ? KEYS_PER_MONTH - St.keysUsed : 0;
}

/* ── jail: the hosts file ──────────────────────────────────────────── */

static BOOL ReadAll(const wchar_t *path, string *out) {
    out->clear();
    HANDLE h = CreateFileW(path, GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_WRITE, NULL, OPEN_EXISTING, 0, NULL);
    if (h == INVALID_HANDLE_VALUE) return GetLastError() == ERROR_FILE_NOT_FOUND;
    DWORD size = GetFileSize(h, NULL), n = 0;
    BOOL ok = size < (8u << 20);
    if (ok && size) { out->resize(size); ok = ReadFile(h, &(*out)[0], size, &n, NULL) && n == size; }
    CloseHandle(h);
    return ok;
}

static void FlushDns(void) {
    HMODULE d = LoadLibraryW(L"dnsapi.dll");
    typedef BOOL (WINAPI *Fn)(void);
    Fn f = d ? (Fn)(void *)GetProcAddress(d, "DnsFlushResolverCache") : NULL;
    if (f) f();
}

/* Written in place, not replaced, so the file keeps its own permissions. */
static BOOL ApplyHosts(BOOL locked) {
    string cur;
    if (!ReadAll(g_hosts, &cur)) return FALSE;
    string want = locked ? core::AddBlock(cur, St.sites) : core::StripBlock(cur);
    if (want == cur) return TRUE;
    DWORD at = GetFileAttributesW(g_hosts);
    BOOL ro = at != INVALID_FILE_ATTRIBUTES && (at & FILE_ATTRIBUTE_READONLY);
    if (ro) SetFileAttributesW(g_hosts, at & ~FILE_ATTRIBUTE_READONLY);
    BOOL ok = FALSE;
    HANDLE h = CreateFileW(g_hosts, GENERIC_WRITE, FILE_SHARE_READ, NULL, OPEN_ALWAYS, FILE_ATTRIBUTE_NORMAL, NULL);
    if (h != INVALID_HANDLE_VALUE) {
        DWORD n = 0;
        ok = WriteFile(h, want.data(), (DWORD)want.size(), &n, NULL) && n == want.size() && SetEndOfFile(h);
        FlushFileBuffers(h);
        CloseHandle(h);
    }
    if (ro) SetFileAttributesW(g_hosts, at);
    FlushDns();
    return ok;
}

/* ── cage: Windows Firewall ────────────────────────────────────────── */

static const NET_FW_PROFILE_TYPE2 PROFILES[3] = { NET_FW_PROFILE2_DOMAIN, NET_FW_PROFILE2_PRIVATE, NET_FW_PROFILE2_PUBLIC };

static INetFwPolicy2 *Firewall(void) {
    static const GUID clsid = { 0xE2B3C97F, 0x6AE1, 0x41AC, { 0x81, 0x7A, 0xF6, 0xF9, 0x21, 0x66, 0xD7, 0xDD } };
    static const GUID iid   = { 0x98325047, 0xC671, 0x4174, { 0x8D, 0x81, 0xDE, 0xFC, 0xD3, 0xF0, 0x31, 0x86 } };
    INetFwPolicy2 *p = NULL;
    return SUCCEEDED(CoCreateInstance(clsid, NULL, CLSCTX_INPROC_SERVER, iid, (void **)&p)) ? p : NULL;
}

static BOOL RuleExists(INetFwRules *rules) {
    BSTR name = SysAllocString(RULE_NAME);
    INetFwRule *r = NULL;
    BOOL ok = FALSE;
    if (SUCCEEDED(rules->Item(name, &r)) && r) {
        VARIANT_BOOL en = VARIANT_FALSE; NET_FW_ACTION act = NET_FW_ACTION_ALLOW;
        r->get_Enabled(&en); r->get_Action(&act);
        ok = en != VARIANT_FALSE && act == NET_FW_ACTION_BLOCK;
        r->Release();
    }
    SysFreeString(name);
    return ok;
}

static BOOL RemoveRule(INetFwRules *rules) {
    BSTR name = SysAllocString(RULE_NAME);
    BOOL gone = FALSE;
    for (int i = 0; i < 8 && !gone; i++) {
        INetFwRule *r = NULL;
        if (SUCCEEDED(rules->Item(name, &r)) && r) { r->Release(); rules->Remove(name); }
        else gone = TRUE;
    }
    SysFreeString(name);
    return gone;
}

/* An explicit block rule beats every allow rule; "default outbound = block"
   would still let each program that owns an allow rule through. */
static BOOL AddRule(INetFwRules *rules) {
    static const GUID clsid = { 0x2C5BC43E, 0x3369, 0x4C33, { 0xAB, 0x0C, 0xBE, 0x94, 0x69, 0x67, 0x7A, 0xF4 } };
    static const GUID iid   = { 0xAF230D27, 0xBABA, 0x4E42, { 0xAC, 0xED, 0xF5, 0x24, 0xF2, 0x2C, 0xFC, 0xE2 } };
    INetFwRule *r = NULL;
    if (FAILED(CoCreateInstance(clsid, NULL, CLSCTX_INPROC_SERVER, iid, (void **)&r))) return FALSE;
    BSTR name = SysAllocString(RULE_NAME);
    BSTR desc = SysAllocString(L"Added by Achma Faraday Cage in Full mode, removed when it is lifted.");
    r->put_Name(name); r->put_Description(desc);
    BOOL ok = SUCCEEDED(r->put_Protocol(256 /* any */)) &&
              SUCCEEDED(r->put_Direction(NET_FW_RULE_DIR_OUT)) &&
              SUCCEEDED(r->put_Action(NET_FW_ACTION_BLOCK)) &&
              SUCCEEDED(r->put_Profiles(NET_FW_PROFILE2_ALL)) &&
              SUCCEEDED(r->put_Enabled(VARIANT_TRUE)) && SUCCEEDED(rules->Add(r));
    SysFreeString(name); SysFreeString(desc);
    r->Release();
    return ok;
}

static BOOL ApplyCage(int mode) {
    if (mode == CAGE_OFF && !St.prior) return TRUE;
    INetFwPolicy2 *fw = Firewall();
    if (!fw) return FALSE;
    INetFwRules *rules = NULL;
    BOOL ok = SUCCEEDED(fw->get_Rules(&rules)) && rules;
    if (ok && mode != CAGE_OFF && !St.prior) {
        /* remember, on disk, how it was before touching anything */
        for (int i = 0; i < 3 && ok; i++) {
            VARIANT_BOOL on = VARIANT_TRUE, bl = VARIANT_FALSE;
            ok = SUCCEEDED(fw->get_FirewallEnabled(PROFILES[i], &on)) &&
                 SUCCEEDED(fw->get_BlockAllInboundTraffic(PROFILES[i], &bl));
            St.priorOn[i] = on != VARIANT_FALSE; St.priorBlock[i] = bl != VARIANT_FALSE;
        }
        if (ok) { St.prior = TRUE; Save(); }
    }
    if (ok) {
        if (mode == CAGE_FULL) ok = RuleExists(rules) || (RemoveRule(rules) && AddRule(rules));
        else ok = RemoveRule(rules);
        for (int i = 0; i < 3; i++) {
            BOOL on = mode != CAGE_OFF || St.priorOn[i], bl = mode != CAGE_OFF || St.priorBlock[i];
            VARIANT_BOOL v = VARIANT_FALSE;
            if (FAILED(fw->get_BlockAllInboundTraffic(PROFILES[i], &v)) || (v != VARIANT_FALSE) != bl)
                ok = SUCCEEDED(fw->put_BlockAllInboundTraffic(PROFILES[i], bl ? VARIANT_TRUE : VARIANT_FALSE)) && ok;
            v = VARIANT_FALSE;
            if (FAILED(fw->get_FirewallEnabled(PROFILES[i], &v)) || (v != VARIANT_FALSE) != on)
                ok = SUCCEEDED(fw->put_FirewallEnabled(PROFILES[i], on ? VARIANT_TRUE : VARIANT_FALSE)) && ok;
        }
        if (ok && mode == CAGE_OFF) { St.prior = FALSE; Save(); }
    }
    if (rules) rules->Release();
    fw->Release();
    return ok;
}

/* ── commands ──────────────────────────────────────────────────────── */

static void EndJail(void) {
    St.jailLeft = St.jailTotal = 0; St.release = FALSE;
    ApplyHosts(FALSE);
    Save();
}

static string Status(void) {
    char b[200];
    _snprintf(b, sizeof b, "OK jail=%d total=%d keys=%d release=%d cage=%d cageleft=%d",
              (int)((St.jailLeft + 999) / 1000), (int)(St.jailTotal / 1000), KeysLeft(), St.release ? 1 : 0,
              St.cage, (int)((St.cageLeft + 999) / 1000));
    return b;
}

static string Command(const string &c) {
    if (c == "STATUS") return Status();
    if (c.compare(0, 5, "JAIL ") == 0) {
        char *end = NULL;
        long min = strtol(c.c_str() + 5, &end, 10);
        if (min < 1 || min > JAIL_MAX_MIN || !end || *end != ' ') return "ERR the time must be 1 minute to 12 hours";
        std::vector<string> sites = core::SplitDomains(end + 1);
        BOOL was = St.jailLeft > 0;
        if (was) for (const string &d : St.sites) if (std::find(sites.begin(), sites.end(), d) == sites.end()) sites.push_back(d);
        if (sites.empty()) return "ERR no sites to lock";
        St.sites = sites;
        LONGLONG ms = min * 60000LL;
        if (ms > St.jailLeft && !St.release) { St.jailLeft = ms; if (!was || ms > St.jailTotal) St.jailTotal = ms; }
        Save();
        if (!ApplyHosts(TRUE)) {
            if (!was) EndJail();
            return "ERR the hosts file could not be changed. An antivirus may be protecting it";
        }
        return Status();
    }
    if (c == "KEY") {
        if (St.jailLeft <= 0) return "ERR nothing is locked";
        if (St.release) return Status();
        if (St.jailLeft <= KEY_DELAY_SEC * 1000LL) return "ERR it opens by itself in less than 5 minutes";
        if (KeysLeft() <= 0) return "ERR no emergency key left this month";
        St.keysUsed++; St.release = TRUE;
        St.jailLeft = KEY_DELAY_SEC * 1000LL;
        Save();
        return Status();
    }
    if (c.compare(0, 5, "CAGE ") == 0) {
        size_t sp = c.find(' ', 5);
        string m = c.substr(5, sp == string::npos ? string::npos : sp - 5);
        int mode = m == "OFF" ? CAGE_OFF : m == "INBOUND" ? CAGE_INBOUND : m == "FULL" ? CAGE_FULL : -1;
        long min = sp == string::npos ? 0 : strtol(c.c_str() + sp + 1, NULL, 10);
        if (mode < 0 || min < 0 || min > 24 * 60) return "ERR bad cage command";
        int old = St.cage; LONGLONG oldLeft = St.cageLeft;
        St.cage = mode; St.cageLeft = mode ? min * 60000LL : 0;
        Save();
        if (!ApplyCage(mode)) {
            if (mode != CAGE_OFF) { St.cage = old; St.cageLeft = oldLeft; ApplyCage(old); Save(); }
            return "ERR Windows Firewall refused the change";
        }
        return Status();
    }
    return "ERR unknown command";
}

/* ── the service loop ──────────────────────────────────────────────── */

static void Tick(void) {
    static ULONGLONG last, saved, checked;
    ULONGLONG now = GetTickCount64();       /* not the clock: changing the time does not open the jail */
    if (!last) { last = saved = checked = now; return; }
    LONGLONG d = (LONGLONG)(now - last);
    last = now;
    if (St.jailLeft > 0) { St.jailLeft -= d; if (St.jailLeft <= 0) EndJail(); }
    if (St.cage && St.cageLeft > 0) {
        St.cageLeft -= d;
        if (St.cageLeft <= 0) { St.cage = CAGE_OFF; St.cageLeft = 0; Save(); }
    }
    if (now - checked >= 10000) {           /* put back what something else undid; retry a failed restore */
        checked = now;
        if (St.jailLeft > 0) ApplyHosts(TRUE);
        if (St.cage) ApplyCage(St.cage);
    }
    if (!St.cage && St.prior) ApplyCage(CAGE_OFF);
    if (now - saved >= 30000) { saved = now; if (St.jailLeft > 0 || St.cage) SaveClock(); }
}

/* One overlapped step with a time limit, so a stuck client cannot hang us. */
static BOOL Finish(HANDLE h, OVERLAPPED *ov, BOOL started, DWORD ms, DWORD *n) {
    if (!started && GetLastError() != ERROR_IO_PENDING) return FALSE;
    HANDLE w[2] = { ov->hEvent, g_stop };
    if (WaitForMultipleObjects(2, w, FALSE, ms) != WAIT_OBJECT_0) {
        CancelIo(h);
        GetOverlappedResult(h, ov, n, TRUE);
        return FALSE;
    }
    return GetOverlappedResult(h, ov, n, FALSE);
}

static void Serve(HANDLE pipe, HANDLE ev) {
    static char buf[GUARD_MSG_MAX];
    DWORD n = 0;
    OVERLAPPED ov = {}; ov.hEvent = ev;
    if (!Finish(pipe, &ov, ReadFile(pipe, buf, sizeof buf - 1, NULL, &ov), 2000, &n)) return;
    string out = Command(string(buf, n));
    ZeroMemory(&ov, sizeof ov); ov.hEvent = ev;
    if (!Finish(pipe, &ov, WriteFile(pipe, out.data(), (DWORD)out.size(), NULL, &ov), 2000, &n)) return;
    ZeroMemory(&ov, sizeof ov); ov.hEvent = ev;     /* wait for the client to hang up before we do */
    Finish(pipe, &ov, ReadFile(pipe, buf, 1, NULL, &ov), 2000, &n);
}

static void Loop(void) {
    /* no network logons; people signed in at this PC may ask, only we may create it */
    PSECURITY_DESCRIPTOR sd = NULL;
    ConvertStringSecurityDescriptorToSecurityDescriptorW(L"D:P(D;;GA;;;NU)(A;;GA;;;SY)(A;;GA;;;BA)(A;;" GUARD_ACCESS_SDDL L";;;IU)",
                                                         SDDL_REVISION_1, &sd, NULL);
    SECURITY_ATTRIBUTES sa = { sizeof sa, sd, FALSE };
    HANDLE ev = CreateEventW(NULL, TRUE, FALSE, NULL), pipe = INVALID_HANDLE_VALUE;
    OVERLAPPED ov = {};
    BOOL waiting = FALSE;
    for (;;) {
        if (pipe == INVALID_HANDLE_VALUE && sd)
            pipe = CreateNamedPipeW(GUARD_PIPE, PIPE_ACCESS_DUPLEX | FILE_FLAG_OVERLAPPED | FILE_FLAG_FIRST_PIPE_INSTANCE,
                                    PIPE_TYPE_MESSAGE | PIPE_READMODE_MESSAGE | PIPE_WAIT | PIPE_REJECT_REMOTE_CLIENTS,
                                    1, 4096, GUARD_MSG_MAX, 0, &sa);
        if (pipe != INVALID_HANDLE_VALUE && !waiting) {
            ZeroMemory(&ov, sizeof ov); ov.hEvent = ev; ResetEvent(ev);
            if (!ConnectNamedPipe(pipe, &ov)) {
                DWORD e = GetLastError();
                if (e == ERROR_PIPE_CONNECTED) SetEvent(ev);
                else if (e != ERROR_IO_PENDING) { DisconnectNamedPipe(pipe); ResetEvent(ev); if (WaitForSingleObject(g_stop, 200) == WAIT_OBJECT_0) break; continue; }
            }
            waiting = TRUE;
        }
        HANDLE w[2] = { g_stop, ev };
        DWORD r = WaitForMultipleObjects(waiting ? 2 : 1, w, FALSE, 1000);
        if (r == WAIT_OBJECT_0) break;
        Tick();
        if (r == WAIT_OBJECT_0 + 1) {
            HANDLE sev = CreateEventW(NULL, TRUE, FALSE, NULL);
            Serve(pipe, sev);
            CloseHandle(sev);
            DisconnectNamedPipe(pipe);
            waiting = FALSE;
        }
    }
    if (pipe != INVALID_HANDLE_VALUE) {
        DWORD n;
        if (waiting) { CancelIo(pipe); GetOverlappedResult(pipe, &ov, &n, TRUE); }
        CloseHandle(pipe);
    }
    CloseHandle(ev);
    LocalFree(sd);
}

static void Report(DWORD state, DWORD hint = 0) {
    SERVICE_STATUS s = {};
    s.dwServiceType = SERVICE_WIN32_OWN_PROCESS;
    s.dwCurrentState = state;
    s.dwControlsAccepted = state == SERVICE_RUNNING ? SERVICE_ACCEPT_STOP | SERVICE_ACCEPT_SHUTDOWN : 0;
    s.dwWaitHint = hint;
    SetServiceStatus(g_ssh, &s);
}

static DWORD WINAPI Control(DWORD c, DWORD, void *, void *) {
    if (c == SERVICE_CONTROL_STOP || c == SERVICE_CONTROL_SHUTDOWN) {
        if (c == SERVICE_CONTROL_SHUTDOWN) g_shutdown = TRUE;
        Report(SERVICE_STOP_PENDING, 10000);
        SetEvent(g_stop);
    }
    return c == SERVICE_CONTROL_INTERROGATE || c == SERVICE_CONTROL_STOP || c == SERVICE_CONTROL_SHUTDOWN
           ? NO_ERROR : ERROR_CALL_NOT_IMPLEMENTED;
}

static void WINAPI ServiceMain(DWORD, LPWSTR *) {
    g_stop = CreateEventW(NULL, TRUE, FALSE, NULL);
    g_ssh = RegisterServiceCtrlHandlerExW(SVC_NAME, Control, NULL);
    Report(SERVICE_START_PENDING, 10000);
    CoInitializeEx(NULL, COINIT_APARTMENTTHREADED);
    if (InitPaths(TRUE)) {
        Load();
        if (St.jailLeft > 0) ApplyHosts(TRUE); else EndJail();
        ApplyCage(St.cage);         /* a failure here is retried by Tick */
        Report(SERVICE_RUNNING);
        Loop();
        Save();
        if (!g_shutdown) {          /* stopped by hand: leave nothing blocked behind */
            ApplyHosts(FALSE);
            int m = St.cage;
            ApplyCage(CAGE_OFF);
            St.cage = m;            /* the state file still says what to resume */
            Save();
        }
    }
    CoUninitialize();
    Report(SERVICE_STOPPED);
}

/* ── command line ──────────────────────────────────────────────────── */

static int Fail(const char *what) { printf("%s failed (error %lu)\n", what, GetLastError()); return 1; }

static BOOL StopAndWait(SC_HANDLE s) {
    SERVICE_STATUS st = {};
    ControlService(s, SERVICE_CONTROL_STOP, &st);
    for (int i = 0; i < 80; i++) {
        if (!QueryServiceStatus(s, &st)) return FALSE;
        if (st.dwCurrentState == SERVICE_STOPPED) return TRUE;
        Sleep(250);
    }
    return FALSE;
}

static int Restore(void) {
    CoInitializeEx(NULL, COINIT_APARTMENTTHREADED);
    InitPaths(FALSE);
    if (GetFileAttributesW(g_ini) != INVALID_FILE_ATTRIBUTES) Load();
    BOOL a = ApplyHosts(FALSE);
    St.cage = CAGE_OFF; St.cageLeft = 0;
    BOOL b = ApplyCage(CAGE_OFF);
    /* the rule goes even if the state file was lost */
    INetFwPolicy2 *fw = Firewall(); INetFwRules *rules = NULL;
    if (fw && SUCCEEDED(fw->get_Rules(&rules)) && rules) { b = RemoveRule(rules) && b; rules->Release(); }
    if (fw) fw->Release();
    if (a && b) {
        St.jailLeft = St.jailTotal = 0; St.release = FALSE;
        if (GetFileAttributesW(g_ini) != INVALID_FILE_ATTRIBUTES) Save();
    }
    printf("sites: %s, firewall: %s\n", a ? "restored" : "FAILED", b ? "restored" : "FAILED");
    return a && b ? 0 : 1;
}

static int Install(void) {
    wchar_t exe[MAX_PATH], cmd[MAX_PATH + 16];
    GetModuleFileNameW(NULL, exe, MAX_PATH);
    _snwprintf(cmd, MAX_PATH + 16, L"\"%ls\" --service", exe);
    SC_HANDLE m = OpenSCManagerW(NULL, NULL, SC_MANAGER_CREATE_SERVICE);
    if (!m) return Fail("opening the service manager");
    SC_HANDLE s = CreateServiceW(m, SVC_NAME, SVC_TITLE, SERVICE_ALL_ACCESS, SERVICE_WIN32_OWN_PROCESS,
                                 SERVICE_AUTO_START, SERVICE_ERROR_NORMAL, cmd, NULL, NULL, NULL, NULL, NULL);
    if (!s && GetLastError() == ERROR_SERVICE_EXISTS) {
        s = OpenServiceW(m, SVC_NAME, SERVICE_ALL_ACCESS);
        if (s) {
            StopAndWait(s);
            ChangeServiceConfigW(s, SERVICE_WIN32_OWN_PROCESS, SERVICE_AUTO_START, SERVICE_ERROR_NORMAL, cmd,
                                 NULL, NULL, NULL, NULL, NULL, SVC_TITLE);
        }
    }
    if (!s) return Fail("creating the service");
    SERVICE_DESCRIPTIONW d = { (LPWSTR)L"Locks distracting sites and cuts network connections when the Laptop Jail or Faraday Cage tray icon asks." };
    ChangeServiceConfig2W(s, SERVICE_CONFIG_DESCRIPTION, &d);
    SC_ACTION act[3] = { { SC_ACTION_RESTART, 5000 }, { SC_ACTION_RESTART, 5000 }, { SC_ACTION_RESTART, 30000 } };
    SERVICE_FAILURE_ACTIONSW fa = { 86400, NULL, NULL, 3, act };
    ChangeServiceConfig2W(s, SERVICE_CONFIG_FAILURE_ACTIONS, &fa);
    if (!StartServiceW(s, 0, NULL) && GetLastError() != ERROR_SERVICE_ALREADY_RUNNING) return Fail("starting the service");
    CloseServiceHandle(s); CloseServiceHandle(m);
    puts("installed");
    return 0;
}

static int StopOrRemove(BOOL remove) {
    SC_HANDLE m = OpenSCManagerW(NULL, NULL, SC_MANAGER_CONNECT);
    if (!m) return Fail("opening the service manager");
    SC_HANDLE s = OpenServiceW(m, SVC_NAME, SERVICE_STOP | SERVICE_QUERY_STATUS | (remove ? DELETE : 0));
    if (!s) {
        if (GetLastError() != ERROR_SERVICE_DOES_NOT_EXIST) return Fail("opening the service");
        return remove ? Restore() : 0;
    }
    if (!StopAndWait(s)) return Fail("stopping the service");
    int r = remove ? Restore() : 0;
    if (remove && r == 0) {
        if (!DeleteService(s)) return Fail("removing the service");
        DeleteFileW(g_ini); RemoveDirectoryW(g_dir);
    }
    CloseServiceHandle(s); CloseServiceHandle(m);
    puts(remove && r == 0 ? "uninstalled" : "stopped");
    return r;
}

int wmain(int argc, wchar_t **argv) {
    const wchar_t *a = argc > 1 ? argv[1] : L"";
    if (!wcscmp(a, L"--service")) {
        SERVICE_TABLE_ENTRYW t[] = { { (LPWSTR)SVC_NAME, ServiceMain }, { NULL, NULL } };
        return StartServiceCtrlDispatcherW(t) ? 0 : 1;
    }
    if (!wcscmp(a, L"--install")) return Install();
    if (!wcscmp(a, L"--stop")) return StopOrRemove(FALSE);
    if (!wcscmp(a, L"--uninstall")) return StopOrRemove(TRUE);
    if (!wcscmp(a, L"--restore")) { StopOrRemove(FALSE); return Restore(); }
    if (!wcscmp(a, L"--send") && argc > 2) {
        static char cmd[GUARD_MSG_MAX], rep[1024];
        WideCharToMultiByte(CP_UTF8, 0, argv[2], -1, cmd, sizeof cmd - 1, NULL, NULL);
        if (!GuardCall(cmd, rep, sizeof rep)) { puts("ERR the guard service is not answering"); return 2; }
        puts(rep);
        return strncmp(rep, "OK", 2) ? 1 : 0;
    }
    puts("achma-guard --install | --stop | --uninstall | --restore | --send \"STATUS\"");
    return 1;
}
