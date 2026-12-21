#pragma once
#include <cstdint>
#include <string>
#include <vector>

// Une mise à jour ou un DLC installé.
struct Installed {
    enum Type { UPDATE, DLC, DLC_UPDATE } type = UPDATE;
    uint64_t id = 0;
    uint32_t version = 0;
    bool sd = true; // sinon dans la mémoire de la console
    uint64_t size = 0;
    bool mark = false;
};

// Ce que la console sait faire ; remplacé par un faux dans les tests.
struct Registry {
    virtual bool removeEntry() = 0;        // retire l'élément de la base des contenus
    virtual bool restoreEntry() = 0;       // l'y remet à l'identique
    virtual bool dropRecord() = 0;         // efface la fiche du jeu
    virtual bool pushRecord(bool with) = 0; // la recrée, avec ou sans l'élément
    virtual bool deleteFiles() = 0;
    virtual void refresh() = 0;            // confort : version exigée, nom et icône en cache
};
enum class Removal { DONE, FILES_LEFT, UNCHANGED, BROKEN };

// Les fichiers ne partent qu'une fois tout le reste réussi : avant cela, chaque échec se répare.
inline Removal removeInstalled(Registry& r) {
    auto undo = [&](bool record) {
        bool a = !record || r.pushRecord(true), b = r.restoreEntry();
        return a && b ? Removal::UNCHANGED : Removal::BROKEN;
    };
    if (!r.removeEntry() || !r.dropRecord()) return undo(false);
    if (!r.pushRecord(false)) return undo(true);
    bool ok = r.deleteFiles();
    r.refresh();
    return ok ? Removal::DONE : Removal::FILES_LEFT;
}

// Propre à la plateforme. Renvoie un message d'erreur ou "".
std::string loadContents(uint64_t app, std::vector<Installed>& out);
std::string uninstall(uint64_t app, const Installed& item);
std::string uninstallGame(uint64_t app); // jeu, mises à jour et DLC ; les sauvegardes restent
