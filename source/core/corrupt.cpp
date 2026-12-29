// Fichiers corrompus : lecture complète, puis contrôle de la structure des formats connus.
// En cas de doute (format chiffré, variante inconnue), le fichier n'est pas signalé.
#include "finder.hpp"
#include "lang.hpp"
#include <algorithm>
#include <cstring>
#include <memory>
#include <zlib.h>
using namespace fsx;

namespace {
const size_t BUF = 2 << 20;
enum State { GOOD, UNREADABLE, CUT, BROKEN, BLANK, ZEROS };

template <class T> T le(const uint8_t* b) { T v; memcpy(&v, b, sizeof v); return v; } // Switch et Mac : petit-boutiste
uint64_t be(const uint8_t* b, int n) { uint64_t v = 0; while (n--) v = v << 8 | *b++; return v; }

struct File {
    FILE* f;
    uint64_t size;
    bool at(uint64_t pos, void* to, size_t n) { return pos <= size && n <= size - pos && !fseeko(f, pos, SEEK_SET) && fread(to, 1, n, f) == n; }
};

std::string extension(const std::string& path) {
    std::string n = base(path);
    auto dot = n.rfind('.');
    if (dot == std::string::npos || n.rfind("._", 0) == 0) return ""; // « ._x » : fichier caché de Mac, pas une image
    n = n.substr(dot + 1);
    for (auto& c : n) c = tolower((unsigned char)c);
    return n;
}
bool any(const std::string& e, std::initializer_list<const char*> l) { return std::any_of(l.begin(), l.end(), [&](auto x) { return e == x; }); }

State nro(File& f) {
    uint8_t h[0x20];
    if (!f.at(0, h, sizeof h)) return CUT;
    if (memcmp(h + 0x10, "NRO0", 4)) return BROKEN;
    return le<uint32_t>(h + 0x18) > f.size ? CUT : GOOD;
}

State nsp(File& f) {
    uint8_t h[16];
    if (!f.at(0, h, sizeof h)) return CUT;
    if (memcmp(h, "PFS0", 4)) return BROKEN;
    uint64_t n = le<uint32_t>(h + 4), data = 16 + n * 24 + le<uint32_t>(h + 8);
    if (n > 100000) return BROKEN;
    if (data > f.size) return CUT;
    for (uint64_t i = 0; i < n; i++) {
        uint8_t e[16];
        if (!f.at(16 + i * 24, e, sizeof e)) return CUT;
        uint64_t off = le<uint64_t>(e), len = le<uint64_t>(e + 8), room = f.size - data;
        if (off > room || len > room - off) return CUT;
    }
    return GOOD;
}

State xci(File& f, bool compressed) {
    for (uint64_t start : {0, 0x1000}) { // certaines copies commencent par la zone des clés
        uint8_t h[0x20];
        if (!f.at(start + 0x100, h, sizeof h)) return CUT;
        if (memcmp(h, "HEAD", 4)) continue;
        // XCZ : l'en-tête garde la taille d'avant compression.
        return !compressed && start + (le<uint32_t>(h + 0x18) + 1ull) * 0x200 > f.size ? CUT : GOOD;
    }
    return BROKEN;
}

State sevenZip(File& f) {
    uint8_t h[32];
    if (!f.at(0, h, sizeof h)) return CUT;
    if (memcmp(h, "7z\xBC\xAF\x27\x1C", 6) || crc32(0, h + 12, 20) != le<uint32_t>(h + 8)) return BROKEN;
    uint64_t off = le<uint64_t>(h + 12), len = le<uint64_t>(h + 20), room = f.size - 32;
    if (off > room || len > room - off) return CUT;
    if (len > (64 << 20)) return GOOD;
    std::vector<uint8_t> end(len + 1);
    return f.at(32 + off, end.data(), len) && crc32(0, end.data(), len) == le<uint32_t>(h + 28) ? GOOD : BROKEN;
}

// MP4, MOV, M4A : suite de blocs « taille, type ».
State mp4(File& f) {
    bool index = false, media = false;
    for (uint64_t pos = 0; f.size - pos >= 8;) {
        uint8_t h[16] = {};
        if (!f.at(pos, h, 8)) return CUT;
        uint64_t len = be(h, 4);
        if (!pos) for (int i = 4; i < 8; i++) if (h[i] < 0x20 || h[i] > 0x7E) return BROKEN;
        index |= !memcmp(h + 4, "moov", 4);
        media |= !memcmp(h + 4, "mdat", 4);
        if (!len) break; // va jusqu'à la fin
        if (len == 1) { if (!f.at(pos, h, 16)) return CUT; len = be(h + 8, 8); }
        if (len < 8) { if (!pos) return BROKEN; break; } // remplissage en fin de fichier
        if (len > f.size - pos) return CUT;
        pos += len;
    }
    return media && !index ? CUT : GOOD; // sans index, la vidéo ne s'ouvre pas
}

State png(const std::vector<uint8_t>& d) {
    for (size_t p = 8; d.size() - p >= 12;) {
        uint64_t len = be(&d[p], 4);
        if (len > d.size() - p - 12) return CUT;
        if (crc32(0, &d[p + 4], len + 4) != be(&d[p + 8 + len], 4)) return BROKEN;
        if (!memcmp(&d[p + 4], "IEND", 4)) return GOOD;
        p += len + 12;
    }
    return CUT;
}

State jpeg(const std::vector<uint8_t>& d) {
    for (size_t p = 2; p + 4 <= d.size();) {
        if (d[p] != 0xFF) return BROKEN;
        uint8_t m = d[p + 1];
        if (m == 0xFF) { p++; continue; }
        if (m == 0xD9) return GOOD;
        if (m == 0x01 || (m >= 0xD0 && m <= 0xD8)) { p += 2; continue; }
        size_t len = be(&d[p + 2], 2);
        if (len < 2) return BROKEN;
        p += 2 + len; // saute la miniature, qui a sa propre fin
        if (m != 0xDA) continue;
        for (; p + 1 < d.size(); p++) if (d[p] == 0xFF && d[p + 1] == 0xD9) return GOOD;
    }
    return CUT;
}

State image(File& f) {
    if (f.size > (64 << 20)) return GOOD;
    std::vector<uint8_t> d(f.size);
    if (!f.at(0, d.data(), d.size())) return UNREADABLE;
    auto is = [&](size_t at, const char* s, size_t n) { return d.size() >= at + n && !memcmp(&d[at], s, n); };
    // Le contenu décide : un PNG nommé .jpg s'ouvre quand même.
    if (is(0, "\x89PNG\r\n\x1A\n", 8)) return png(d);
    if (is(0, "\xFF\xD8", 2)) return jpeg(d);
    if (is(0, "RIFF", 4) && is(8, "WEBP", 4)) return le<uint32_t>(&d[4]) + 8ull > d.size() ? CUT : GOOD;
    return is(0, "GIF8", 4) || is(0, "BM", 2) || is(4, "ftyp", 4) ? GOOD : BROKEN;
}

// Relit chaque fichier de l'archive et compare sa somme de contrôle.
State zip(File& f, uint8_t* buf, Progress& p, uint64_t start) {
    size_t tail = std::min<uint64_t>(f.size, 65557);
    std::vector<uint8_t> t(tail);
    if (!f.at(f.size - tail, t.data(), tail)) return UNREADABLE;
    int64_t e = (int64_t)tail - 22;
    while (e >= 0 && memcmp(&t[e], "PK\5\6", 4)) e--;
    if (e < 0) return !memcmp(t.data(), "PK", 2) || tail < f.size ? CUT : BROKEN;
    uint32_t len = le<uint32_t>(&t[e + 12]), off = le<uint32_t>(&t[e + 16]);
    uint16_t n = le<uint16_t>(&t[e + 10]);
    if (le<uint16_t>(&t[e + 4]) || n == 0xFFFF || len == 0xFFFFFFFF || off == 0xFFFFFFFF) return GOOD; // en plusieurs morceaux ou ZIP64
    uint64_t end = f.size - tail + e;
    if ((uint64_t)off + len > end) return CUT;
    uint64_t shift = end - len - off; // données ajoutées devant l'archive
    std::vector<uint8_t> dir(len + 1);
    if (!f.at(off + shift, dir.data(), len)) return UNREADABLE;
    size_t half = BUF / 2;
    for (size_t at = 0, i = 0; i < n; i++) {
        if (at + 46 > len || memcmp(&dir[at], "PK\1\2", 4)) return BROKEN;
        const uint8_t* c = &dir[at];
        at += 46 + le<uint16_t>(c + 28) + le<uint16_t>(c + 30) + le<uint16_t>(c + 32);
        uint16_t flags = le<uint16_t>(c + 8), how = le<uint16_t>(c + 10);
        uint32_t crc = le<uint32_t>(c + 16), left = le<uint32_t>(c + 20), real = le<uint32_t>(c + 24), where = le<uint32_t>(c + 42);
        if ((flags & 1) || (how && how != 8) || left == 0xFFFFFFFF || real == 0xFFFFFFFF || where == 0xFFFFFFFF) continue; // chiffré, autre méthode, ZIP64
        if (!left && !real) continue; // dossier ou fichier vide
        uint8_t h[30];
        uint64_t pos = where + shift;
        if (!f.at(pos, h, sizeof h) || memcmp(h, "PK\3\4", 4)) return BROKEN;
        pos += 30 + le<uint16_t>(h + 26) + le<uint16_t>(h + 28);
        if (pos > f.size || left > f.size - pos || fseeko(f.f, pos, SEEK_SET)) return CUT;
        z_stream z{};
        if (how && inflateInit2(&z, -15) != Z_OK) return GOOD; // mémoire
        uint32_t sum = 0;
        uint64_t got = 0;
        int r = Z_OK;
        bool ok = true;
        while (left && ok && r != Z_STREAM_END && !p.cancel) {
            size_t k = fread(buf, 1, std::min<uint64_t>(left, half), f.f);
            if (!k) { ok = false; break; }
            left -= k;
            pos += k;
            p.bytes = std::max<u64>(p.bytes, start + std::min(pos, f.size));
            if (!how) { sum = crc32(sum, buf, k); got += k; continue; }
            z.next_in = buf;
            z.avail_in = k;
            do {
                z.next_out = buf + half;
                z.avail_out = half;
                r = inflate(&z, Z_NO_FLUSH);
                size_t w = half - z.avail_out;
                sum = crc32(sum, buf + half, w);
                got += w;
                ok = r == Z_OK || r == Z_STREAM_END || r == Z_BUF_ERROR;
            } while (ok && r != Z_STREAM_END && !z.avail_out && got <= real && !p.cancel);
            ok &= got <= real;
        }
        if (how) inflateEnd(&z);
        if (p.cancel) return GOOD;
        if (!ok || (how && r != Z_STREAM_END) || got != real || sum != crc) return BROKEN;
    }
    return GOOD;
}

State check(const std::string& path, uint64_t size, uint8_t* buf, Progress& p, uint64_t start) {
    std::string e = extension(path);
    bool img = any(e, {"jpg", "jpeg", "png", "gif", "bmp", "webp"}), app = any(e, {"nro", "ovl"}), pfs = any(e, {"nsp", "nsz"}), card = any(e, {"xci", "xcz"}),
         video = any(e, {"mp4", "m4a", "mov"}), known = img || app || pfs || card || video || any(e, {"zip", "7z"});
    if (!size) return known ? BLANK : GOOD; // ailleurs, un fichier vide est souvent voulu
    std::unique_ptr<FILE, int (*)(FILE*)> f(fopen((root + path).c_str(), "rb"), fclose);
    if (!f) return UNREADABLE;
    bool zeros = true;
    uint64_t got = 0;
    while (got < size) {
        if (p.cancel) return GOOD;
        size_t n = fread(buf, 1, std::min<uint64_t>(BUF, size - got), f.get());
        if (!n) return UNREADABLE;
        zeros = zeros && !buf[0] && !memcmp(buf, buf + 1, n - 1);
        p.bytes = start + (got += n);
    }
    Family fam = family(path);
    if (zeros) return known || fam == MEDIA || fam == ARCHIVE || fam == TEXTFILE ? ZEROS : GOOD; // une sauvegarde d'émulateur peut être à zéro
    File x{f.get(), size};
    State s = img ? image(x) : app ? nro(x) : pfs ? nsp(x) : card ? xci(x, e == "xcz") : video ? mp4(x) : e == "7z" ? sevenZip(x) : e == "zip" ? zip(x, buf, p, start + size) : GOOD;
    return s != GOOD && ferror(f.get()) ? UNREADABLE : s;
}

uint64_t cost(const std::string& path, uint64_t size) { return extension(path) == "zip" ? size * 2 : size; } // les ZIP sont lus deux fois

struct Todo { std::string path; uint64_t size; };
bool walk(const std::string& dir, Progress& p, std::vector<Todo>& todo, std::vector<Found>& out, double share) {
    if (p.cancel) return false;
    std::vector<Entry> es;
    if (!list(dir, es)) out.push_back({dir, true, 0, tr("Dossier illisible")});
    p.setCurrent(dir);
    size_t dirs = std::count_if(es.begin(), es.end(), [](auto& e) { return e.dir; });
    if (!dirs) p.walked(share);
    for (auto& e : es) {
        std::string path = join(dir, e.name);
        if (!e.dir) { p.files++; p.total += cost(path, e.size); todo.push_back({path, e.size}); }
        // Contenus chiffrés, parfois verrouillés par la console, qui a sa propre vérification.
        else if (isInside(path, "/Nintendo") || isInside(path, "/emuMMC") || isInside(path, "/.Trashes")) p.walked(share / dirs);
        else if (!walk(path, p, todo, out, share / dirs)) return false;
    }
    return true;
}
}

std::string findCorrupt(Progress& p, std::vector<Found>& out, const std::string& from) {
    out.clear();
    std::vector<Todo> todo;
    p.steps = 2;
    p.step = 1;
    if (!walk(from, p, todo, out, 1)) { out.clear(); return tr("Recherche annulée."); }
    // Les petits d'abord : arrêtée en route, la vérification a déjà vu presque tous les fichiers.
    std::stable_sort(todo.begin(), todo.end(), [](auto& a, auto& b) { return a.size < b.size; });
    p.step = 2;
    auto buf = std::make_unique<uint8_t[]>(BUF);
    const char* NOTE[] = {"", tr("Fichier illisible"), tr("Fichier incomplet"), tr("Contenu abîmé"), tr("Fichier vide"), tr("Contenu effacé")};
    u64 start = 0;
    for (auto& t : todo) {
        p.setCurrent(t.path);
        State s = check(t.path, t.size, buf.get(), p, start);
        if (p.cancel) break;
        if (s) out.push_back({t.path, false, t.size, NOTE[s]});
        p.bytes = start += cost(t.path, t.size);
    }
    std::stable_sort(out.begin(), out.end(), [](auto& a, auto& b) { return a.size > b.size; });
    if (p.cancel) return out.empty() ? tr("Recherche annulée.") : tr("Vérification arrêtée : liste incomplète.");
    return "";
}
