#include "fsops.hpp"
#include "lang.hpp"
#include <algorithm>
#include <cerrno>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <dirent.h>
#include <fcntl.h>
#include <memory>
#include <strings.h>
#include <sys/stat.h>
#include <sys/statvfs.h>
#include <unistd.h>
#ifdef __SWITCH__
#include <switch.h>
#endif

namespace fsx {
std::string root = "sdmc:";
#ifndef __SWITCH__
bool testHide = false; // tests : comme la console, ne pas lister les noms accentués
#endif
static const char* cancelled() { return tr("Opération annulée."); }

static std::string real(const std::string& p) { return root + p; }

static std::string fail(const char* what, const std::string& path) {
    std::string why = errno == ENOSPC ? tr("carte pleine") : errno == ENAMETOOLONG ? tr("chemin trop long")
        : errno == EEXIST ? tr("existe déjà") : errno == EIO ? tr("erreur de lecture ou d'écriture de la carte") : strerror(errno);
    return trf("{} : {}", {trf(what, {quoted(base(path))}), why});
}

std::string join(const std::string& d, const std::string& n) { return d == "/" ? "/" + n : d + "/" + n; }
std::string parent(const std::string& p) {
    auto i = p.rfind('/');
    return i == 0 || i == std::string::npos ? "/" : p.substr(0, i);
}
std::string base(const std::string& p) { return p.substr(p.rfind('/') + 1); }
bool sameName(const std::string& a, const std::string& b) { return strcasecmp(a.c_str(), b.c_str()) == 0; }
bool isInside(const std::string& p, const std::string& d) {
    if (d == "/") return true;
    return strncasecmp(p.c_str(), d.c_str(), d.size()) == 0 && (p.size() == d.size() || p[d.size()] == '/');
}

bool ascii(const std::string& s) { return std::all_of(s.begin(), s.end(), [](unsigned char c) { return c < 0x80; }); }

// noinline : garde les gros tampons hors des fonctions récursives (pile de 128 Ko sur Switch).
__attribute__((noinline)) bool list(const std::string& dir, std::vector<Entry>& out) {
    out.clear();
#ifdef __SWITCH__
    // API native : donne les tailles directement, sans ouvrir chaque fichier.
    FsFileSystem* fs = fsdevGetDeviceFileSystem("sdmc");
    if (!fs || dir.size() >= FS_MAX_PATH) return false;
    char path[FS_MAX_PATH] = {};
    memcpy(path, dir.data(), dir.size());
    FsDir d;
    if (R_FAILED(fsFsOpenDirectory(fs, path, FsDirOpenMode_ReadDirs | FsDirOpenMode_ReadFiles, &d))) return false;
    constexpr size_t N = 32;
    auto buf = std::make_unique<FsDirectoryEntry[]>(N);
    s64 n = 0;
    Result rc;
    while (R_SUCCEEDED(rc = fsDirRead(&d, &n, N, buf.get())) && n > 0)
        for (s64 i = 0; i < n; i++) {
            bool isDir = buf[i].type == FsDirEntryType_Dir;
            out.push_back({buf[i].name, isDir, isDir ? 0 : (u64)buf[i].file_size});
        }
    fsDirClose(&d);
    return R_SUCCEEDED(rc);
#else
    DIR* d = opendir(real(dir).c_str());
    if (!d) return false;
    while (dirent* e = readdir(d)) {
        std::string n = e->d_name;
        if (n == "." || n == ".." || (testHide && !ascii(n))) continue;
        bool isDir; u64 size;
        if (info(join(dir, n), isDir, size)) out.push_back({n, isDir, size});
    }
    closedir(d);
    return true;
#endif
}

bool info(const std::string& path, bool& dir, u64& size) {
    struct stat st;
#ifdef __SWITCH__
    if (stat(real(path).c_str(), &st)) return false;
#else
    if (lstat(real(path).c_str(), &st)) return false;
#endif
    dir = S_ISDIR(st.st_mode);
    size = dir ? 0 : st.st_size;
    return true;
}

#ifndef __SWITCH__
u64 testTotal = 0, testUsed = 0; // tests : simule une carte de cette taille
#endif
bool space(u64& free, u64& total) {
#ifndef __SWITCH__
    if (testTotal) { total = testTotal; free = testTotal - testUsed; return true; }
#endif
    struct statvfs s;
    if (statvfs(real("/").c_str(), &s)) return false;
    free = (u64)s.f_bavail * s.f_frsize;
    total = (u64)s.f_blocks * s.f_frsize;
    return true;
}

std::string freeName(const std::string& dir, const std::string& name, bool isDir) {
    std::vector<Entry> es;
    list(dir, es);
    auto taken = [&](const std::string& n) {
        for (auto& e : es) if (sameName(e.name, n)) return true;
        return false;
    };
    if (!taken(name)) return name;
    auto dot = isDir ? std::string::npos : name.rfind('.');
    if (dot == 0) dot = std::string::npos;
    std::string stem = name.substr(0, dot), ext = dot == std::string::npos ? "" : name.substr(dot);
    for (int i = 2;; i++) {
        std::string n = stem + " (" + std::to_string(i) + ")" + ext;
        if (!taken(n)) return n;
    }
}

bool treeSize(const std::string& path, Progress& p, u64& size) {
    bool dir;
    if (p.cancel || !info(path, dir, size)) return false;
    if (!dir) return true;
    std::vector<Entry> es;
    if (!list(path, es)) return false;
    for (auto& e : es) {
        u64 s = e.size;
        if (e.dir && !treeSize(join(path, e.name), p, s)) return false;
        size += s;
    }
    return true;
}

// Ouvre une destination neuve ; n'écrase jamais un fichier existant.
__attribute__((noinline)) static int createFile(const std::string& dst, u64 size) {
#ifdef __SWITCH__
    FsFileSystem* fs = fsdevGetDeviceFileSystem("sdmc");
    if (!fs) { errno = EIO; return -1; }
    if (dst.size() >= FS_MAX_PATH) { errno = ENAMETOOLONG; return -1; }
    char path[FS_MAX_PATH] = {};
    memcpy(path, dst.data(), dst.size());
    Result rc = fsFsCreateFile(fs, path, size, 0);
    // FAT32 : au-delà de 4 Go, il faut un fichier fractionné géré par la console.
    if (R_FAILED(rc) && size >= 0xFFFFFFFFull) rc = fsFsCreateFile(fs, path, size, FsCreateOption_BigFile);
    if (R_FAILED(rc)) {
        u32 d = R_DESCRIPTION(rc);
        errno = d == 2 ? EEXIST : (d >= 30 && d <= 45) ? ENOSPC : EIO;
        return -1;
    }
    int fd = open(real(dst).c_str(), O_WRONLY);
    if (fd < 0) { int e = errno; fsFsDeleteFile(fs, path); errno = e; }
    return fd;
#else
    (void)size;
    return open(real(dst).c_str(), O_WRONLY | O_CREAT | O_EXCL, 0644);
#endif
}

__attribute__((noinline)) static std::string copyFile(const std::string& src, const std::string& dst, u64 size, Progress& p, bool& created) {
    int in = open(real(src).c_str(), O_RDONLY);
    if (in < 0) return fail("Lecture impossible de {}", src);
    int out = createFile(dst, size);
    if (out < 0) { auto e = fail("Création impossible de {}", dst); close(in); return e; }
    created = true;
    constexpr size_t N = 4 << 20;
    auto buf = std::make_unique<char[]>(N);
    std::string err;
    u64 done = 0;
    while (err.empty()) {
        if (p.cancel) { err = cancelled(); break; }
        ssize_t n = read(in, buf.get(), N);
        if (n < 0) err = fail("Lecture impossible de {}", src);
        if (n <= 0) break;
        for (ssize_t off = 0; off < n;) {
            ssize_t w = write(out, buf.get() + off, n - off);
            if (w <= 0) { if (!w) errno = ENOSPC; err = fail("Écriture impossible de {}", dst); break; }
            off += w;
        }
        done += n;
        p.bytes += n;
    }
    close(in);
    if (close(out) && err.empty()) err = fail("Écriture impossible de {}", dst);
    if (err.empty() && done != size) err = trf("Copie incomplète de {}.", {quoted(base(src))});
    return err;
}

std::string copyTree(const std::string& src, const std::string& dst, Progress& p, bool& created) {
    if (p.cancel) return cancelled();
    bool dir; u64 size;
    if (!info(src, dir, size)) return fail("Introuvable : {}", src);
    p.setCurrent(base(src));
    if (!dir) {
        auto e = copyFile(src, dst, size, p, created);
        p.files++;
        return e;
    }
    std::vector<Entry> es;
    if (!list(src, es)) return trf("Lecture impossible du dossier {}.", {quoted(base(src))});
    if (mkdir(real(dst).c_str(), 0777)) return fail("Création impossible de {}", dst);
    created = true;
    for (auto& e : es) {
        bool c = false;
        auto err = copyTree(join(src, e.name), join(dst, e.name), p, c);
        if (!err.empty()) return err;
    }
    return "";
}

std::string removeTree(const std::string& path, Progress& p) {
    if (p.cancel) return cancelled();
    if (path.empty() || path == "/") return tr("La racine de la carte ne peut pas être supprimée.");
    bool dir; u64 size;
    if (!info(path, dir, size)) return fail("Introuvable : {}", path);
    p.setCurrent(base(path));
    if (!dir) {
        if (unlink(real(path).c_str())) return fail("Suppression impossible de {}", path);
        p.bytes += size;
        p.files++;
        return "";
    }
    std::vector<Entry> es;
    if (!list(path, es)) return trf("Lecture impossible du dossier {}.", {quoted(base(path))});
    for (auto& e : es) {
        auto err = removeTree(join(path, e.name), p);
        if (!err.empty()) return err;
    }
    if (!rmdir(real(path).c_str())) return "";
    // La console ne liste pas les noms accentués, mais refuse d'effacer un dossier qui en contient.
    if (list(path, es) && es.empty()) return trf("{} contient des fichiers que la console ne montre pas (accents). Utilisez un ordinateur.", {quoted(base(path))});
    return fail("Suppression impossible de {}", path);
}

std::string move(const std::string& src, const std::string& dst) {
    bool d; u64 s;
    if (src != dst && sameName(src, dst)) { // seule la casse change : la carte y voit le même nom
        std::string tmp = join(parent(src), freeName(parent(src), base(src) + "~", true));
        if (rename(real(src).c_str(), real(tmp).c_str())) return fail("Impossible de renommer {}", src);
        if (!rename(real(tmp).c_str(), real(dst).c_str())) return "";
        auto e = fail("Impossible de renommer {}", src);
        rename(real(tmp).c_str(), real(src).c_str());
        return e;
    }
    if (info(dst, d, s)) return trf("{} existe déjà.", {quoted(base(dst))});
    return rename(real(src).c_str(), real(dst).c_str()) ? fail("Déplacement impossible de {}", src) : "";
}

std::string makeDir(const std::string& path) {
    return mkdir(real(path).c_str(), 0777) ? fail("Création impossible de {}", path) : "";
}

bool SizeIndex::get(const std::string& dir, u64& size) {
    std::lock_guard l(m);
    auto it = dirs.find(dir);
    if (it == dirs.end()) return false;
    size = it->second;
    return true;
}
bool SizeIndex::scan(const std::string& dir, Progress& p, u64& size) {
    if (get(dir, size)) return true; // déjà calculé avant une interruption
    size = 0;
    if (p.cancel) return false;
    std::vector<Entry> es;
    list(dir, es); // un dossier illisible compte pour ce qui a pu être lu
    p.setCurrent(dir);
    for (auto& e : es) {
        u64 s = e.size;
        if (e.dir) { if (!scan(join(dir, e.name), p, s)) return false; }
        else p.files++;
        size += s;
    }
    std::lock_guard l(m);
    dirs[dir] = size;
    changed = true;
    return true;
}

void SizeIndex::adjust(const std::string& path, int64_t delta) {
    changed = true;
    for (std::string p = path; p != "/";) {
        p = parent(p);
        auto it = dirs.find(p);
        if (it == dirs.end()) return; // pas encore compté : ses parents ne l'incluent pas non plus
        it->second = delta < 0 && it->second < (u64)-delta ? 0 : it->second + delta;
    }
}

void SizeIndex::add(const std::string& path, Progress& p) {
    bool dir; u64 size;
    if (!info(path, dir, size)) return;
    if (dir && !scan(path, p, size)) return;
    std::lock_guard l(m);
    adjust(path, size);
}

void SizeIndex::forget(const std::string& path, u64 size) {
    std::lock_guard l(m);
    dirs.erase(path);
    auto it = dirs.lower_bound(path + "/");
    while (it != dirs.end() && it->first.compare(0, path.size() + 1, path + "/") == 0) it = dirs.erase(it);
    adjust(path, -(int64_t)size);
}

void SizeIndex::moved(const std::string& src, const std::string& dst, u64 size) {
    std::vector<std::pair<std::string, u64>> kept;
    {
        std::lock_guard l(m);
        auto self = dirs.find(src);
        if (self != dirs.end()) kept.push_back({dst, self->second});
        for (auto it = dirs.lower_bound(src + "/"); it != dirs.end() && it->first.compare(0, src.size() + 1, src + "/") == 0; ++it)
            kept.push_back({dst + it->first.substr(src.size()), it->second});
    }
    forget(src, size);
    std::lock_guard l(m);
    for (auto& k : kept) dirs[k.first] = k.second;
    adjust(dst, size);
}

void SizeIndex::correct(const std::string& dir, u64 size) {
    std::lock_guard l(m);
    auto it = dirs.find(dir);
    if (it == dirs.end() || it->second == size) return;
    int64_t delta = size - it->second;
    it->second = size;
    adjust(dir, delta);
}

void SizeIndex::clear() {
    std::lock_guard l(m);
    dirs.clear();
    complete = false;
}

// Une ligne d'en-tête, puis « taille chemin » par dossier. Le nombre de lignes révèle un fichier coupé.
bool SizeIndex::save(const std::string& file, u64 used) {
    changed = false;
    std::string out;
    {
        std::lock_guard l(m);
        out = "StorageNX 1 " + std::to_string((int)complete) + " " + std::to_string(used) + " " + std::to_string(dirs.size()) + "\n";
        for (auto& [p, n] : dirs) out += std::to_string(n) + " " + p + "\n";
    }
    std::string tmp = real(file + ".tmp");
    FILE* f = fopen(tmp.c_str(), "wb");
    if (!f) return false;
    bool ok = fwrite(out.data(), out.size(), 1, f) == 1;
    ok &= !fclose(f);
    if (ok) unlink(real(file).c_str()), ok = !rename(tmp.c_str(), real(file).c_str());
    if (!ok) unlink(tmp.c_str());
    return ok;
}

bool SizeIndex::load(const std::string& file, u64& used) {
    bool d; u64 size;
    if (!info(file, d, size) || d || !size || size > (64 << 20)) return false;
    FILE* f = fopen(real(file).c_str(), "rb");
    if (!f) return false;
    std::string in(size, 0);
    bool ok = fread(in.data(), size, 1, f) == 1;
    fclose(f);
    int whole = 0;
    unsigned long long u = 0, n = 0;
    if (!ok || in.back() != '\n' || sscanf(in.c_str(), "StorageNX 1 %d %llu %llu", &whole, &u, &n) != 3) return false;
    std::map<std::string, u64> got;
    for (size_t at = in.find('\n') + 1; at < in.size();) {
        size_t end = in.find('\n', at);
        char* path;
        u64 v = strtoull(in.c_str() + at, &path, 10);
        if (path[0] != ' ' || path[1] != '/') return false;
        got.emplace_hint(got.end(), std::string((const char*)path + 1, in.c_str() + end), v);
        at = end + 1;
    }
    if (got.size() != n || (whole && !got.count("/"))) return false;
    std::lock_guard l(m);
    dirs = std::move(got);
    used = u;
    complete = whole;
    changed = false;
    return true;
}
}
