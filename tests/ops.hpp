#pragma once
// Vérifications des opérations sur fichiers. Tout se passe dans un dossier neuf, effacé à la fin.
// Moins de 10 Mo sur la carte : juste au-dessus du tampon de copie (4 Mo) et du seuil des doublons (1 Mo).
#include "finder.hpp"
#include "image.hpp"
#include "images.hpp"
#include <algorithm>
#include <cstdio>
#include <cstring>
#include <fcntl.h>
#include <sys/stat.h>
#include <unistd.h>

struct Ops {
    int failed = 0, passed = 0;
    void (*flush)() = [] {};
    std::string T;
    void check(bool ok, const char* what) {
        printf("%s  %s\n", ok ? "OK    " : "FAILED", what);
        ok ? passed++ : failed++;
        flush();
    }
    static bool put(const std::string& p, size_t n, unsigned seed) {
        FILE* f = fopen((fsx::root + p).c_str(), "wb");
        if (!f) return false;
        std::vector<unsigned char> b(n);
        for (auto& c : b) seed = seed * 1103515245 + 12345, c = seed >> 16;
        bool ok = !n || fwrite(b.data(), n, 1, f) == 1;
        return !fclose(f) && ok;
    }
    static bool same(const std::string& a, const std::string& b) {
        FILE *f = fopen((fsx::root + a).c_str(), "rb"), *g = fopen((fsx::root + b).c_str(), "rb");
        bool ok = f && g;
        std::vector<char> x(1 << 20), y(1 << 20);
        while (ok) {
            size_t n = fread(x.data(), 1, x.size(), f), k = fread(y.data(), 1, y.size(), g);
            ok = n == k && !memcmp(x.data(), y.data(), n);
            if (!n) break;
        }
        if (f) fclose(f);
        if (g) fclose(g);
        return ok;
    }
    static bool there(const std::string& p) { bool d; uint64_t s; return fsx::info(p, d, s); }
    static bool dir(const std::string& p) { return !mkdir((fsx::root + p).c_str(), 0777); }

    bool begin() {
        T = fsx::join("/", fsx::freeName("/", "ops-test", true));
        bool ok = dir(T);
        check(ok, "create the test folder");
        return ok;
    }
    void end() {
        fsx::Progress p;
        check(fsx::removeTree(T, p).empty() && !there(T), "delete a folder and everything in it");
    }

    void base() {
        using namespace fsx;
        Progress p;
        bool c = false;
        u64 f = 0, t = 0;
        check(space(f, t) && t > 0 && f <= t, "read the free space");
        const std::string A = T + "/a", B = T + "/b";
        check(dir(A) && dir(A + "/empty folder") && dir(A + "/sous") && dir(B), "create folders");
        check(put(A + "/gros.bin", 4 * 1024 * 1024 + 7, 1) && put(A + "/sous/notes 1.txt", 1234, 2) && put(A + "/vide", 0, 0), "write files");

        std::vector<Entry> es;
        bool sizes = list(A, es) && es.size() == 4;
        for (auto& e : es) sizes &= e.name == "gros.bin" ? !e.dir && e.size == 4194311 : e.name == "vide" ? !e.dir && !e.size : e.dir;
        check(sizes, "browse: exact contents and sizes");
        SizeIndex ix;
        u64 s = 0;
        check(ix.scan(T, p, s) && s == 4195545 && ix.get(A + "/sous", s) && s == 1234, "total size of folders");

        check(copyTree(A, B + "/a", p, c).empty() && c, "copy a folder");
        check(same(A + "/gros.bin", B + "/a/gros.bin") && same(A + "/sous/notes 1.txt", B + "/a/sous/notes 1.txt")
              && same(A + "/vide", B + "/a/vide") && there(B + "/a/empty folder"), "copy is identical to the original");
        ix.add(B + "/a", p);
        check(ix.get(T, s) && s == 2 * 4195545, "sizes updated after a copy");

        c = false;
        check(!copyTree(A + "/vide", B + "/a/gros.bin", p, c).empty() && !c && same(A + "/gros.bin", B + "/a/gros.bin"), "never overwrite a file");
        check(freeName(A, "GROS.bin", false) == "GROS (2).bin" && freeName(A, "sous", true) == "sous (2)", "pick a free name when the name is taken");
        check(!fsx::move(A + "/vide", A + "/gros.bin").empty() && there(A + "/vide"), "moving overwrites nothing");

        check(fsx::move(B + "/a", T + "/moved").empty() && !there(B + "/a") && same(A + "/gros.bin", T + "/moved/gros.bin"), "move a folder");
        ix.moved(B + "/a", T + "/moved", 4195545);
        check(ix.get(B, s) && s == 0 && ix.get(T + "/moved/sous", s) && s == 1234 && ix.get(T, s) && s == 2 * 4195545, "sizes updated after a move");
        check(fsx::move(A + "/vide", B + "/vide").empty() && there(B + "/vide") && !there(A + "/vide"), "move a file");

        check(removeTree(A + "/gros.bin", p).empty() && !there(A + "/gros.bin"), "delete a file");
        ix.forget(A + "/gros.bin", 4194311);
        check(ix.get(A, s) && s == 1234, "sizes updated after a deletion");
        check(removeTree(T + "/moved", p).empty() && !there(T + "/moved") && there(A), "delete a folder");
        p.cancel = true;
        check(!removeTree(A, p).empty() && there(A + "/sous"), "cancelling stops a deletion");
        p.cancel = false;
        check(!removeTree("/", p).empty(), "refuse to delete the whole card");
    }

    static bool half(const unsigned char* d, size_t n, int maxW, int w, int h) { // gauche rouge, droite bleue
        Pixels p;
        if (!decodeImage(d, n, maxW, 1000, p) || p.w != w || p.h != h) return false;
        auto* l = &p.rgba[(h / 2 * w + w / 4) * 4], *r = &p.rgba[(h / 2 * w + w * 3 / 4) * 4];
        return l[0] > 200 && l[2] < 60 && r[2] > 200 && r[0] < 60 && l[3] == 255;
    }

    void extras() {
        using namespace fsx;
        Progress p;
        const std::string A = T + "/outils";
        check(makeDir(A).empty() && there(A) && !makeDir(A).empty(), "new folder, refuse a name already taken");
        check(put(A + "/nom.txt", 5, 1) && fsx::move(A + "/nom.txt", A + "/NOM.txt").empty(), "rename");
        std::vector<Entry> es;
        check(list(A, es) && es.size() == 1 && es[0].name == "NOM.txt", "rename by changing only upper and lower case");
        check(!badName("a/b").empty() && !badName("").empty() && !badName("..").empty() && !badName("a.").empty() && badName("notes 2.txt").empty() && !badName("été.txt").empty(), "refuse forbidden names");

        std::vector<Found> f;
        auto has = [&](const std::string& path) { return std::any_of(f.begin(), f.end(), [&](auto& x) { return x.path == path; }); };
        makeDir(A + "/Summer Trip");
        check(searchName("SUMMER T", p, f, T).empty() && f.size() == 1 && has(A + "/Summer Trip") && f[0].dir, "search ignoring case");

        makeDir(A + "/vide"); makeDir(A + "/vide/dedans");
        const char apple[] = {0, 5, 22, 7, 0, 2, 0, 0};
        FILE* a = fopen((root + A + "/._photo.jpg").c_str(), "wb");
        if (a) fwrite(apple, 8, 1, a), fclose(a);
        put(A + "/._important.txt", 100, 3);
        put(A + "/.DS_Store", 10, 4);
        bool ok = findJunk(p, f, A).empty();
        check(ok && has(A + "/._photo.jpg") && has(A + "/.DS_Store") && has(A + "/vide") && has(A + "/Summer Trip"), "clean up: find the junk");
        check(ok && f.size() == 4, "clean up: leave the rest alone");

        const size_t N = 1024 * 1024 + 3;
        put(A + "/un.bin", N, 7); put(A + "/vide/deux.bin", N, 7); put(A + "/autre.bin", N, 8);
        put(A + "/petit1.bin", 100, 9); put(A + "/petit2.bin", 100, 9);
        ok = findDuplicates(p, f, T).empty();
        check(ok && f.size() == 2 && has(A + "/un.bin") && has(A + "/vide/deux.bin") && f[0].group == f[1].group, "duplicates: same contents only");
        ok = findBiggest(p, f, A).empty() && f.size() >= 5 && f[0].size == N && f[2].size == N && f[3].size == 100;
        for (auto& x : f) ok &= !x.dir && x.size > 0;
        check(ok, "largest files: all folders, largest first");
        check(family("a.MP4") == MEDIA && family("/x.zip/b") == OTHER && family("n.txt") == TEXTFILE && family("jeu.chd") == GAME && family("p.jpeg") == IMAGE && family("fin.") == OTHER, "file types");
        bool full = true;
        for (int i = 0; i < 4; i++) {
            p.reset();
            i == 0 ? searchName("a", p, f, T) : i == 1 ? findBiggest(p, f, T) : i == 2 ? findJunk(p, f, T) : findDuplicates(p, f, T);
            full &= p.walk > 0.999 && p.walk < 1.001 && p.bytes == p.total && p.step == (i == 3 ? 2 : 0);
        }
        check(full, "progress: every tool ends at 100%");
        p.cancel = true;
        check(!findBiggest(p, f, T).empty() && !searchName("a", p, f, T).empty() && !findJunk(p, f, T).empty() && !findDuplicates(p, f, T).empty(), "cancel a search");

        check(half(PNG_TEST, sizeof PNG_TEST, 1000, 32, 16) && half(PNG_TEST, sizeof PNG_TEST, 8, 8, 4), "read and shrink a PNG image");
        check(half(JPG_TEST, sizeof JPG_TEST, 1000, 32, 16) && half(JPG_TEST, sizeof JPG_TEST, 8, 8, 4), "read and shrink a JPEG image");
        Pixels px;
        check(!decodeImage((const uint8_t*)"\xFF\xD8\xFFgarbage", 10, 100, 100, px), "refuse a damaged image");
    }
};
