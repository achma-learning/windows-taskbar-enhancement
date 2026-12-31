/* version.h — reading a GitHub "latest release" answer and NohBoard's settings. No Windows calls: unit tested. */
#pragma once
#include <stdlib.h>
#include <string.h>

struct Release { char version[32]; char url[300]; char sha256[65]; };

/* -1, 0, 1. "v1.10.0" is newer than "1.9"; missing parts count as 0. */
static inline int CompareVersions(const char *a, const char *b) {
    if (*a == 'v') a++;
    if (*b == 'v') b++;
    for (int i = 0; i < 4; i++) {
        char *ea, *eb;
        unsigned long x = strtoul(a, &ea, 10), y = strtoul(b, &eb, 10);
        if (x != y) return x < y ? -1 : 1;
        a = *ea == '.' ? ea + 1 : ""; b = *eb == '.' ? eb + 1 : "";
    }
    return 0;
}

/* The text value of the next "key" from p on; returns where it ends, or NULL. */
static inline const char *JsonText(const char *p, const char *key, char *out, size_t cap) {
    size_t n = strlen(key);
    for (; (p = strstr(p, key)) != NULL; p += n) {
        if (p[-1] != '"' || p[n] != '"') continue;
        const char *q = p + n + 1;
        while (*q == ' ' || *q == ':') q++;
        if (*q != '"') continue;
        size_t i = 0;
        for (q++; *q && *q != '"'; q++) {
            if (*q == '\\' || i + 1 >= cap) return NULL;
            out[i++] = *q;
        }
        out[i] = 0;
        return *q ? q : NULL;
    }
    return NULL;
}

/* Accepts only "<files>v<version>/...-Setup.exe" with a SHA-256 next to it. */
static inline bool ParseRelease(const char *json, const char *files, Release *r) {
    char tag[33], digest[80];
    if (json[0] != '{' || !JsonText(json, "tag_name", tag, sizeof tag)) return false;
    const char *v = *tag == 'v' ? tag + 1 : tag;
    if (!*v || strspn(v, "0123456789.") != strlen(v)) return false;
    strcpy(r->version, v);
    size_t nf = strlen(files), nt = strlen(tag);
    for (const char *p = json; (p = JsonText(p, "digest", digest, sizeof digest)) != NULL; ) {
        const char *u = JsonText(p, "browser_download_url", r->url, sizeof r->url);
        if (!u) return false;
        p = u;
        size_t n = strlen(r->url);
        if (strncmp(r->url, files, nf) || strncmp(r->url + nf, tag, nt) || r->url[nf + nt] != '/' ||
            n < 10 || strcmp(r->url + n - 10, "-Setup.exe")) continue;
        if (strncmp(digest, "sha256:", 7) || strlen(digest) != 71 || strspn(digest + 7, "0123456789abcdef") != 64) return false;
        strcpy(r->sha256, digest + 7);
        return true;
    }
    return false;
}

/* Where the true/false of "key" starts in NohBoard's settings, or NULL. */
static inline const char *JsonBool(const char *json, const char *key, bool *value) {
    size_t n = strlen(key);
    for (const char *p = json; (p = strstr(p, key)) != NULL; p += n) {
        if (p == json || p[-1] != '"' || p[n] != '"') continue;
        const char *q = p + n + 1;
        q += strspn(q, " \t\r\n");
        if (*q != ':') continue;
        q++;
        q += strspn(q, " \t\r\n");
        if (!strncmp(q, "true", 4)) { *value = true; return q; }
        if (!strncmp(q, "false", 5)) { *value = false; return q; }
    }
    return NULL;
}
