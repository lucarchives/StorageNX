#include "titles.hpp"
#include <cstdio>
#include <cstring>

static bool isNro(const std::string& n) { return n.size() > 4 && fsx::sameName(n.substr(n.size() - 4), ".nro"); }

std::string nroName(const std::string& path) {
    FILE* f = fopen((fsx::root + path).c_str(), "rb");
    if (!f) return "";
    std::string name;
    char head[0x20], asset[0x28], lang[16 * 0x300];
    uint32_t nroSize;
    uint64_t off, size;
    if (fread(head, sizeof head, 1, f) == 1 && !memcmp(head + 0x10, "NRO0", 4)) {
        memcpy(&nroSize, head + 0x18, 4);
        if (!fseek(f, nroSize, SEEK_SET) && fread(asset, sizeof asset, 1, f) == 1 && !memcmp(asset, "ASET", 4)) {
            memcpy(&off, asset + 0x18, 8);
            memcpy(&size, asset + 0x20, 8);
            if (size >= sizeof lang && !fseek(f, (long)(nroSize + off), SEEK_SET) && fread(lang, sizeof lang, 1, f) == 1)
                for (int i = 0; i < 16 && name.empty(); i++) name.assign(lang + i * 0x300, strnlen(lang + i * 0x300, 0x200));
        }
    }
    fclose(f);
    return name;
}

std::vector<Title> loadHomebrews() {
    std::vector<Title> out;
    std::vector<fsx::Entry> rootEs, es, sub;
    fsx::list("/", rootEs);
    for (auto& r : rootEs) {
        if (!r.dir || !fsx::sameName(r.name, "switch")) continue;
        std::string dir = fsx::join("/", r.name);
        fsx::list(dir, es);
        for (auto& e : es) {
            Title t;
            t.path = fsx::join(dir, e.name);
            t.dir = e.dir;
            t.size = e.size;
            std::string nro = isNro(e.name) && !e.dir ? t.path : "";
            if (e.dir) {
                fsx::list(t.path, sub);
                for (auto& s : sub)
                    if (!s.dir && isNro(s.name) && (nro.empty() || fsx::sameName(s.name, e.name + ".nro"))) nro = fsx::join(t.path, s.name);
            }
            if (nro.empty()) continue;
            t.name = nroName(nro);
            if (t.name.empty()) t.name = e.name;
            out.push_back(t);
        }
    }
    return out;
}
