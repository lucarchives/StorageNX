#include "finder.hpp"
#include "lang.hpp"
#include <algorithm>
#include <cctype>
#include <cstdio>
#include <cstring>
#include <map>
#include <memory>
using namespace fsx;

static const char* cancelled() { return tr("Recherche annulée."); }
static bool in(const std::string& p, std::initializer_list<const char*> dirs) {
    for (auto d : dirs) if (isInside(p, d)) return true;
    return false;
}

// Minuscules sans accents : « ete » trouve « Été ».
static std::string fold(const std::string& s) {
    static const char* LATIN = "aaaaaaaceeeeiiiidnoooooxouuuuyps" "aaaaaaaceeeeiiiidnooooo/ouuuuypy";
    std::string r;
    for (size_t i = 0; i < s.size(); i++) {
        unsigned char c = s[i], n = i + 1 < s.size() ? s[i + 1] : 0;
        if (c == 0xC3 && n >= 0x80 && n < 0xC0) r += LATIN[n - 0x80], i++;
        else if ((c == 0xCC && n >= 0x80) || (c == 0xCD && n >= 0x80 && n < 0xB0)) i++; // accent séparé (noms venus d'un Mac)
        else r += c < 0x80 ? (char)tolower(c) : (char)c;
    }
    return r;
}

// Part d'avancement de chaque sous-dossier ; un dossier sans sous-dossier compte aussitôt en entier.
static double childShare(const std::vector<Entry>& es, Progress& p, double share) {
    size_t n = std::count_if(es.begin(), es.end(), [](auto& e) { return e.dir; });
    if (!n) p.walked(share);
    return n ? share / n : 0;
}

static bool search(const std::string& dir, const std::string& q, Progress& p, std::vector<Found>& out, double share) {
    if (p.cancel) return false;
    std::vector<Entry> es;
    list(dir, es);
    p.setCurrent(dir);
    double part = childShare(es, p, share);
    for (auto& e : es) {
        std::string path = join(dir, e.name);
        p.files++;
        if (fold(e.name).find(q) != std::string::npos) out.push_back({path, e.dir, e.size});
        if (e.dir && !search(path, q, p, out, part)) return false;
    }
    return true;
}

std::string searchName(const std::string& query, Progress& p, std::vector<Found>& out, const std::string& from) {
    out.clear();
    if (!search(from, fold(query), p, out, 1)) return cancelled();
    std::stable_sort(out.begin(), out.end(), [](auto& a, auto& b) { return a.size > b.size; });
    return "";
}

Family family(const std::string& name) {
    static const char* EXT[FAMILIES] = {"", " JPG JPEG PNG BMP GIF WEBP TGA ", " MP4 MKV AVI MOV WEBM MP3 OGG FLAC WAV M4A OPUS ", " ZIP 7Z RAR GZ TAR XZ BZ2 ",
        " NRO NSP NSO XCI NCA NSZ XCZ OVL KIP ELF BIN CHD ISO CSO PBP NES SFC SMC GB GBC GBA NDS 3DS CIA N64 Z64 V64 GEN SMS GG WBFS RVZ GCM ",
        " TXT MD INI JSON CFG LOG XML YAML LUA CSV "};
    auto dot = name.rfind('.'), slash = name.rfind('/');
    if (dot == std::string::npos || dot + 1 == name.size() || (slash != std::string::npos && dot < slash)) return OTHER;
    std::string e = " " + name.substr(dot + 1) + " ";
    for (auto& c : e) c = toupper((unsigned char)c);
    for (int f = 1; f < FAMILIES; f++) if (strstr(EXT[f], e.c_str())) return (Family)f;
    return OTHER;
}

static void keepBiggest(std::vector<Found>& v) {
    std::stable_sort(v.begin(), v.end(), [](auto& a, auto& b) { return a.size > b.size; });
    size_t n[FAMILIES] = {};
    std::erase_if(v, [&](const Found& f) { return ++n[family(f.path)] > BIG_MAX; });
}
static bool biggest(const std::string& dir, Progress& p, std::vector<Found>& out, double share) {
    if (p.cancel) return false;
    std::vector<Entry> es;
    list(dir, es);
    p.setCurrent(dir);
    double part = childShare(es, p, share);
    for (auto& e : es) {
        std::string path = join(dir, e.name);
        if (e.dir) {
            // Jeux installés et emuMMC : ils rempliraient la liste et ne se suppriment pas à la main.
            if (in(path, {"/Nintendo", "/emuMMC"})) p.walked(part);
            else if (!biggest(path, p, out, part)) return false;
            continue;
        }
        p.files++;
        if (e.size) out.push_back({path, false, e.size});
        if (out.size() >= BIG_MAX * 20) keepBiggest(out); // mémoire bornée sur une carte très remplie
    }
    return true;
}
std::string findBiggest(Progress& p, std::vector<Found>& out, const std::string& from) {
    out.clear();
    if (!biggest(from, p, out, 1)) return cancelled();
    keepBiggest(out);
    return "";
}

static bool startsWith(const std::string& path, const char* magic, size_t n) {
    char b[8];
    FILE* f = fopen((root + path).c_str(), "rb");
    bool ok = f && fread(b, 1, n, f) == n && !memcmp(b, magic, n);
    if (f) fclose(f);
    return ok;
}

// Renvoie vrai si le dossier ne contient aucun fichier, à aucun niveau.
static bool junk(const std::string& dir, Progress& p, std::vector<Found>& out, double share) {
    std::vector<Entry> es;
    if (p.cancel || !list(dir, es)) return false; // illisible : surtout ne pas le dire vide
    p.setCurrent(dir);
    double part = childShare(es, p, share);
    bool empty = true;
    std::vector<Found> kids;
    for (auto& e : es) {
        std::string path = join(dir, e.name);
        p.files++;
        if (!e.dir) {
            empty = false;
            // « ._x » : vérifie la signature AppleDouble, un vrai fichier peut porter ce nom.
            if (e.name.rfind("._", 0) == 0 && startsWith(path, "\0\5\x16\7", 4)) out.push_back({path, false, e.size, tr("Fichier caché de Mac"), 0, true});
            else if (e.name == ".DS_Store") out.push_back({path, false, e.size, tr("Fichier caché de Mac"), 0, true});
            else if (sameName(e.name, "Thumbs.db") || sameName(e.name, "desktop.ini")) out.push_back({path, false, e.size, tr("Fichier caché de Windows"), 0, true});
            continue;
        }
        if (in(path, {"/Nintendo", "/emuMMC"})) { empty = false; p.walked(part); continue; }
        bool mac = dir == "/" && (e.name == ".Trashes" || e.name == ".Spotlight-V100" || e.name == ".fseventsd");
        bool crash = in(path, {"/atmosphere/crash_reports", "/atmosphere/fatal_reports", "/atmosphere/fatal_errors", "/atmosphere/erpt_reports"});
        if (mac || crash) {
            empty = false;
            p.walked(part);
            std::vector<Entry> sub;
            u64 s = 0;
            if (list(path, sub) && !sub.empty() && treeSize(path, p, s))
                out.push_back({path, true, s, crash ? tr("Rapports de crash") : e.name == ".Trashes" ? tr("Corbeille du Mac") : tr("Dossier caché de Mac"), 0, true});
        } else if (junk(path, p, out, part)) kids.push_back({path, true, 0, tr("Dossier vide")});
        else empty = false;
    }
    if (p.cancel) return false;
    // Un dossier vide peut être attendu par le CFW ou un homebrew : ne pas proposer ceux-là.
    if ((!empty || dir == "/") && !in(dir, {"/atmosphere", "/bootloader", "/switch"}))
        for (auto& k : kids) if (!in(k.path, {"/atmosphere", "/bootloader", "/switch"})) out.push_back(k);
    return empty;
}

std::string findJunk(Progress& p, std::vector<Found>& out, const std::string& from) {
    out.clear();
    junk(from, p, out, 1);
    if (p.cancel) return cancelled();
    std::stable_sort(out.begin(), out.end(), [](auto& a, auto& b) { return a.note != b.note ? a.note < b.note : a.size > b.size; });
    return "";
}

static bool collect(const std::string& dir, Progress& p, std::map<u64, std::vector<std::string>>& bySize, double share) {
    if (p.cancel) return false;
    std::vector<Entry> es;
    list(dir, es);
    p.setCurrent(dir);
    double part = childShare(es, p, share);
    for (auto& e : es) {
        std::string path = join(dir, e.name);
        if (!e.dir) { p.files++; if (e.size >= DUP_MIN) bySize[e.size].push_back(path); }
        else if (in(path, {"/Nintendo", "/emuMMC", "/.Trashes"})) p.walked(part);
        else if (!collect(path, p, bySize, part)) return false;
    }
    return true;
}

// Compare octet par octet : aucun risque de confondre deux fichiers.
static bool sameContent(const std::string& a, const std::string& b, char* buf, size_t half, Progress& p, u64 start) {
    FILE *f = fopen((root + a).c_str(), "rb"), *g = fopen((root + b).c_str(), "rb");
    bool ok = f && g;
    while (ok && !p.cancel) {
        size_t n = fread(buf, 1, half, f), k = fread(buf + half, 1, half, g);
        ok = n == k && !ferror(f) && !ferror(g) && !memcmp(buf, buf + half, n);
        start += n;
        p.bytes = std::max<u64>(p.bytes, start); // avance pendant les gros fichiers
        if (n < half) break;
    }
    if (f) fclose(f);
    if (g) fclose(g);
    return ok && !p.cancel;
}

std::string findDuplicates(Progress& p, std::vector<Found>& out, const std::string& from) {
    out.clear();
    std::map<u64, std::vector<std::string>> bySize;
    p.steps = 2;
    p.step = 1;
    if (!collect(from, p, bySize, 1)) return cancelled();
    u64 total = 0;
    for (auto& [s, v] : bySize) total += s * (v.size() - 1);
    p.total = total;
    p.step = 2;
    const size_t HALF = 2 << 20;
    auto buf = std::make_unique<char[]>(HALF * 2);
    struct Group { u64 size; std::vector<std::string> paths; };
    std::vector<Group> groups;
    u64 start = 0; // octets des fichiers déjà traités
    for (auto& [size, paths] : bySize) {
        std::vector<Group> here;
        for (size_t i = 0; i < paths.size(); i++) {
            p.setCurrent(base(paths[i]));
            Group* g = nullptr;
            for (auto& h : here) if (sameContent(h.paths[0], paths[i], buf.get(), HALF, p, start)) { g = &h; break; }
            if (p.cancel) return cancelled();
            if (g) g->paths.push_back(paths[i]); else here.push_back({size, {paths[i]}});
            if (i) p.bytes = start += size;
        }
        for (auto& h : here) if (h.paths.size() > 1) groups.push_back(h);
    }
    std::stable_sort(groups.begin(), groups.end(), [](auto& a, auto& b) { return a.size * (a.paths.size() - 1) > b.size * (b.paths.size() - 1); });
    for (size_t i = 0; i < groups.size(); i++)
        for (auto& path : groups[i].paths) out.push_back({path, false, groups[i].size, trn(groups[i].paths.size(), "{} exemplaire", "{} exemplaires"), (int)i + 1});
    return "";
}

std::string badName(const std::string& n) {
    if (n.empty() || n.find_first_not_of(" .") == std::string::npos) return tr("Il faut donner un nom.");
    if (n.find_first_of("/\\:*?\"<>|") != std::string::npos) return tr("Un nom ne peut pas contenir / \\ : * ? \" < > |");
    for (unsigned char c : n) if (c < 0x20 || c == 0x7F) return tr("Ce nom contient un caractère interdit.");
    if (n.back() == ' ' || n.back() == '.') return tr("Un nom ne peut pas finir par un espace ou un point.");
    if (!ascii(n)) return tr("Pas d'accents ni de caractères spéciaux : la console ne montrerait plus ce fichier.");
    if (n.size() > 255) return tr("Ce nom est trop long.");
    return "";
}
