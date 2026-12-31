/* Unit tests for guard-core.h and version.h. No admin rights, no system file touched. */
#include "../src/guard-core.h"
#include "../src/version.h"
#include <stdio.h>
static int bad;
#define CHECK(x) do { if (!(x)) { printf("FAIL line %d: %s\n", __LINE__, #x); bad++; } } while (0)
int main() {
    using namespace core; using std::string;
    CHECK(ValidDomain("youtube.com")); CHECK(ValidDomain("a-b.co.uk")); CHECK(ValidDomain("x.com"));
    CHECK(!ValidDomain("localhost")); CHECK(!ValidDomain("127.0.0.1")); CHECK(!ValidDomain("a..com"));
    CHECK(!ValidDomain(".com.")); CHECK(!ValidDomain("-a.com")); CHECK(!ValidDomain("a.com\r\n1.2.3.4 bank.com"));
    CHECK(!ValidDomain("a b.com")); CHECK(!ValidDomain("")); CHECK(!ValidDomain("*.a.com"));
    CHECK(CleanDomain("https://WWW.YouTube.com/watch?v=1") == "youtube.com");
    CHECK(CleanDomain("github.com:443") == "github.com");
    std::vector<string> d = SplitDomains("youtube.com,,www.youtube.com, bad ,github.com");
    CHECK(d.size() == 2 && JoinDomains(d) == "youtube.com,github.com");
    const string cases[] = { "", "127.0.0.1 localhost\r\n", "127.0.0.1 localhost", "# x\n1.2.3.4 a\n", "a\r\n\r\n" };
    for (const string &h : cases) {
        string b = AddBlock(h, d);
        CHECK(b.find("0.0.0.0 www.youtube.com\r\n") != string::npos);
        CHECK(b.find(":: github.com\r\n") != string::npos);
        CHECK(StripBlock(b) == h);                      /* byte-exact restore */
        CHECK(AddBlock(b, d) == b);                     /* applying twice changes nothing */
        CHECK(StripBlock(b + "9.9.9.9 later\r\n") == h + "9.9.9.9 later\r\n");
        string cut = b.substr(0, b.find(JAIL_END));     /* end marker lost */
        CHECK(StripBlock(cut + "9.9.9.9 keep\r\n").find("9.9.9.9 keep") != string::npos);
        CHECK(StripBlock(cut).find("youtube") == string::npos);
    }
    CHECK(CompareVersions("1.8.0", "v1.8.0") == 0); CHECK(CompareVersions("1.8", "1.8.0") == 0);
    CHECK(CompareVersions("1.9.0", "1.10.0") < 0); CHECK(CompareVersions("2.0", "1.99.9") > 0);
    CHECK(CompareVersions("", "0.0.1") < 0);
    const char *files = "https://github.com/o/r/releases/download/";
    const string sha(64, 'a'), other(64, 'b');
    auto rel = [&](string tag, string dig, string base) {
        return "{\"url\": \"x\",\"tag_name\": \"" + tag + "\",\"assets\":[{\"digest\":null,\"browser_download_url\":\"" + base + tag + "/old-Setup.exe\"},"
               "{\"digest\":\"sha256:" + other + "\",\"browser_download_url\":\"" + base + tag + "/n-Portable.zip\"},"
               "{\"digest\":\"" + dig + "\",\"browser_download_url\":\"" + base + tag + "/n-Setup.exe\"}],\"body\":\"a \\\"digest\\\" b\"}"; };
    Release r;
    CHECK(ParseRelease(rel("v1.9.2", "sha256:" + sha, files).c_str(), files, &r) && string(r.version) == "1.9.2" &&
          string(r.sha256) == sha && string(r.url) == string(files) + "v1.9.2/n-Setup.exe");
    CHECK(!ParseRelease(rel("v1.9.2", "sha256:" + sha, "https://evil.example/").c_str(), files, &r));
    CHECK(!ParseRelease(rel("v1.9.2", "sha256:123", files).c_str(), files, &r));
    CHECK(!ParseRelease(rel("nightly", "sha256:" + sha, files).c_str(), files, &r));
    CHECK(!ParseRelease("{}", files, &r)); CHECK(!ParseRelease("", files, &r)); CHECK(!ParseRelease("<html>", files, &r));
    bool v = false; const char *nb = "{\r\n  \"AlwaysOnTop\": true,\r\n  \"X\":1}";
    CHECK(JsonBool(nb, "AlwaysOnTop", &v) == strstr(nb, "true") && v);
    CHECK(JsonBool("{\"AlwaysOnTop\":false}", "AlwaysOnTop", &v) && !v);
    CHECK(!JsonBool("{\"NotAlwaysOnTop\":true}", "AlwaysOnTop", &v)); CHECK(!JsonBool("{\"AlwaysOnTop\":1}", "AlwaysOnTop", &v));
    CHECK(!JsonBool("AlwaysOnTop", "AlwaysOnTop", &v));
    printf(bad ? "%d FAILED\n" : "core: all passed\n", bad);
    return bad != 0;
}
