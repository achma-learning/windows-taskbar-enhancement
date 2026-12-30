/* guard-core.h — the parts of the guard with no side effects: site names and
   the text of the hosts file. Kept apart so tests/test_core.cpp can check them
   without admin rights and without touching the real hosts file. */
#pragma once
#include <string>
#include <vector>
#include <algorithm>
#include <string.h>

namespace core {

#define JAIL_BEGIN "# >>> Achma Laptop Jail (removed automatically when the lock ends)"
#define JAIL_NL    " +nl"          /* we had to add a line break before our block */
#define JAIL_END   "# <<< Achma Laptop Jail"

/* Plain host names only: this text goes into a system file. */
inline bool ValidDomain(const std::string &d) {
    if (d.size() < 4 || d.size() > 253 || d.find('.') == std::string::npos) return false;
    size_t label = 0;
    bool letter = false;
    for (size_t i = 0; i < d.size(); i++) {
        char c = d[i];
        if (c == '.') {
            if (label == 0 || d[i - 1] == '-') return false;
            label = 0; letter = false;
            continue;
        }
        bool az = c >= 'a' && c <= 'z', num = c >= '0' && c <= '9';
        if (!az && !num && c != '-') return false;
        if (c == '-' && label == 0) return false;
        if (az) letter = true;
        if (++label > 63) return false;
    }
    return label > 0 && letter && d[d.size() - 1] != '-';     /* last label has a letter: not an IP */
}

/* "https://WWW.Site.com/page" → "site.com" */
inline std::string CleanDomain(std::string s) {
    size_t p = s.find("://");
    if (p != std::string::npos) s = s.substr(p + 3);
    s = s.substr(0, s.find_first_of("/?#: \t"));
    for (char &c : s) if (c >= 'A' && c <= 'Z') c += 32;
    if (s.compare(0, 4, "www.") == 0) s = s.substr(4);
    return s;
}

inline std::vector<std::string> SplitDomains(const std::string &list) {
    std::vector<std::string> out;
    for (size_t i = 0; i <= list.size() && out.size() < 1000;) {
        size_t e = list.find(',', i);
        if (e == std::string::npos) e = list.size();
        std::string d = CleanDomain(list.substr(i, e - i));
        if (ValidDomain(d) && std::find(out.begin(), out.end(), d) == out.end()) out.push_back(d);
        i = e + 1;
    }
    return out;
}

inline std::string JoinDomains(const std::vector<std::string> &v) {
    std::string s;
    for (const std::string &d : v) { if (!s.empty()) s += ','; s += d; }
    return s;
}

/* The hosts file without our block, byte for byte what it was before. */
inline std::string StripBlock(std::string t) {
    for (;;) {
        size_t b = t.find(JAIL_BEGIN);
        if (b == std::string::npos) return t;
        size_t eol = t.find('\n', b);
        bool addedNl = t.compare(b + strlen(JAIL_BEGIN), strlen(JAIL_NL), JAIL_NL) == 0;
        size_t e = t.find(JAIL_END, b);
        if (e != std::string::npos) {
            e = t.find('\n', e);
            e = e == std::string::npos ? t.size() : e + 1;
        } else {
            /* end marker lost to a hand edit: drop only lines that are ours */
            e = eol == std::string::npos ? t.size() : eol + 1;
            while (t.compare(e, 8, "0.0.0.0 ") == 0 || t.compare(e, 3, ":: ") == 0) {
                size_t n = t.find('\n', e);
                e = n == std::string::npos ? t.size() : n + 1;
            }
        }
        if (addedNl && b >= 2 && t.compare(b - 2, 2, "\r\n") == 0) b -= 2;
        t.erase(b, e - b);
    }
}

/* IPv4 and IPv6: with only the first, Windows still looks up the second. */
inline std::string AddBlock(const std::string &hosts, const std::vector<std::string> &domains) {
    std::string t = StripBlock(hosts);
    bool nl = !t.empty() && t[t.size() - 1] != '\n';
    if (nl) t += "\r\n";
    t += JAIL_BEGIN; if (nl) t += JAIL_NL; t += "\r\n";
    static const char *prefix[] = { "", "www.", "m." };
    for (const std::string &d : domains)
        for (const char *p : prefix) {
            std::string h = std::string(p) + d;
            t += "0.0.0.0 " + h + "\r\n:: " + h + "\r\n";
        }
    t += JAIL_END "\r\n";
    return t;
}

} // namespace core
