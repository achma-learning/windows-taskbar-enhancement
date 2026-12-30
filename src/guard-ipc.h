/* guard-ipc.h — how the tray icons talk to the achma-guard service.
   One text line each way over a local named pipe:

     STATUS
     JAIL <minutes> <site,site,...>     lock; while locked it can only get longer
     KEY                                use an emergency key
     CAGE OFF|INBOUND|FULL <minutes>    0 minutes = until switched off

   Reply: "OK jail=<s> total=<s> keys=<n> release=<0|1> cage=<0|1|2> cageleft=<s>"
   or "ERR <reason>". */
#pragma once
#include <windows.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define GUARD_PIPE     L"\\\\.\\pipe\\AchmaGuard"
/* read + write, without the right to create pipe instances that GENERIC_WRITE
   would ask for and the service does not give */
#define GUARD_ACCESS      0x0012019B
#define GUARD_ACCESS_SDDL L"0x12019b"
#define GUARD_MSG_MAX  32768
#define JAIL_MAX_MIN   (12 * 60)
#define KEYS_PER_MONTH 2
#define KEY_DELAY_SEC  300

struct GuardStatus { int jail, total, keys, release, cage, cageleft; };

/* FALSE: the service is not there, or did not answer. */
static inline BOOL GuardCall(const char *cmd, char *reply, DWORD cap) {
    reply[0] = 0;
    for (int tries = 0; tries < 4; tries++) {
        HANDLE h = CreateFileW(GUARD_PIPE, GUARD_ACCESS, 0, NULL, OPEN_EXISTING,
                               SECURITY_SQOS_PRESENT | SECURITY_IDENTIFICATION, NULL);
        if (h != INVALID_HANDLE_VALUE) {
            DWORD mode = PIPE_READMODE_MESSAGE, n = 0;
            BOOL ok = SetNamedPipeHandleState(h, &mode, NULL, NULL) &&
                      WriteFile(h, cmd, (DWORD)strlen(cmd), &n, NULL) &&
                      ReadFile(h, reply, cap - 1, &n, NULL);
            reply[ok ? n : 0] = 0;
            CloseHandle(h);
            return ok;
        }
        DWORD e = GetLastError();
        if (e == ERROR_PIPE_BUSY) WaitNamedPipeW(GUARD_PIPE, 500);
        else if (e == ERROR_FILE_NOT_FOUND && tries < 2) Sleep(60);   /* between two clients */
        else return FALSE;
    }
    return FALSE;
}

static inline int GuardField(const char *reply, const char *key) {
    char pat[24];
    _snprintf(pat, sizeof pat, " %s=", key); pat[sizeof pat - 1] = 0;
    const char *p = strstr(reply, pat);
    return p ? atoi(p + strlen(pat)) : 0;
}

static inline BOOL GuardParse(const char *reply, GuardStatus *s) {
    if (strncmp(reply, "OK", 2)) return FALSE;
    s->jail = GuardField(reply, "jail");       s->total = GuardField(reply, "total");
    s->keys = GuardField(reply, "keys");       s->release = GuardField(reply, "release");
    s->cage = GuardField(reply, "cage");       s->cageleft = GuardField(reply, "cageleft");
    return TRUE;
}
