#pragma once
#include <atomic>
#include <cstdint>
#include <map>
#include <mutex>
#include <string>
#include <vector>

// Chemins internes : absolus depuis la racine de la carte ("/", "/switch/app.nro").
namespace fsx {
using u64 = uint64_t;

extern std::string root; // "sdmc:" sur Switch, dossier temporaire dans les tests

struct Entry { std::string name; bool dir; u64 size; };

struct Progress {
    std::atomic<bool> cancel{false};
    std::atomic<u64> bytes{0}, total{0};
    std::atomic<unsigned> files{0};
    // Lecture de la carte : chaque dossier partage sa part entre ses sous-dossiers, de 0 à 1.
    std::atomic<double> walk{0};
    std::atomic<int> step{0}, steps{0}; // 0 : opération en une seule étape
    void walked(double share) { walk = walk + share; } // un seul fil écrit
    void setCurrent(const std::string& s) { std::lock_guard l(m); cur = s; }
    std::string current() { std::lock_guard l(m); return cur; }
    void reset() { cancel = false; bytes = total = 0; files = 0; walk = 0; step = steps = 0; setCurrent(""); }
private:
    std::mutex m;
    std::string cur;
};

std::string join(const std::string& dir, const std::string& name);
std::string parent(const std::string& path);
std::string base(const std::string& path);
bool sameName(const std::string& a, const std::string& b);        // FAT ignore la casse
bool ascii(const std::string& s);
bool isInside(const std::string& path, const std::string& dir);   // vrai aussi si égaux

bool list(const std::string& dir, std::vector<Entry>& out);
bool info(const std::string& path, bool& dir, u64& size);
bool space(u64& free, u64& total);
std::string freeName(const std::string& dir, const std::string& name, bool isDir);

// Chaque opération renvoie "" si tout va bien, sinon le message à afficher.
std::string copyTree(const std::string& src, const std::string& dst, Progress& p, bool& created);
std::string removeTree(const std::string& path, Progress& p);
std::string makeDir(const std::string& path);
std::string move(const std::string& src, const std::string& dst);
bool treeSize(const std::string& path, Progress& p, u64& size);

// Taille de chaque dossier de la carte.
class SizeIndex {
public:
    std::atomic<bool> complete{false};
    bool get(const std::string& dir, u64& size);
    bool scan(const std::string& dir, Progress& p, u64& size); // faux si annulé ; reprend où il en était
    void add(const std::string& path, Progress& p);            // élément apparu
    void forget(const std::string& path, u64 size);            // élément disparu
    void moved(const std::string& src, const std::string& dst, u64 size);
    void correct(const std::string& dir, u64 size);            // vraie taille constatée : ses parents suivent
    void clear();
    // Gardé d'une ouverture à l'autre. used : espace occupé, pour voir si la carte a changé entre-temps.
    std::atomic<bool> changed{false}; // à enregistrer
    bool save(const std::string& file, u64 used);
    bool load(const std::string& file, u64& used);
private:
    void adjust(const std::string& path, int64_t delta);
    std::mutex m;
    std::map<std::string, u64> dirs;
};
}
