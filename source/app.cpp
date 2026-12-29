#include "app.hpp"
#include "gfx.hpp"
#include "lang.hpp"
#include "logo.hpp"
#include <algorithm>
#include <cstdio>
#include <cstring>
#include <strings.h>
using namespace fsx;

// ---------------------------------------------------------------- textes

std::string human(uint64_t b) {
    const char* U[] = {tr("o"), tr("Ko"), tr("Mo"), tr("Go"), tr("To")};
    double v = b;
    int i = 0;
    while (v >= 1024 && i < 4) v /= 1024, i++;
    char s[32];
    snprintf(s, sizeof s, i && v < 100 ? "%.1f %s" : "%.0f %s", v, U[i]);
    if (lang != EN) for (char* c = s; *c; c++) if (*c == '.') *c = ',';
    return s;
}
static std::string percent(uint64_t part, uint64_t total) {
    double v = total ? 100.0 * part / total : 0;
    if (part && v < 0.1) return std::string(lang == EN ? "< 0.1" : "< 0,1") + tr(" %");
    char s[32];
    snprintf(s, sizeof s, "%.1f%s", v, tr(" %"));
    if (lang != EN) for (char* c = s; *c; c++) if (*c == '.') *c = ',';
    return s;
}
static std::vector<std::string> chars(const std::string& s) {
    std::vector<std::string> ch;
    for (size_t i = 0; i < s.size();) {
        size_t n = 1;
        while (i + n < s.size() && (s[i + n] & 0xC0) == 0x80) n++;
        ch.push_back(s.substr(i, n));
        i += n;
    }
    return ch;
}
// Raccourcit au milieu : la fin (extension, numéro) reste lisible.
static std::string fit(const std::string& s, int size, int w) {
    if (gfx::textW(s, size) <= w) return s;
    auto ch = chars(s);
    auto build = [&](int keep) {
        std::string r;
        int tail = keep / 3, head = keep - tail;
        for (int i = 0; i < head; i++) r += ch[i];
        r += "…";
        for (size_t i = ch.size() - tail; i < ch.size(); i++) r += ch[i];
        return r;
    };
    int lo = 0, hi = (int)ch.size() - 1;
    while (lo < hi) {
        int mid = (lo + hi + 1) / 2;
        if (gfx::textW(build(mid), size) <= w) lo = mid; else hi = mid - 1;
    }
    return build(lo);
}

// UTF-8 garanti : un octet invalide est lu comme du Latin-1 (vieux fichiers Windows).
static std::vector<std::string> cleanLines(const std::string& s) {
    std::vector<std::string> out(1);
    for (size_t i = s.rfind("\xEF\xBB\xBF", 0) == 0 ? 3 : 0; i < s.size();) {
        unsigned char c = s[i];
        size_t n = c < 0x80 ? 1 : c >= 0xC2 && c < 0xE0 ? 2 : (c & 0xF0) == 0xE0 ? 3 : c >= 0xF0 && c < 0xF5 ? 4 : 0;
        bool ok = n && i + n <= s.size();
        for (size_t k = 1; ok && k < n; k++) ok = (s[i + k] & 0xC0) == 0x80;
        if (ok && n == 3) { // formes trop longues et demi-codets
            unsigned char d = s[i + 1];
            ok = !(c == 0xE0 && d < 0xA0) && !(c == 0xED && d >= 0xA0);
        } else if (ok && n == 4) {
            unsigned char d = s[i + 1];
            ok = !(c == 0xF0 && d < 0x90) && !(c == 0xF4 && d >= 0x90);
        }
        if (!ok) { out.back() += (char)(0xC0 | c >> 6); out.back() += (char)(0x80 | (c & 0x3F)); i++; continue; }
        if (c == '\n') out.push_back("");
        else if (c == '\t') out.back() += "    ";
        else if (c >= 0x20 && c != 0x7F) out.back().append(s, i, n);
        i += n;
    }
    return out;
}
static std::vector<std::string> wrap(const std::string& text, int size, int w) {
    std::vector<std::string> out;
    for (auto& line : cleanLines(text)) {
        if (line.size() < 600 && gfx::textW(line, size) <= w) { out.push_back(line); continue; }
        auto ch = chars(line);
        for (size_t at = 0; at < ch.size();) {
            auto part = [&](int n) { std::string r; for (int i = 0; i < n; i++) r += ch[at + i]; return r; };
            int lo = 1, hi = std::min<size_t>(300, ch.size() - at);
            while (lo < hi) {
                int mid = (lo + hi + 1) / 2;
                if (gfx::textW(part(mid), size) <= w) lo = mid; else hi = mid - 1;
            }
            if (at + lo < ch.size())
                for (int k = lo; k > lo / 2; k--) if (ch[at + k - 1] == " ") { lo = k; break; }
            out.push_back(part(lo));
            at += lo;
        }
    }
    return out;
}

static std::string danger(const std::string& path) {
    static const char* SYS[] = {"/Nintendo", "/emuMMC", "/atmosphere", "/bootloader", "/hbmenu.nro", "/payload.bin", "/boot.dat", "/boot.ini"};
    for (auto s : SYS)
        if (isInside(path, s)) {
            if (sameName(s, "/Nintendo")) return tr("Ce dossier contient vos jeux installés : ils ne démarreront plus.");
            if (sameName(s, "/emuMMC")) return tr("Ce dossier contient l'emuMMC : elle ne démarrera plus.");
            return tr("Élément du système (CFW) : la console pourrait ne plus démarrer dessus.");
        }
    if (sameName(path, "/switch")) return tr("Ce dossier contient tous vos homebrews.");
    return "";
}

static const char* SIZES = "/switch/StorageNX/sizes.txt";

App::App() {
    space(freeB, totalB);
    u64 used;
    // Les sauvegardes des jeux font un peu bouger la carte : seul un vrai écart compte.
    if (index.load(SIZES, used) && index.complete) outdated = (totalB - freeB > used ? totalB - freeB - used : used - (totalB - freeB)) > 64 << 20;
    makeDir("/switch/StorageNX"); // déjà là, sauf si l'application est rangée ailleurs
    open("/");
    th = std::thread(&App::worker, this);
}
App::~App() {
    { std::lock_guard l(m); stop = true; bg.cancel = true; prog.cancel = true; }
    cv.notify_all();
    th.join();
    saveSizes(); // une première lecture interrompue reprendra où elle en était
    closeViewer();
    for (auto& g : games) gfx::release(g.tex);
    gfx::release(logoTex);
}

// ---------------------------------------------------------------- fond

void App::saveSizes() {
    u64 f, t;
    if (index.changed.exchange(false) && space(f, t)) index.save(SIZES, t - f); // en cas d'échec : ne pas insister
}

void App::worker() {
    std::unique_lock l(m);
    while (!stop) {
        if (hasOp) {
            hasOp = false;
            Op o = op;
            l.unlock();
            std::string r = run(o);
            l.lock();
            opResult = r;
            if (o.kind <= MKDIR) homesDone = false;
            opEnded = true;
            opBusy = false;
        } else if (!homesDone || !gamesDone || !index.complete || rescan || !unsized.empty()) {
            bg.cancel = false;
            bgBusy = true;
            l.unlock();
            background();
            l.lock();
        } else if (index.changed) {
            l.unlock();
            saveSizes();
            l.lock();
        } else {
            bgBusy = false;
            cv.wait(l);
        }
    }
}

void App::background() {
    bool needHomes, needGames;
    std::string dir;
    { std::lock_guard l(m); needHomes = !homesDone; needGames = !gamesDone; if (!unsized.empty()) dir = unsized.back(); }
    if (rescan.exchange(false)) index.clear(), bg.files = 0;
    if (needHomes) {
        auto h = loadHomebrews();
        std::lock_guard l(m);
        newHomes = std::move(h);
        homesDone = freshHomes = true;
    } else if (needGames) {
        std::vector<Title> g;
        auto e = loadGames(g, bg);
        std::lock_guard l(m);
        if (bg.cancel) return;
        newGames = std::move(g);
        gamesError = e;
        gamesDone = freshGames = true;
    } else {
        u64 s;
        if (!index.complete) { if (index.scan("/", bg, s)) index.complete = freshSizes = true; return; }
        if (!index.get(dir, s)) index.add(dir, bg);
        std::lock_guard l(m);
        if (bg.cancel) return; // on reprendra
        unsized.erase(std::remove(unsized.begin(), unsized.end(), dir), unsized.end());
        if (index.get(dir, s)) freshSizes = true;
    }
}

std::string App::view(const std::string& path) {
    const size_t TEXT_MAX = 128 << 10, IMG_MAX = 40 << 20;
    bool d; u64 size;
    if (!info(path, d, size) || d) return trf("{} n'existe plus.", {quoted(base(path))});
    if (!size) return tr("Ce fichier est vide.");
    FILE* f = fopen((root + path).c_str(), "rb");
    if (!f) return tr("Ce fichier ne peut pas être lu.");
    std::string data(std::min<u64>(size, TEXT_MAX), 0);
    data.resize(fread(data.data(), 1, data.size(), f));
    std::string err;
    if (isImage((const uint8_t*)data.data(), data.size())) {
        size_t have = data.size();
        if (size > IMG_MAX) err = tr("Cette image est trop lourde pour l'aperçu.");
        else {
            data.resize(size);
            Pixels p;
            if (size > have) have += fread(data.data() + have, 1, size - have, f);
            if (have != size || !decodeImage((const uint8_t*)data.data(), size, 1200, 600, p)) err = tr("Cette image ne peut pas être affichée.");
            std::lock_guard l(m);
            newPix = std::move(p);
        }
    } else if (data.find('\0') != std::string::npos) err = tr("Pas d'aperçu pour ce type de fichier.");
    else {
        if (size > data.size()) {
            auto nl = data.rfind('\n');
            if (nl != std::string::npos) data.resize(nl + 1);
            data += "\n" + trf("[Seul le début est affiché. Taille du fichier : {}]", {human(size)});
        }
        std::lock_guard l(m);
        newText = std::move(data);
    }
    fclose(f);
    return err;
}

std::string App::run(const Op& o) {
    prog.setCurrent(tr("Préparation…"));
    if (o.kind == VIEW) return view(o.paths[0]);
    if (o.kind == CONTENTS) {
        prog.setCurrent("");
        std::vector<Installed> v;
        std::string e = loadContents(o.app, v);
        std::lock_guard l(m);
        newContents = std::move(v);
        return e;
    }
    if (o.kind == UNINSTALL) return uninstallAll(o);
    if (o.kind >= SEARCH) {
        std::vector<Found> r;
        std::string e = o.kind == SEARCH ? searchName(o.arg, prog, r) : o.kind == BIG ? findBiggest(prog, r) : o.kind == JUNK ? findJunk(prog, r) : o.kind == DUPES ? findDuplicates(prog, r) : findCorrupt(prog, r);
        std::lock_guard l(m);
        newFound = std::move(r);
        return e;
    }
    if (o.kind == MKDIR) {
        auto e = makeDir(o.paths[0]);
        if (!e.empty()) return e;
        Progress p;
        index.add(o.paths[0], p);
        return trf("Dossier {} créé.", {quoted(base(o.paths[0]))});
    }

    size_t done = 0, skipped = 0;
    std::vector<u64> sizes(o.paths.size());
    u64 total = 0;
    for (size_t i = 0; i < o.paths.size(); i++) {
        bool d;
        if (!info(o.paths[i], d, sizes[i])) return trf("{} n'existe plus.", {quoted(base(o.paths[i]))});
        if ((o.kind == COPY || o.kind == MOVE) && d && isInside(o.arg, o.paths[i])) return trf("{} ne peut pas aller dans lui-même.", {quoted(base(o.paths[i]))});
        if (d && !index.get(o.paths[i], sizes[i]) && !treeSize(o.paths[i], prog, sizes[i]) && prog.cancel) return tr("Opération annulée.");
        total += sizes[i];
    }
    if (o.kind == COPY) {
        u64 f, t;
        if (space(f, t) && total > f) return trf("Place insuffisante : il faut {}, il reste {}.", {human(total), human(f)});
    }
    if (o.kind == COPY || o.kind == DELETE) prog.total = total;

    std::string err;
    for (size_t i = 0; i < o.paths.size() && err.empty(); i++) {
        const std::string& src = o.paths[i];
        bool dir; u64 s;
        Progress p; // non annulable : remet les tailles à jour quoi qu'il arrive
        if (o.kind == DELETE) {
            info(src, dir, s);
            bool counted = !dir || index.get(src, s);
            err = removeTree(src, prog);
            index.forget(src, counted ? sizes[i] : 0);
            if (!err.empty()) index.add(src, p); // reste partiel
        } else if (o.kind == MOVE && sameName(parent(src), o.arg)) {
            skipped++;
            continue;
        } else if (!info(src, dir, s)) {
            err = trf("{} n'existe plus.", {quoted(base(src))});
        } else if (o.kind == COPY) {
            std::string dst = join(o.arg, freeName(o.arg, base(src), dir));
            bool created = false;
            err = copyTree(src, dst, prog, created);
            if (!err.empty() && created) removeTree(dst, p); // pas de copie à moitié faite
            if (created) index.add(dst, p);
        } else {
            std::string dst = o.kind == RENAME ? join(parent(src), o.arg) : join(o.arg, freeName(o.arg, base(src), dir));
            bool known = !dir || index.get(src, s);
            err = fsx::move(src, dst);
            if (err.empty()) {
                if (known) index.moved(src, dst, sizes[i]);
                else index.forget(src, 0), index.add(dst, p);
            }
        }
        if (err.empty()) done++;
    }
    if (!err.empty()) return err;
    if (!done && skipped) return tr("Déjà dans ce dossier.");
    if (o.kind == RENAME) return trf("Renommé en {}.", {quoted(o.arg)});
    if (o.kind == DELETE) return trn(done, "{} élément supprimé.", "{} éléments supprimés.");
    if (o.kind == COPY) return trn(done, "{} élément copié.", "{} éléments copiés.");
    return trn(done, "{} élément déplacé.", "{} éléments déplacés.");
}

// Un par un, et on s'arrête à la première erreur.
std::string App::uninstallAll(const Op& o) {
    std::string e;
    size_t done = 0;
    bool sd = false;
    for (auto& t : o.what) prog.total += t.item.size;
    for (auto& t : o.what) {
        if (prog.cancel) { e = tr("Opération annulée."); break; }
        prog.setCurrent(t.name);
        e = t.whole ? uninstallGame(t.app) : uninstall(t.app, t.item);
        sd |= t.whole || t.item.sd;
        if (!e.empty()) { if (o.what.size() > 1) e = quoted(t.name) + " : " + e; break; }
        prog.bytes += t.item.size;
        done++;
    }
    prog.setCurrent("");
    std::vector<Installed> v;
    std::string e2 = o.what[0].whole ? "" : loadContents(o.what[0].app, v);
    if (sd) for (const char* d : {"/Nintendo", "/emuMMC"}) {
        u64 s;
        Progress p;
        if (index.get(d, s)) index.forget(d, s), index.add(d, p); // la taille a changé sans passer par nous
    }
    std::lock_guard l(m);
    newContents = std::move(v);
    newGone = done;
    if (!e.empty()) return e;
    if (!e2.empty()) return e2;
    return "";
}

// ---------------------------------------------------------------- état

static std::string contentName(const Installed& c) {
    std::string n = std::to_string(c.type == Installed::UPDATE ? c.version : c.id & 0xFFF);
    return c.type == Installed::UPDATE ? trf("Mise à jour v{}", {n}) : c.type == Installed::DLC ? "DLC " + n : trf("Mise à jour du DLC {}", {n});
}

int App::count() const {
    return tab == FILES ? rows.size() : tab == GAMES ? (showContents ? contents.size() : games.size()) : tab == HOMEBREW ? homes.size() : showFound ? found.size() : TOOL_COUNT;
}
std::string App::selected() const {
    if (!count()) return "";
    int s = sel[tab];
    return tab == FILES ? rows[s].name : tab == GAMES ? (showContents ? contentName(contents[s]) : games[s].name) : tab == HOMEBREW ? homes[s].name : showFound ? found[s].path : "";
}

void App::open(const std::string& want, const std::string& select) {
    std::string dir = want;
    std::vector<Entry> es;
    bool d; u64 s;
    while (!(readable = list(dir, es)) && dir != "/" && !info(dir, d, s)) dir = parent(dir); // dossier disparu : remonter
    if (dir != cwd) marked.clear(), curTab = -1;
    cwd = dir;
    rows.clear();
    for (auto& e : es) // les dossiers restent visibles, pour pouvoir circuler
        if (e.dir || !filter[FILES] || family(e.name) == filter[FILES]) rows.push_back({e.name, e.dir, e.size, !e.dir});
    hidden = rows.empty() && !es.empty();
    for (auto it = marked.begin(); it != marked.end();)
        it = std::none_of(rows.begin(), rows.end(), [&](auto& r) { return r.name == *it; }) ? marked.erase(it) : std::next(it);
    bool idle;
    { std::lock_guard l(m); idle = unsized.empty(); } // sinon le fil de fond est peut-être en train de compter
    if (index.complete && readable && idle) { // la carte a pu changer depuis l'enregistrement des tailles
        u64 sum = 0;
        std::vector<std::string> unknown;
        for (auto& e : es) {
            u64 n = e.size;
            if (e.dir && !index.get(join(dir, e.name), n)) unknown.push_back(join(dir, e.name));
            sum += n;
        }
        if (unknown.empty()) index.correct(dir, sum);
        std::lock_guard l(m);
        if (!unknown.empty() || index.changed) unsized = unknown, bgBusy = true, cv.notify_all();
    }
    int keep = sel[FILES];
    sel[FILES] = 0;
    updateSizes(true);
    // Après une suppression, le curseur reste à la même hauteur.
    sel[FILES] = select.empty() ? 0 : std::clamp(keep, 0, std::max(0, (int)rows.size() - 1));
    for (size_t i = 0; i < rows.size(); i++) if (rows[i].name == select) sel[FILES] = i;
}

void App::updateSizes(bool resort) {
    for (auto& r : rows) {
        u64 s;
        if (r.dir && index.get(join(cwd, r.name), s) && (!r.known || s != r.size)) r.size = s, r.known = true, resort = true;
    }
    for (auto& t : homes) {
        u64 s;
        if (t.dir && index.get(t.path, s) && s != t.size) t.size = s, resort = true;
    }
    if (!resort) return;
    // Le curseur suit son élément quand les tailles arrivent.
    std::string cur = rows.empty() ? "" : rows[sel[FILES]].name;
    std::sort(rows.begin(), rows.end(), [&](const Row& a, const Row& b) {
        if (!byName[FILES] && a.size != b.size) return a.size > b.size;
        if (byName[FILES] && a.dir != b.dir) return a.dir;
        int c = strcasecmp(a.name.c_str(), b.name.c_str());
        return c ? c < 0 : a.name < b.name;
    });
    for (size_t i = 0; i < rows.size(); i++) if (rows[i].name == cur) sel[FILES] = i;
    sortTitles(HOMEBREW);
}

// Jeux ou homebrews ; le curseur suit son élément.
void App::sortTitles(int t) {
    auto& v = t == GAMES ? games : homes;
    if (v.empty()) return;
    auto cur = std::make_pair(v[sel[t]].name, v[sel[t]].path);
    std::stable_sort(v.begin(), v.end(), [&](const Title& a, const Title& b) {
        if (!byName[t] && a.size != b.size) return a.size > b.size;
        return strcasecmp(a.name.c_str(), b.name.c_str()) < 0;
    });
    for (size_t i = 0; i < v.size(); i++) if (std::make_pair(v[i].name, v[i].path) == cur) sel[t] = i;
}

// Reconstruit la liste visible des résultats ; ce que le filtre cache est décoché.
void App::refilter() {
    std::set<std::string> on;
    for (auto& f : found) if (f.mark) on.insert(f.path);
    int want = filter[TOOLS];
    std::set<int> groups; // doublons : un groupe s'affiche en entier ou pas du tout
    for (auto& f : foundAll) if (family(f.path) == want) groups.insert(f.group);
    found.clear();
    for (auto& f : foundAll) {
        if (want && (foundKind == DUPES ? !groups.count(f.group) : f.dir || family(f.path) != want)) continue;
        if (foundKind == BIG && found.size() >= bigLimit) break;
        found.push_back(f);
        found.back().mark = on.count(f.path);
    }
    if (byName[TOOLS] && (foundKind == SEARCH || foundKind == BIG || foundKind == CORRUPT))
        std::stable_sort(found.begin(), found.end(), [](auto& a, auto& b) { return strcasecmp(base(a.path).c_str(), base(b.path).c_str()) < 0; });
    sel[TOOLS] = std::clamp(sel[TOOLS], 0, std::max(0, (int)found.size() - 1));
}

void App::updateBlocks() {
    blocks.clear();
    std::vector<Entry> es;
    list("/", es);
    for (auto& e : es) {
        u64 s = e.size;
        if (e.dir) index.get("/" + e.name, s);
        if (s) blocks.push_back({e.name, s});
    }
    std::sort(blocks.begin(), blocks.end(), [](auto& a, auto& b) { return a.second > b.second; });
}

void App::tick() {
    bool sort = false, ended = opEnded.exchange(false), partial = false; // partial : vérification arrêtée, avec des résultats
    std::string result, text;
    Pixels pix;
    std::vector<Installed> list;
    size_t goneGames = 0;
    {
        std::lock_guard l(m);
        if (freshHomes) {
            freshHomes = false;
            sort = true;
            homes = std::move(newHomes);
            sel[HOMEBREW] = std::clamp(sel[HOMEBREW], 0, std::max(0, (int)homes.size() - 1));
        }
        if (freshGames) {
            freshGames = false;
            games = std::move(newGames);
            sel[GAMES] = 0;
            sortTitles(GAMES);
        }
        if (ended) result = opResult, text = std::move(newText), pix = std::move(newPix), newText.clear(), newPix = {};
        if (ended && (op.kind == CONTENTS || op.kind == UNINSTALL)) list = std::move(newContents), goneGames = newGone;
        if (ended && op.kind >= SEARCH && (result.empty() || (partial = op.kind == CORRUPT && !newFound.empty()))) foundAll = std::move(newFound);
    }
    for (auto& g : games) if (g.icon.w) g.tex = gfx::upload(g.icon), g.icon = {};
    bool complete = index.complete, sized = freshSizes.exchange(false);
    if (outdated.exchange(false)) toast = tr("La carte a changé. Pour recalculer : X, Actualiser les tailles.");
    if (sized && complete && !ended && !opBusy) open(cwd, rows.empty() ? "" : rows[sel[FILES]].name); // vérifie aussi le dossier affiché
    if (sized && complete && refreshing) refreshing = false, toast = tr("Tailles actualisées.");
    if (ended && op.kind == VIEW) {
        if (!result.empty()) { toast = result; return; }
        viewTitle = base(op.paths[0]);
        viewScroll = 0;
        if (pix.w) viewTex = gfx::upload(pix), viewW = pix.w, viewH = pix.h;
        else viewLines = wrap(text, 19, 1140);
        modal = VIEWER;
    } else if (ended && op.kind == CONTENTS) {
        if (!result.empty() || list.empty()) { toast = result.empty() ? tr("Aucune mise à jour ni DLC installé.") : result; return; }
        gameSel = sel[GAMES];
        contents = std::move(list);
        showContents = true;
        sel[GAMES] = scroll[GAMES] = 0;
        curTab = -1;
    } else if (ended && op.kind == UNINSTALL) {
        toast = result.empty() ? tr("Suppression terminée.") : result;
        space(freeB, totalB);
        if (op.what[0].whole) {
            std::set<u64> ids;
            for (size_t i = 0; i < goneGames; i++) ids.insert(op.what[i].app);
            for (auto& g : games) if (ids.count(g.id)) gfx::release(g.tex);
            std::erase_if(games, [&](auto& g) { return ids.count(g.id) > 0; });
            sel[GAMES] = std::clamp(sel[GAMES], 0, std::max(0, (int)games.size() - 1));
        } else {
            // Une liste vide avec une erreur est peut-être une lecture ratée : ne rien en déduire.
            if (result.empty() || !list.empty()) for (auto& t : op.what) {
                auto& i = t.item;
                if (std::any_of(list.begin(), list.end(), [&](auto& c) { return c.id == i.id && c.version == i.version && c.sd == i.sd; })) continue;
                auto& g = games[gameSel];
                u64& part = i.type == Installed::UPDATE ? g.patch : g.dlc;
                if (i.sd) part -= std::min(part, i.size), g.size -= std::min(g.size, i.size);
                else g.internal -= std::min(g.internal, i.size);
            }
            contents = std::move(list);
            sel[GAMES] = std::clamp(sel[GAMES], 0, std::max(0, (int)contents.size() - 1));
            if (contents.empty()) closeContents();
        }
        if (complete) updateBlocks();
    } else if (ended && op.kind >= SEARCH) {
        if (!result.empty()) {
            toast = result;
            if (!partial) return;
        }
        foundKind = op.kind;
        query = op.arg;
        showFound = !foundAll.empty();
        sel[TOOLS] = scroll[TOOLS] = filter[TOOLS] = 0;
        byName[TOOLS] = false;
        bigLimit = BIG_MAX;
        found = foundAll; // garde les cases déjà cochées par le nettoyage
        refilter();
        curTab = -1;
        if (!showFound) {
            sel[TOOLS] = op.kind - SEARCH;
            toast = op.kind == SEARCH ? trf("Aucun nom ne contient {}.", {quoted(query)}) : op.kind == BIG ? tr("Aucun fichier à lister.") : op.kind == JUNK ? tr("Rien à nettoyer.") : op.kind == DUPES ? tr("Aucun doublon.") : tr("Aucun fichier corrompu.");
        }
    } else if (ended) {
        toast = result;
        space(freeB, totalB);
        std::string at = rows.empty() ? "" : rows[sel[FILES]].name;
        if (op.kind == RENAME && result == trf("Renommé en {}.", {quoted(op.arg)})) at = op.arg;
        if (op.kind == MKDIR) at = base(op.paths[0]);
        open(cwd, at);
        std::erase_if(homes, [](auto& t) { bool d; u64 s; return !info(t.path, d, s); });
        sel[HOMEBREW] = std::clamp(sel[HOMEBREW], 0, std::max(0, (int)homes.size() - 1));
        // Les résultats de recherche oublient ce qui vient de disparaître.
        if (op.kind == DELETE || op.kind == MOVE || op.kind == RENAME) {
            size_t before = foundAll.size();
            std::erase_if(foundAll, [&](const Found& f) {
                bool d; u64 s;
                return std::any_of(op.paths.begin(), op.paths.end(), [&](auto& p) { return isInside(f.path, p); }) && !info(f.path, d, s);
            });
            // Au-delà, un fichier non retenu par l'analyse pourrait manquer dans le classement.
            bigLimit -= std::min(bigLimit, before - foundAll.size());
            if (foundKind == DUPES) {
                std::map<int, int> n;
                for (auto& f : foundAll) n[f.group]++;
                std::erase_if(foundAll, [&](const Found& f) { return n[f.group] < 2; });
                for (auto& f : foundAll) f.note = trn(n[f.group], "{} exemplaire", "{} exemplaires");
            }
            if (showFound) {
                refilter();
                if (foundAll.empty()) showFound = false, sel[TOOLS] = foundKind - SEARCH;
            }
            sel[TOOLS] = std::clamp(sel[TOOLS], 0, showFound ? std::max(0, (int)found.size() - 1) : TOOL_COUNT - 1);
        }
    } else updateSizes(sort);
    if (complete && (blocks.empty() || sized || (ended && op.kind <= MKDIR))) updateBlocks();
}

size_t App::markCount() const {
    auto n = [](auto& v) { return (size_t)std::count_if(v.begin(), v.end(), [](auto& x) { return x.mark; }); };
    if (tab == FILES) return marked.size();
    if (tab == GAMES) return showContents ? n(contents) : n(games);
    return tab == HOMEBREW ? n(homes) : showFound ? n(found) : 0;
}

void App::toggle(int i) {
    if (tab == FILES) { if (!marked.erase(rows[i].name)) marked.insert(rows[i].name); return; }
    bool& k = tab == TOOLS ? found[i].mark : tab == HOMEBREW ? homes[i].mark : showContents ? contents[i].mark : games[i].mark;
    k = !k;
}

void App::markAll(bool on) {
    if (tab == TOOLS) for (auto& f : found) f.mark = on;
    else if (tab == HOMEBREW) for (auto& t : homes) t.mark = on && t.name != "StorageNX"; // pas l'application elle-même
    else if (tab == GAMES && showContents) for (auto& c : contents) c.mark = on;
    else if (tab == GAMES) for (auto& g : games) g.mark = on;
    else if (!on) marked.clear();
    else for (auto& r : rows) if (!filter[FILES] || !r.dir) marked.insert(r.name); // filtre actif : jamais les dossiers
}

size_t App::selectable() const {
    if (tab == HOMEBREW) return std::count_if(homes.begin(), homes.end(), [](auto& t) { return t.name != "StorageNX"; });
    if (tab != FILES) return count();
    return filter[FILES] ? std::count_if(rows.begin(), rows.end(), [](auto& r) { return !r.dir; }) : rows.size();
}

std::vector<std::string> App::targets() const {
    std::vector<std::string> v;
    if (tab == FILES) {
        for (auto& n : marked) v.push_back(join(cwd, n));
        if (v.empty() && !rows.empty()) v.push_back(join(cwd, rows[sel[FILES]].name));
    } else if (tab == HOMEBREW && !homes.empty()) {
        for (auto& t : homes) if (t.mark) v.push_back(t.path);
        if (v.empty()) v.push_back(homes[sel[HOMEBREW]].path);
    } else if (tab == TOOLS && showFound && !found.empty()) {
        for (auto& f : found) if (f.mark) v.push_back(f.path);
        if (v.empty()) v.push_back(found[sel[TOOLS]].path);
        // Un élément déjà contenu dans un dossier choisi ne compte qu'une fois.
        std::sort(v.begin(), v.end());
        std::vector<std::string> top;
        std::set<std::string> kept;
        for (auto& p : v) {
            bool inside = false;
            for (std::string q = p; !inside && q != "/";) q = parent(q), inside = kept.count(q);
            if (!inside) top.push_back(p), kept.insert(p);
        }
        v = top;
    }
    return v;
}

uint64_t App::selectedSize(bool& known) {
    known = true;
    if (!count() || !listing()) return 0;
    u64 s = 0, u;
    bool any = markCount();
    auto sum = [&](auto& v) { for (size_t i = 0; i < v.size(); i++) if (any ? v[i].mark : (int)i == sel[tab]) s += v[i].size; return s; };
    if (tab == GAMES) return showContents ? sum(contents) : sum(games);
    if (tab == HOMEBREW) {
        for (size_t i = 0; i < homes.size(); i++) if (any ? homes[i].mark : (int)i == sel[HOMEBREW]) known &= !homes[i].dir || index.get(homes[i].path, u);
        return sum(homes);
    }
    if (tab == TOOLS) {
        for (size_t i = 0; i < found.size(); i++) if (any ? found[i].mark : (int)i == sel[TOOLS]) s += found[i].size;
        return s;
    }
    for (size_t i = 0; i < rows.size(); i++)
        if (any ? marked.count(rows[i].name) > 0 : (int)i == sel[FILES]) s += rows[i].size, known &= rows[i].known;
    return s;
}

void App::ask(Kind k, std::vector<std::string> paths, const std::string& arg) {
    if (paths.empty()) return;
    pending = {k, paths, arg};
    confirmDanger = false;
    std::string warn;
    bool vetted = tab == TOOLS && foundKind == JUNK; // le nettoyage n'a listé que du sans risque
    if (!vetted) for (auto& p : paths) if (warn.empty()) warn = danger(p);
    if (k == DELETE && tab == TOOLS && foundKind == DUPES) {
        std::map<int, std::pair<int, int>> g; // exemplaires, dont supprimés
        std::set<std::string> gone(paths.begin(), paths.end());
        for (auto& f : found) g[f.group].first++, g[f.group].second += gone.count(f.path);
        for (auto& f : found) if (warn.empty() && g[f.group].first == g[f.group].second)
            warn = trf("Il ne restera aucun exemplaire de {}.", {quoted(base(f.path))});
    }
    if (tab == HOMEBREW && warn.empty()) for (auto& t : homes)
        if (t.name == "StorageNX" && std::count(paths.begin(), paths.end(), t.path)) warn = tr("StorageNX, que vous utilisez en ce moment, sera supprimé.");
    if (k == COPY || (k != DELETE && warn.empty())) return submit(k, paths, arg);
    bool known;
    u64 s = selectedSize(known);
    std::string what = paths.size() == 1 ? quoted(base(paths[0])) : trn(paths.size(), "{} élément", "{} éléments");
    confirmTitle = k == DELETE ? trf("Supprimer {} ?", {what}) : k == MOVE ? trf("Déplacer {} ?", {what}) : trf("Renommer {} ?", {what});
    confirmText = known && s ? trf("{} seront libérés. Il n'y a pas de corbeille.", {human(s)}) : tr("Il n'y a pas de corbeille.");
    if (!warn.empty()) confirmText = warn, confirmDanger = true;
    modal = CONFIRM;
}

// Jeux entiers, ou mises à jour et DLC du jeu ouvert : les éléments cochés, sinon celui du curseur.
void App::askUninstall() {
    if (!count()) return;
    pending = {UNINSTALL, {}, ""};
    bool any = markCount(), update = false;
    u64 s = 0;
    if (showContents) {
        for (size_t i = 0; i < contents.size(); i++) if (auto& c = contents[i]; any ? c.mark : (int)i == sel[GAMES])
            pending.what.push_back({game().id, contentName(c) + ", " + game().name, false, c}), update |= c.type != Installed::DLC;
    } else {
        for (size_t i = 0; i < games.size(); i++) if (auto& g = games[i]; any ? g.mark : (int)i == sel[GAMES]) {
            pending.what.push_back({g.id, g.name, true, {}});
            pending.what.back().item.size = g.size + g.internal;
        }
    }
    for (auto& t : pending.what) s += t.item.size;
    size_t n = pending.what.size();
    confirmTitle = trf("Supprimer {} ?", {n == 1 ? quoted(pending.what[0].name) : showContents ? trn(n, "{} élément", "{} éléments") : trn(n, "{} jeu", "{} jeux")});
    confirmText = !showContents ? trf("{} avec les mises à jour et les DLC. Les sauvegardes sont conservées.", {human(s)})
        : update ? tr("Retour à la version d'origine. Des sauvegardes récentes pourraient ne plus s'ouvrir.")
        : n > 1 ? trf("{} en tout. Il faudra réinstaller ces contenus pour les retrouver.", {human(s)})
        : tr("Ce contenu disparaîtra du jeu. Il faudra le réinstaller pour le retrouver.");
    confirmDanger = true;
    modal = CONFIRM;
}

void App::submit(Kind k, std::vector<std::string> paths, const std::string& arg) {
    modal = NONE;
    if (k == MOVE) clip.clear();
    if (k <= MKDIR) { marked.clear(); if (k != MKDIR) if (tab != FILES) markAll(false); }
    if (k == UNINSTALL) markAll(false);
    {
        std::lock_guard l(m);
        prog.reset();
        op = {k, paths, arg};
        if (k == CONTENTS) op.app = game().id;
        if (k == UNINSTALL) op.what = std::move(pending.what);
        hasOp = opBusy = true;
        bg.cancel = true; // l'analyse reprendra où elle en était
    }
    cv.notify_all();
}

void App::closeContents() {
    showContents = false;
    contents.clear();
    sel[GAMES] = gameSel;
    sortTitles(GAMES); // les tailles ont pu changer
    curTab = -1;
}

void App::closeViewer() {
    gfx::release(viewTex);
    viewTex = 0;
    viewLines.clear();
    if (modal == VIEWER) modal = NONE;
}

static const int ROWS = 11, ROWH = 44, VIEWROWS = 20, VIEWH = 27;

void App::input(unsigned b) {
    if (!b) return;
    if (opBusy) { if (b & B) prog.cancel = true; return; }
    if (opEnded) return; // la liste affichée n'est plus à jour : attendre tick()
    toast.clear();
    if (modal == MENU) return menuInput(b);
    if (modal == SORT) {
        auto c = choices();
        int n = c.size();
        if (b & UP) menuSel = (menuSel + n - 1) % n;
        if (b & DOWN) menuSel = (menuSel + 1) % n;
        if (b & (B | MINUS)) modal = NONE;
        else if (b & A) choose(c[menuSel]);
        return;
    }
    if (modal == CONFIRM) {
        if (b & B) modal = NONE;
        else if (b & (confirmDanger ? X : A)) submit(pending.kind, pending.paths, pending.arg);
        return;
    }
    if (modal == VIEWER) {
        int step = b & UP ? -1 : b & DOWN ? 1 : b & (LEFT | ZL) ? -VIEWROWS : b & (RIGHT | ZR) ? VIEWROWS : 0;
        viewScroll = std::clamp(viewScroll + step, 0, std::max(0, (int)viewLines.size() - VIEWROWS));
        if (b & (A | B)) closeViewer();
        return;
    }
    if (b & PLUS) { quit = true; return; }
    if (b & L) tab = Tab((tab + 3) % 4);
    if (b & R) tab = Tab((tab + 1) % 4);
    if (b & (L | R)) return;

    int n = count(), &s = sel[tab];
    if (n) {
        if (b & UP) s = (s + n - 1) % n;
        if (b & DOWN) s = (s + 1) % n;
        if (b & (LEFT | ZL)) s = std::max(0, s - ROWS);
        if (b & (RIGHT | ZR)) s = std::min(n - 1, s + ROWS);
    }
    if ((b & MINUS) && !choices().empty()) { modal = SORT; menuSel = 0; return; }
    if (tab == TOOLS) toolInput(b);
    else if (tab != FILES) {
        if (tab == GAMES && showContents && (b & B)) closeContents();
        else if (!n) return;
        else if (b & A) tab == HOMEBREW ? reveal(homes[s].path) : showContents ? askUninstall() : submit(CONTENTS, {}, "");
        else if (b & X) modal = MENU, menuSel = 0;
        else if (b & Y) toggle(s), s = std::min(n - 1, s + 1);
    }
    else if (tab == FILES) {
        if ((b & A) && n) {
            if (rows[s].dir) open(join(cwd, rows[s].name));
            else submit(VIEW, {join(cwd, rows[s].name)}, "");
        } else if ((b & B) && cwd != "/") open(parent(cwd), base(cwd));
        else if (b & X) modal = MENU, menuSel = 0;
        else if ((b & Y) && n) {
            toggle(s);
            s = std::min(n - 1, s + 1);
        }
    }
}

void App::toolInput(unsigned b) {
    int& s = sel[TOOLS];
    if (showFound) {
        if ((b & A) && !found.empty()) reveal(found[s].path);
        else if (b & B) s = foundKind - SEARCH, showFound = false, curTab = -1;
        else if (found.empty()) return;
        else if (b & X) modal = MENU, menuSel = 0;
        else if (b & Y) toggle(s), s = std::min<int>(found.size() - 1, s + 1);
        return;
    }
    if (!(b & A)) return;
    if (s == 0) {
        std::string q;
        if (!askText(tr("Nom ou partie du nom à chercher"), query, q)) return;
        if (q.empty()) return;
        submit(SEARCH, {}, q);
    } else submit(Kind(SEARCH + s), {}, "");
}

std::vector<App::Choice> App::choices() const {
    std::vector<Choice> v;
    if (tab == TOOLS && (!showFound || foundKind == JUNK)) return v;
    if (tab == GAMES && showContents) return v;
    if (tab != TOOLS || foundKind != DUPES) // les doublons restent groupés
        v = {{tr("Taille, du plus gros au plus petit"), false, 0, !byName[tab]}, {tr("Nom, de A à Z"), false, 1, byName[tab]}};
    const char* F[FAMILIES] = {tr("Tous les fichiers"), tr("Images"), tr("Vidéos et musique"), tr("Archives"), tr("Jeux et homebrews"), tr("Textes")};
    if (tab == FILES || tab == TOOLS) for (int i = 0; i < FAMILIES; i++) v.push_back({F[i], true, i, filter[tab] == i});
    return v;
}
void App::choose(const Choice& c) {
    if (c.filter) filter[tab] = c.value; else byName[tab] = c.value;
    if (tab == FILES) open(cwd, c.filter && !rows.empty() ? rows[sel[FILES]].name : selected());
    else if (tab == TOOLS) sel[TOOLS] = 0, refilter();
    else sortTitles(tab);
    curTab = -1;
}

void App::reveal(const std::string& path) {
    tab = FILES;
    if (filter[FILES] && family(path) != filter[FILES]) filter[FILES] = 0; // sinon l'élément serait caché
    open(parent(path), base(path));
}

std::vector<App::Item> App::menu() const {
    if (tab == TOOLS) {
        std::vector<Item> v{{tr("Voir dans les fichiers"), DO_OPEN}, {tr("Copier"), DO_COPY}, {tr("Déplacer"), DO_CUT}};
        if (foundKind == DUPES) v.push_back({tr("Garder un seul exemplaire"), DO_KEEP1});
        v.push_back({tr("Supprimer"), DO_DELETE});
        v.push_back({markCount() == selectable() ? tr("Tout désélectionner") : tr("Tout sélectionner"), DO_ALL});
        return v;
    }
    if (tab != FILES) return {{tr("Supprimer"), DO_DELETE}, {markCount() && markCount() >= selectable() ? tr("Tout désélectionner") : tr("Tout sélectionner"), DO_ALL}};
    bool any = !rows.empty();
    return {{tr("Copier"), DO_COPY, any}, {tr("Déplacer"), DO_CUT, any},
            {clip.empty() ? tr("Coller ici") : trf("Coller ici ({})", {std::to_string(clip.size())}), DO_PASTE, !clip.empty()},
            {tr("Renommer"), DO_RENAME, any && marked.size() < 2}, {tr("Nouveau dossier"), DO_MKDIR}, {tr("Supprimer"), DO_DELETE, any},
            {tr("Actualiser les tailles"), DO_REFRESH, index.complete},
            {selectable() && markCount() >= selectable() ? tr("Tout désélectionner") : filter[FILES] ? tr("Sélectionner tous les fichiers") : tr("Tout sélectionner"), DO_ALL, selectable() > 0}};
}
std::vector<std::string> App::menuLabels() const {
    std::vector<std::string> v;
    if (modal == MENU) for (auto& i : menu()) v.push_back(i.label);
    if (modal == SORT) for (auto& c : choices()) v.push_back(c.label);
    return v;
}

void App::menuInput(unsigned b) {
    auto items = menu();
    int n = items.size();
    if (b & UP) menuSel = (menuSel + n - 1) % n;
    if (b & DOWN) menuSel = (menuSel + 1) % n;
    if (b & (B | X)) modal = NONE;
    if (!(b & A) || !items[menuSel].on) return;
    modal = NONE;
    std::string name;
    switch (items[menuSel].act) {
    case DO_OPEN: return reveal(found[sel[TOOLS]].path);
    case DO_COPY: case DO_CUT:
        clip = targets();
        clipCut = items[menuSel].act == DO_CUT;
        marked.clear();
        toast = clipCut
            ? trn(clip.size(), "{} élément à déplacer. Allez dans le dossier voulu, puis X et Coller ici.", "{} éléments à déplacer. Allez dans le dossier voulu, puis X et Coller ici.")
            : trn(clip.size(), "{} élément à copier. Allez dans le dossier voulu, puis X et Coller ici.", "{} éléments à copier. Allez dans le dossier voulu, puis X et Coller ici.");
        return;
    case DO_PASTE: return ask(clipCut ? MOVE : COPY, clip, cwd);
    case DO_RENAME: {
        std::string path = targets()[0];
        if (!askText(tr("Nouveau nom"), base(path), name) || name == base(path)) return;
        toast = badName(name);
        if (toast.empty()) ask(RENAME, {path}, name);
        return;
    }
    case DO_MKDIR:
        if (!askText(tr("Nom du dossier"), "", name)) return;
        toast = badName(name);
        if (toast.empty()) submit(MKDIR, {join(cwd, name)}, "");
        return;
    case DO_KEEP1: { // garde le chemin le plus court de chaque groupe
        std::map<int, size_t> keep;
        for (size_t i = 0; i < found.size(); i++) {
            auto it = keep.find(found[i].group);
            if (it == keep.end()) keep[found[i].group] = i;
            else if (found[i].path.size() < found[it->second].path.size()) it->second = i;
        }
        for (size_t i = 0; i < found.size(); i++) found[i].mark = keep[found[i].group] != i;
        toast = tr("Vérifiez la sélection, puis X et Supprimer.");
        return;
    }
    case DO_DELETE: return tab == GAMES ? askUninstall() : ask(DELETE, targets(), "");
    case DO_REFRESH: {
        std::lock_guard l(m);
        refreshing = rescan = bgBusy = true;
        cv.notify_all();
        return;
    }
    case DO_ALL: markAll(!markCount() || markCount() < selectable());
    }
}

// ---------------------------------------------------------------- tactile

void App::touch(bool down, int x, int y) {
    bool scrolls = modal == VIEWER || (modal == NONE && listing());
    if (down && !touching) {
        touching = true;
        dragging = false;
        startX = x, startY = y;
        startScroll = modal == VIEWER ? viewScroll : scroll[tab];
    } else if (down) {
        if (std::abs(y - startY) > 14 || std::abs(x - startX) > 14) dragging = true;
        if (dragging && scrolls && !opBusy) {
            int d = (startY - y) / (modal == VIEWER ? VIEWH : ROWH);
            if (modal == VIEWER) viewScroll = std::clamp(startScroll + d, 0, std::max(0, (int)viewLines.size() - VIEWROWS));
            else if (int n = count()) {
                scroll[tab] = std::clamp(startScroll + d, 0, std::max(0, n - ROWS));
                sel[tab] = std::clamp(sel[tab], scroll[tab], std::min(n, scroll[tab] + ROWS) - 1);
            }
        }
    } else if (touching) {
        touching = false;
        if (!dragging) tap(lastX, lastY);
    }
    lastX = x, lastY = y;
}

void App::tap(int x, int y) {
    for (size_t i = zones.size(); i-- > 0;) {
        Zone z = zones[i];
        if (x < z.x || y < z.y || x >= z.x + z.w || y >= z.y + z.h) continue;
        if (opBusy && z.kind != Z_BTN) return;
        if (z.kind == Z_BTN) return input(z.v);
        if (opEnded) return;
        toast.clear();
        if (z.kind == Z_TAB) tab = Tab(z.v);
        else if (z.kind == Z_CRUMB) open(crumbs[z.v]);
        else if (z.kind == Z_MENU) menuSel = z.v, input(A);
        else if (z.v < count()) {
            bool again = sel[tab] == z.v;
            sel[tab] = z.v;
            if (z.kind == Z_MARK) toggle(z.v);
            else if (again || !listing()) input(A); // premier toucher : choisir, second : ouvrir
        }
        return;
    }
}

// ---------------------------------------------------------------- dessin

// Noir, cartes bordées, titres condensés ; le cyan désigne toujours la sélection.
static const Color BG{11, 11, 13}, CARD{23, 23, 28}, EDGE{42, 42, 50}, RAISED{34, 34, 41}, FILL{12, 68, 80}, BLOCK{20, 122, 140},
    TEXT{242, 242, 242}, MUTED{164, 164, 171}, OFF{112, 112, 120}, CYAN{0, 224, 255}, DANGER{255, 107, 107}, DARKRED{74, 18, 22}, SHADE{0, 0, 0, 185};
static const int SX = 45, SW = 240, LX = 316, LY = 124, LW = 919, LINE = 646, FY = 665;

static void right(const std::string& s, int x, int y, int size, Color c) { gfx::text(s, x - gfx::textW(s, size), y, size, c); }
static void card(int x, int y, int w, int h, int r, Color edge = EDGE, int t = 1) {
    gfx::round(x, y, w, h, r, CARD);
    gfx::round(x, y, w, h, r, edge, t);
}

// Bouton de manette, aussi touchable ; renvoie l'abscisse suivante.
static int buttonW(const std::string& label) { return 30 + (label.empty() ? 0 : 9 + gfx::textW(label, 20)) + 26; }
int App::button(const std::string& key, unsigned btn, const std::string& label, int x, int y) {
    int tw = gfx::textW(key, 17), end = x + buttonW(label);
    gfx::round(x, y, 30, 30, 15, label == tr("Supprimer") ? DANGER : btn == A ? CYAN : TEXT);
    gfx::text(key, x + (31 - tw) / 2, y + 4, 17, BG);
    if (!label.empty()) gfx::text(label, x + 39, y + 1, 20, TEXT);
    zones.push_back({x - 8, y - 12, end - x - 10, 54, Z_BTN, (int)btn});
    return end;
}

static void folder(int x, int y, Color c) {
    gfx::round(x, y, 13, 10, 3, c);
    gfx::round(x, y + 4, 28, 19, 3, c);
}
// Étiquette de type : l'extension, colorée par famille.
static void typeTag(const std::string& name, int x, int y) {
    auto dot = name.rfind('.');
    std::string e = dot == std::string::npos || dot == 0 ? "" : name.substr(dot + 1);
    for (auto& c : e) c = toupper(c);
    static const Color C[FAMILIES] = {OFF, {201, 160, 255}, {255, 160, 122}, {255, 209, 102}, {124, 226, 150}, {216, 216, 222}};
    Color c = C[family(name)];
    bool ok = !e.empty() && e.size() <= 4 && gfx::textW(e, 13) <= 36;
    for (unsigned char ch : e) ok &= ch < 0x80;
    gfx::round(x, y, 40, 24, 5, c);
    if (ok) gfx::text(e, x + (41 - gfx::textW(e, 13)) / 2, y + 4, 13, BG);
}
static void checkbox(int x, int y, bool on) {
    if (!on) return gfx::round(x, y, 24, 24, 6, OFF, 2);
    gfx::round(x, y, 24, 24, 6, CYAN);
    gfx::text("✓", x + (25 - gfx::textW("✓", 18)) / 2, y, 18, BG);
}
// Silhouette de carte SD, coin coupé et contacts.
static void sdShape(int x, int y, int w, int h, int cut, Color c, Color pins) {
    int r = std::max(3, cut / 3);
    gfx::round(x, y, w - cut + r, h, r, c);
    for (int i = 0; i < cut; i++) {
        gfx::rect(x + r, y + i, w - cut + i - r, 1, c);
        gfx::rect(x + w - cut + i, y + i, 1, 1, {c.r, c.g, c.b, 128});
    }
    gfx::rect(x + r, y + cut, w - r, r * 2, c);
    gfx::round(x, y + cut, w, h - cut, r, c);
    int pw = std::max(3, w / 12), gap = std::max(5, w / 7);
    for (int i = 0; i < 4; i++) gfx::round(x + w / 10 + i * gap, y + h / 14, pw, h / 7, pw / 3, pins);
}

void App::draw() {
    zones.clear();
    animating = false;
    gfx::rect(0, 0, 1280, 720, BG);
    gfx::rect(SX, LINE, 1280 - 2 * SX, 2, TEXT);
    if (modal == VIEWER) drawViewer();
    else {
        gfx::title("Storage", SX, 24, 54, TEXT);
        Pixels p;
        if (!logoTex && decodeImage(LOGO, sizeof LOGO, 92, 80, p)) logoTex = gfx::upload(p);
        if (logoTex) gfx::image(logoTex, SX + gfx::titleW("Storage", 54) + 14, 38, 46, 40);
        gfx::title("NX", SX, 78, 54, CYAN);
        const char* names[] = {tr("Fichiers"), tr("Jeux"), tr("Homebrews"), tr("Outils")};
        for (int i = 0; i < 4; i++) {
            int y = 156 + i * 48;
            if (i == tab) gfx::round(SX, y, SW, 44, 10, CYAN);
            gfx::text(names[i], SX + 16, y + 8, 20, i == tab ? BG : MUTED);
            zones.push_back({SX, y - 2, SW, 48, Z_TAB, i});
        }
        bool low = totalB && freeB < totalB / 20;
        std::string s = trf("{} libres sur {}", {human(freeB), human(totalB)});
        int w = gfx::textW(s, 18) + 50, x = LX + LW - w;
        gfx::round(x, 30, w, 38, 10, low ? DARKRED : CARD);
        gfx::round(x, 30, w, 38, 10, low ? DANGER : EDGE, 2);
        gfx::round(x + 16, 44, 10, 10, 5, low ? DANGER : CYAN);
        gfx::text(s, x + 36, 37, 18, TEXT);
        gfx::title(names[tab], LX, 20, 50, TEXT);
        drawCard();
        listing() ? drawList() : drawTools();
        drawFooter();
    }
    if (opBusy) drawProgress();
    else if (modal == SORT) drawSort();
    else if (modal == MENU || modal == CONFIRM) drawModal();
}

// Détail de la sélection, et la carte SD remplie par les éléments de sa racine ; en cyan, la part de la sélection.
void App::drawCard() {
    const int x = SX, y = 362, w = SW, h = 268;
    card(x, y, w, h, 16);
    bool known, has = count() && listing(), many = markCount() > 1;
    u64 s = selectedSize(known), used = totalB - freeB;
    std::string top; // élément de la racine qui contient la sélection
    if (has) {
        std::string p = tab == GAMES ? "/Nintendo" : tab == HOMEBREW ? homes[sel[HOMEBREW]].path : tab == TOOLS ? found[sel[TOOLS]].path : join(cwd, rows[sel[FILES]].name);
        top = p.substr(1, p.find('/', 1) - 1);
        std::string name = many ? trn(markCount(), "{} élément", "{} éléments") : tab == TOOLS ? base(found[sel[TOOLS]].path) : selected();
        gfx::text(fit(name, 18, w - 32), x + 16, y + 12, 18, TEXT);
    } else gfx::text(tr("Carte SD"), x + 16, y + 12, 18, TEXT);

    const int cx = x + 16, cy = y + 46, cw = 84, ch = 112;
    sdShape(cx, cy, cw, ch, 18, RAISED, OFF);
    const int wx = cx + 6, wy = cy + 30, ww = cw - 12, wh = ch - 36;
    gfx::round(wx, wy, ww, wh, 5, BG);
    if (totalB) {
        int bottom = wy + wh - 3;
        double px = (double)(wh - 6) / totalB;
        u64 left = used;
        auto block = [&](u64 size, bool here) {
            int bh = size * px;
            if (bh < 3 && here) bh = 3;
            if (bh < 3 || bottom - bh < wy + 3) return;
            left -= std::min(left, size);
            bottom -= bh;
            int in = bh > 5 ? bh - 2 : bh; // 2 px entre les blocs
            int sh = here && s ? std::clamp<int>(s * px, 3, in) : 0;
            gfx::round(wx + 3, bottom, ww - 6, in, std::min(3, in / 2), here ? BLOCK : FILL);
            if (sh) gfx::round(wx + 3, bottom + in - sh, ww - 6, sh, std::min(3, sh / 2), CYAN);
        };
        if (many && s) block(s, true);
        else for (auto& b : blocks) block(b.second, has && sameName(b.first, top));
        if (left) block(left, false);
    }
    // Une part hors de la carte : le pourcentage serait faux.
    bool off = false;
    if (has && tab == GAMES && showContents) for (size_t i = 0; i < contents.size(); i++) off |= !contents[i].sd && (many ? contents[i].mark : (int)i == sel[GAMES]);
    const int tx = cx + cw + 14, tw = x + w - 14 - tx;
    if (has && !known) gfx::text(tr("Calcul…"), tx, cy + 34, 20, MUTED);
    else {
        // Valeur et unité sur deux lignes : tout tient, de « 812 o » à « 1023 Mo ».
        std::string v = human(has ? s : used);
        auto sp = v.rfind(' ');
        int size = 52;
        while (size > 30 && gfx::titleW(v.substr(0, sp), size) > tw) size -= 2;
        gfx::title(v.substr(0, sp), tx, cy - 2 + (52 - size) / 2, size, has ? CYAN : TEXT);
        gfx::text(v.substr(sp + 1), tx, cy + 53, 22, has ? CYAN : TEXT); // pas en capitales : « O » se lirait zéro
        gfx::text(off ? (many ? "" : tr("sur la console")) : has ? percent(s, totalB) : tr("utilisés"), tx, cy + 88, 17, MUTED);
    }
    if (has && tab == GAMES) {
        Title g = {};
        if (many && !showContents) { for (auto& t : games) if (t.mark) g.app += t.app, g.patch += t.patch, g.dlc += t.dlc, g.internal += t.internal; }
        else g.app = game().app, g.patch = game().patch, g.dlc = game().dlc, g.internal = game().internal;
        std::pair<const char*, u64> d[] = {{tr("Jeu"), g.app}, {tr("Mises à jour"), g.patch}, {"DLC", g.dlc}, {tr("Sur la console"), g.internal}};
        int i = 0;
        for (auto& [k, v] : d) if (v) {
            gfx::text(k, x + 16, y + 168 + i * 23, 16, MUTED);
            right(human(v), x + w - 16, y + 168 + i++ * 23, 16, TEXT);
        }
    } else {
        std::string k = tab == HOMEBREW ? tr("Homebrew") : many ? tr("Sélection") : (tab == FILES ? has && rows[sel[FILES]].dir : has && found[sel[TOOLS]].dir) ? tr("Dossier") : tr("Fichier");
        std::pair<std::string, std::string> d[] = {{has ? tr("Type") : tr("Libre"), has ? k : human(freeB)}, {tr("Carte utilisée"), percent(used, totalB)}};
        gfx::rect(x + 16, y + 176, w - 32, 1, EDGE);
        for (int i = 0; i < 2; i++) {
            gfx::text(d[i].first, x + 16, y + 188 + i * 28, 16, MUTED);
            right(d[i].second, x + w - 16, y + 188 + i * 28, 16, TEXT);
        }
    }
}

void App::drawHead(const std::string& title, const std::string& info) {
    bool filtered = (tab == FILES || (tab == TOOLS && showFound)) && filter[tab];
    right(info, LX + LW, 85, 17, filtered ? CYAN : MUTED);
    int max = LX + LW - gfx::textW(info, 17) - 30;
    crumbs.clear();
    if (tab != FILES) { gfx::text(fit(title, 19, max - LX), LX, 83, 19, MUTED); return; }
    // Fil d'Ariane : chaque dossier se touche. Trop long : on masque le début.
    for (std::string p = cwd;; p = parent(p)) { crumbs.insert(crumbs.begin(), p); if (p == "/") break; }
    auto label = [&](size_t i) { return i ? fit(base(crumbs[i]), 19, 260) : std::string(tr("Carte SD")); };
    size_t first = 0;
    for (int w = 1 << 20; w > max - LX && first + 1 < crumbs.size();) {
        w = first ? 36 : 0;
        for (size_t i = first; i < crumbs.size(); i++) w += gfx::textW(label(i), 19) + 28;
        if (w > max - LX) first++;
    }
    int x = LX;
    if (first) gfx::text("…", x, 83, 19, MUTED), x += 36;
    for (size_t i = first; i < crumbs.size(); i++) {
        std::string s = label(i);
        int w = gfx::textW(s, 19);
        gfx::text(s, x, 83, 19, i + 1 == crumbs.size() ? TEXT : MUTED);
        zones.push_back({x - 8, 70, w + 20, 48, Z_CRUMB, (int)i});
        x += w + 9;
        if (i + 1 < crumbs.size()) gfx::text("›", x, 82, 19, CYAN);
        x += 19;
    }
}

void App::drawList() {
    int n = count(), s = sel[tab], &sc = scroll[tab];
    bool gd;
    { std::lock_guard l(m); gd = gamesDone; }
    std::string title, info;
    bool inGame = tab == GAMES && showContents;
    if (tab == GAMES) title = trn(n, "{} jeu", "{} jeux");
    if (tab == HOMEBREW) title = trn(n, "{} homebrew", "{} homebrews");
    if (tab == GAMES || tab == HOMEBREW) title = byName[tab] ? trf("{}, de A à Z", {title}) : trf("{}, du plus gros au plus petit", {title});
    if (inGame) title = game().name;
    if (tab == TOOLS) {
        u64 waste = 0;
        std::map<int, int> seen;
        for (auto& f : found) if (foundKind != DUPES || seen[f.group]++) waste += f.size;
        title = foundKind == SEARCH ? trf("{} pour {}", {trn(n, "{} résultat", "{} résultats"), quoted(query)}) : foundKind == BIG ? (n > 1 ? trf("Les {} plus gros fichiers, hors jeux installés et emuMMC", {std::to_string(n)}) : tr("Le plus gros fichier")) : foundKind == JUNK ? trn(n, "{} élément à nettoyer", "{} éléments à nettoyer") : foundKind == DUPES ? tr("Fichiers identiques") : trn(n, "{} fichier corrompu", "{} fichiers corrompus");
        if (foundKind != SEARCH && foundKind != CORRUPT && waste) info = foundKind == BIG ? trf("{} en tout", {human(waste)}) : trf("{} à récupérer", {human(waste)});
    }
    if (tab == GAMES && !gd) title = tr("Lecture des jeux…");
    else if (bgBusy && !index.complete && tab != GAMES) info = trn(bg.files, "Calcul des tailles : {} fichier", "Calcul des tailles : {} fichiers");
    else if (tab == FILES) info = byName[FILES] ? tr("Trié par nom") : tr("Trié par taille");
    if ((tab == FILES || tab == TOOLS) && filter[tab]) for (auto& c : choices()) if (c.filter && c.on) info = tab == TOOLS ? c.label + (info.empty() ? "" : ", " + info) : byName[FILES] ? trf("{}, par nom", {c.label}) : trf("{}, par taille", {c.label});
    drawHead(n || !gd ? title : "", info);

    if (!n) {
        std::string e = tab == FILES ? (hidden ? tr("Aucun fichier de ce type dans ce dossier.") : readable ? tr("Ce dossier est vide.") : tr("Ce dossier ne peut pas être lu."))
            : tab == TOOLS ? tr("Aucun fichier de ce type dans les résultats.")
            : tab == HOMEBREW ? tr("Aucun homebrew dans le dossier switch.") : !gd ? "" : gamesError.empty() ? tr("Aucun jeu installé.") : gamesError;
        if (e.empty()) return;
        card(LX, LY, LW, 84, 16);
        gfx::text(e, LX + 24, LY + 28, 20, MUTED);
        return;
    }
    sc = std::clamp(sc, std::max(0, s - ROWS + 1), s);
    sc = std::min(sc, std::max(0, n - ROWS));
    u64 total = 0;
    for (int i = 0; i < n; i++) total += tab == FILES ? rows[i].size : inGame ? contents[i].size : tab == GAMES ? games[i].size : tab == HOMEBREW ? homes[i].size : found[i].size;
    bool marks = tab == TOOLS || markCount();
    for (int i = sc; i < std::min(n, sc + ROWS); i++) {
        const Installed* c = inGame ? &contents[i] : nullptr;
        const Title* t = c ? nullptr : tab == GAMES ? &games[i] : tab == HOMEBREW ? &homes[i] : nullptr;
        const Found* f = tab == TOOLS ? &found[i] : nullptr;
        std::string name = c ? contentName(*c) : t ? t->name : f ? base(f->path) : rows[i].name;
        std::string path = c ? "" : t ? t->path : f ? f->path : join(cwd, name);
        u64 size = c ? c->size : t ? t->size : f ? f->size : rows[i].size, u;
        bool isDir = f ? f->dir : !t && !c && rows[i].dir;
        if (f && isDir) index.get(path, size);
        bool known = c ? true : t ? (tab == GAMES || !t->dir || index.get(path, u)) : f ? !isDir || foundKind == JUNK || index.get(path, u) : rows[i].known;
        bool mark = f ? f->mark : c ? c->mark : t ? t->mark : tab == FILES && marked.count(name);
        bool cutting = clipCut && std::find(clip.begin(), clip.end(), path) != clip.end();
        const int y = LY + (i - sc) * ROWH, h = ROWH - 4;
        int tx = LX + 12;
        gfx::round(LX, y, LW, h, 10, CARD);
        int bw = total && (!f || foundKind == BIG) ? (double)size / total * LW : 0; // la ligne est sa propre jauge
        if (bw >= 20) gfx::round(LX, y, bw, h, 10, FILL);
        else if (bw > 1) gfx::rect(LX, y + 10, bw / 2 + 1, h - 20, BLOCK);
        gfx::round(LX, y, LW, h, 10, EDGE, 1);
        zones.push_back({LX, y - 2, LW, ROWH, Z_ROW, i});
        if (f && f->group && f->group % 2) gfx::round(LX, y + 8, 5, h - 16, 2, CYAN); // un groupe sur deux
        if (marks) { checkbox(tx, y + 8, mark); tx += 36; }
        if (c || t) zones.push_back({LX, y - 2, tx + (c || tab == GAMES ? 44 : 0) - LX, ROWH, Z_MARK, i}); // case et icône
        if (c) {
            typeTag(c->type == Installed::DLC ? "x.DLC" : std::string("x.") + tr("MAJ"), tx, y + 8);
            tx += 52;
        } else if (!t) {
            if (isDir) folder(tx + 6, y + 8, cutting ? OFF : TEXT); else typeTag(name, tx, y + 8);
            zones.push_back({LX, y - 2, tx + 44 - LX, ROWH, Z_MARK, i});
            tx += 52;
        } else if (tab == GAMES) {
            if (t->tex) gfx::image(t->tex, tx, y + 3, 34, 34); else gfx::round(tx, y + 3, 34, 34, 6, RAISED);
            tx += 48;
        }
        Color col = cutting ? OFF : TEXT;
        std::string sz = !known ? "…" : t && !size && t->internal ? tr("sur la console") : human(size);
        int edge = LX + LW - 16;
        right(sz, edge, y + 7, 19, col);
        int room = edge - 24 - gfx::textW(sz, 19) - tx;
        std::string shown = fit(name, 19, f ? room * 3 / 5 : room);
        gfx::text(shown, tx, y + 7, 19, col);
        if (c) gfx::text(c->sd ? tr("Carte SD") : tr("Mémoire de la console"), tx + gfx::textW(shown, 19) + 16, y + 10, 15, MUTED);
        if (f) {
            int nx = gfx::textW(shown, 19) + 16;
            std::string where = f->note.empty() || foundKind == DUPES ? parent(f->path) : trf("{} dans {}", {f->note, parent(f->path)});
            gfx::text(fit(where, 15, room - nx), tx + nx, y + 10, 15, MUTED);
        }
    }
    // Le curseur glisse vers la ligne choisie ; il se place d'un coup quand on change de page.
    float to = LY + (s - sc) * ROWH;
    if (curTab != tab || curY < 0) curY = to;
    curTab = tab;
    curY += (to - curY) * 0.45f;
    if (std::abs(to - curY) < 1) curY = to; else animating = true;
    gfx::round(LX - 2, (int)curY - 2, LW + 4, ROWH, 12, CYAN, 3);
    if (n > ROWS) {
        int H = ROWS * ROWH - 4, bh = std::max(30, H * ROWS / n);
        gfx::round(LX + LW + 12, LY, 6, H, 3, CARD);
        gfx::round(LX + LW + 12, LY + (H - bh) * sc / (n - ROWS), 6, bh, 3, MUTED);
    }
}

void App::drawTools() {
    const char* T[][2] = {{tr("Rechercher"), tr("Trouver un fichier ou un dossier par son nom, sur toute la carte.")},
                                 {tr("Plus gros fichiers"), tr("Les 100 fichiers les plus lourds, quel que soit leur dossier.")},
                                 {tr("Nettoyer"), tr("Fichiers cachés de Mac et Windows, dossiers vides, rapports de crash.")},
                                 {tr("Trouver les doublons"), tr("Fichiers au contenu identique, à partir de 1 Mo. Peut durer plusieurs minutes.")},
                                 {tr("Fichiers corrompus"), tr("Lit chaque fichier pour trouver ceux qui sont abîmés. Peut durer longtemps.")}};
    drawHead(tr("Retrouver un fichier ou gagner de la place"), "");
    for (int i = 0; i < TOOL_COUNT; i++) {
        int y = LY + i * 97;
        bool on = i == sel[TOOLS];
        card(LX, y, LW, 86, 16, on ? CYAN : EDGE, on ? 3 : 1);
        // Loupe, barres, balai (trois traits), deux feuilles, feuille marquée d'un « ! ».
        int ix = LX + 30, iy = y + 21;
        if (i == 0) { gfx::round(ix, iy, 32, 32, 16, CYAN, 5); for (int k = 0; k < 14; k++) gfx::round(ix + 26 + k, iy + 26 + k, 6, 6, 3, CYAN); }
        if (i == 1) for (int k = 0; k < 3; k++) gfx::round(ix + k * 15, iy + k * 13, 11, 44 - k * 13, 3, k ? BLOCK : CYAN);
        if (i == 2) for (int k = 0; k < 3; k++) gfx::round(ix, iy + 4 + k * 14, 44 - k * 12, 7, 3, CYAN);
        if (i == 3) { gfx::round(ix, iy, 28, 34, 5, BLOCK); gfx::round(ix + 12, iy + 10, 28, 34, 5, CYAN); }
        if (i == 4) { gfx::round(ix + 4, iy, 34, 44, 5, CYAN); gfx::round(ix + 18, iy + 9, 6, 16, 3, BG); gfx::round(ix + 18, iy + 30, 6, 6, 3, BG); }
        gfx::text(T[i][0], LX + 100, y + 12, 23, TEXT);
        gfx::text(T[i][1], LX + 100, y + 46, 17, MUTED);
        int bw = gfx::textW(tr("Lancer"), 17) + 32;
        gfx::round(LX + LW - 24 - bw, y + 24, bw, 38, 10, on ? CYAN : RAISED);
        gfx::text(tr("Lancer"), LX + LW - 8 - bw, y + 32, 17, on ? BG : TEXT);
        zones.push_back({LX, y, LW, 86, Z_ROW, i});
    }
}

void App::drawFooter() {
    if (!toast.empty()) {
        std::string s = fit(toast, 17, LW - 60);
        int w = gfx::textW(s, 17) + 48;
        gfx::round(LX, 606, w, 34, 10, RAISED);
        gfx::round(LX, 606, w, 34, 10, CYAN, 1);
        gfx::round(LX + 14, 618, 10, 10, 5, CYAN);
        gfx::text(s, LX + 34, 611, 17, TEXT);
    }
    int x = SX, y = FY;
    if (tab == FILES) {
        x = button("A", A, tr("Ouvrir"), x, y);
        x = button("B", B, tr("Retour"), x, y);
        x = button("X", X, clip.empty() ? tr("Actions") : tr("Actions, coller"), x, y);
        x = button("Y", Y, tr("Sélectionner"), x, y);
        x = button("-", MINUS, tr("Trier, filtrer"), x, y);
    } else if (tab == HOMEBREW) {
        x = button("A", A, tr("Voir dans les fichiers"), x, y);
        x = button("X", X, tr("Actions"), x, y);
        x = button("Y", Y, tr("Sélectionner"), x, y);
        button("-", MINUS, tr("Trier"), x, y);
    } else if (tab == GAMES) {
        x = button("A", A, showContents ? tr("Supprimer") : tr("Mises à jour et DLC"), x, y);
        if (showContents) x = button("B", B, tr("Retour"), x, y);
        x = button("X", X, tr("Actions"), x, y);
        x = button("Y", Y, tr("Sélectionner"), x, y);
        if (!showContents) button("-", MINUS, tr("Trier"), x, y);
    }
    else if (!showFound) button("A", A, tr("Lancer"), x, y);
    else {
        x = button("A", A, tr("Voir dans les fichiers"), x, y);
        x = button("B", B, tr("Retour"), x, y);
        x = button("X", X, tr("Actions"), x, y);
        x = button("Y", Y, tr("Sélectionner"), x, y);
        if (!choices().empty()) button("-", MINUS, foundKind == DUPES ? tr("Filtrer") : tr("Trier, filtrer"), x, y);
    }
    x = 1280 - SX + 26 - buttonW(tr("Quitter"));
    button("+", PLUS, tr("Quitter"), x, y);
    x -= buttonW(tr("Menu")) + 34;
    button("L", L, "", x, y);
    button("R", R, tr("Menu"), x + 34, y);
}

void App::drawSort() {
    zones.clear();
    gfx::rect(0, 0, 1280, 720, SHADE);
    auto c = choices();
    int heads = 1 + (c.front().filter != c.back().filter);
    const int w = 480, x = (1280 - w) / 2, h = 84 + heads * 40 + c.size() * 44, y = (720 - h) / 2;
    zones.push_back({0, 0, 1280, 720, Z_BTN, B}); // toucher à côté ferme
    zones.push_back({x, y, w, h, Z_BTN, 0});
    card(x, y, w, h, 20, EDGE, 2);
    int ry = y + 14;
    for (int i = 0; i < (int)c.size(); i++) {
        if (!i || c[i].filter != c[i - 1].filter) {
            gfx::text(c[i].filter ? tr("Afficher") : tr("Trier par"), x + 28, ry + 8, 17, MUTED);
            ry += 40;
        }
        bool at = i == menuSel;
        if (at) gfx::round(x + 12, ry, w - 24, 42, 10, CYAN);
        gfx::round(x + 28, ry + 11, 20, 20, 10, at ? BG : c[i].on ? CYAN : OFF, 2);
        if (c[i].on) gfx::round(x + 33, ry + 16, 10, 10, 5, at ? BG : CYAN);
        gfx::text(c[i].label, x + 62, ry + 8, 19, at ? BG : TEXT);
        zones.push_back({x, ry - 1, w, 44, Z_MENU, i});
        ry += 44;
    }
    int bx = button("A", A, tr("Choisir"), x + 28, ry + 18);
    button("B", B, tr("Fermer"), bx, ry + 18);
}

void App::drawModal() {
    zones.clear();
    gfx::rect(0, 0, 1280, 720, SHADE);
    if (modal == MENU) {
        auto items = menu();
        const int w = 420, x = (1280 - w) / 2, h = 78 + items.size() * 50, y = (720 - h) / 2;
        zones.push_back({0, 0, 1280, 720, Z_BTN, B}); // toucher à côté ferme
        zones.push_back({x, y, w, h, Z_BTN, 0});
        card(x, y, w, h, 20, EDGE, 2);
        std::string t = markCount() ? trn(markCount(), "{} élément", "{} éléments") : tab == TOOLS ? base(selected()) : tab == FILES && rows.empty() ? tr("Dossier vide") : selected();
        gfx::text(fit(t, 18, w - 56), x + 28, y + 20, 18, MUTED);
        for (int i = 0; i < (int)items.size(); i++) {
            int ry = y + 60 + i * 50;
            bool on = i == menuSel, del = items[i].act == DO_DELETE;
            if (on) gfx::round(x + 12, ry, w - 24, 46, 10, !items[i].on ? RAISED : del ? DANGER : CYAN);
            gfx::text(items[i].label, x + 28, ry + 9, 20, !items[i].on ? OFF : on ? BG : del ? DANGER : TEXT);
            zones.push_back({x, ry - 2, w, 50, Z_MENU, i});
        }
    } else {
        const int x = 230, y = 240, w = 820;
        card(x, y, w, 220, 20, confirmDanger ? DANGER : EDGE, 2);
        gfx::text(fit(confirmTitle, 28, w - 64), x + 32, y + 26, 28, TEXT);
        gfx::text(fit(confirmText, 19, w - 64), x + 32, y + 80, 19, confirmDanger ? DANGER : MUTED);
        int bx = button("B", B, tr("Annuler"), x + 32, y + 156);
        const char* go = pending.kind == DELETE || pending.kind == UNINSTALL ? tr("Supprimer") : pending.kind == MOVE ? tr("Déplacer") : tr("Renommer");
        confirmDanger ? button("X", X, go, bx, y + 156) : button("A", A, go, bx, y + 156);
    }
}

void App::drawViewer() {
    gfx::text(fit(viewTitle, 22, 900), SX, 24, 22, TEXT);
    card(SX, 66, 1280 - 2 * SX, 566, 16);
    if (viewTex) {
        double k = std::min({1., 1160. / viewW, 540. / viewH});
        int w = viewW * k, h = viewH * k;
        gfx::image(viewTex, 640 - w / 2, 349 - h / 2, w, h);
    }
    int n = viewLines.size();
    for (int i = viewScroll; i < std::min(n, viewScroll + VIEWROWS); i++) gfx::text(viewLines[i], SX + 20, 78 + (i - viewScroll) * VIEWH, 19, TEXT);
    if (n > VIEWROWS) {
        int bh = std::max(30, 540 * VIEWROWS / n);
        gfx::round(1280 - SX - 14, 79 + (540 - bh) * viewScroll / (n - VIEWROWS), 6, bh, 3, CYAN);
        right(trf("{} / {} lignes", {std::to_string(std::min(n, viewScroll + VIEWROWS)), std::to_string(n)}), 1280 - SX, 28, 17, MUTED);
    }
    button("B", B, tr("Fermer"), 1280 - SX + 26 - buttonW(tr("Fermer")), FY);
}

std::string App::stepText() const {
    if (op.kind < SEARCH) return "";
    if (!prog.steps) return tr("Lecture de la carte");
    int n = prog.step; // une seule lecture : l'autre fil peut passer à la suite
    return trf("Étape {} sur {} : {}", {std::to_string(n), std::to_string(prog.steps), n == 2 ? (op.kind == CORRUPT ? tr("vérification des fichiers") : tr("comparaison des fichiers")) : tr("lecture de la carte")});
}

double App::stepPart() const {
    // Pendant l'étape 1 seule la lecture compte, même si le total de l'étape 2 vient d'être fixé.
    if (prog.step == 1 || !prog.total) return prog.step == 2 ? 1 : (double)prog.walk;
    return (double)prog.bytes / prog.total;
}

void App::drawProgress() {
    zones.clear();
    gfx::rect(0, 0, 1280, 720, SHADE);
    const int x = 230, y = 232, w = 820, h = 244, bx = x + 32, by = y + 138, bw = w - 64;
    const char* T[] = {tr("Suppression…"), tr("Copie…"), tr("Déplacement…"), tr("Changement de nom…"), tr("Création du dossier…"), tr("Ouverture…"), tr("Lecture du jeu…"), tr("Suppression…"), tr("Recherche…"), tr("Plus gros fichiers"), tr("Nettoyer"), tr("Trouver les doublons"), tr("Fichiers corrompus")};
    card(x, y, w, h, 20, EDGE, 2);
    gfx::text(T[op.kind], bx, y + 22, 28, TEXT);
    std::string step = stepText();
    gfx::text(step, bx, y + 66, 19, CYAN);
    gfx::text(fit(prog.current(), 17, bw), bx, y + (step.empty() ? 80 : 98), 17, MUTED);
    gfx::round(bx, by, bw, 14, 7, BG);
    u64 t = prog.step == 1 ? 0 : (u64)prog.total, d = prog.bytes;
    double part = stepPart();
    if (t || part > 0) {
        part = std::clamp(part, 0., 1.);
        gfx::round(bx, by, std::max(14, (int)(part * bw)), 14, 7, CYAN);
        char pc[16];
        snprintf(pc, sizeof pc, "%d%s", (int)(part * 100), tr(" %"));
        right(pc, x + w - 32, y + 26, 22, TEXT);
    } else { // rien à mesurer encore : un segment va et vient
        slide = (slide + 1) % 120;
        gfx::round(bx + (bw - 140) * (slide < 60 ? slide : 120 - slide) / 60, by, 140, 14, 7, CYAN);
        animating = true;
    }
    std::string info = t ? trf("{} sur {}", {human(d), human(t)}) : prog.files ? trn(prog.files, "{} élément parcouru", "{} éléments parcourus") : "";
    right(info, x + w - 32, y + 183, 18, TEXT);
    if (op.kind != UNINSTALL || op.what.size() > 1) button("B", B, prog.cancel ? tr("Annulation…") : tr("Annuler"), bx, y + 180);
}
