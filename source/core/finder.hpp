#pragma once
#include "fsops.hpp"

struct Found {
    std::string path;
    bool dir = false;
    uint64_t size = 0;
    std::string note;   // pourquoi l'élément est listé
    int group = 0;      // doublons : même numéro = même contenu
    bool mark = false;
};

// Chaque recherche parcourt « from » et renvoie "" ou le message à afficher.
std::string searchName(const std::string& query, fsx::Progress& p, std::vector<Found>& out, const std::string& from = "/");
std::string findBiggest(fsx::Progress& p, std::vector<Found>& out, const std::string& from = "/"); // les BIG_MAX plus lourds de chaque famille
inline const size_t BIG_MAX = 100;
std::string findJunk(fsx::Progress& p, std::vector<Found>& out, const std::string& from = "/");
std::string findDuplicates(fsx::Progress& p, std::vector<Found>& out, const std::string& from = "/"); // fichiers d'au moins DUP_MIN
inline const uint64_t DUP_MIN = 1 << 20;
// Lit tout, sauf /Nintendo et /emuMMC. Arrêtée en route, « out » garde ce qui est déjà trouvé.
std::string findCorrupt(fsx::Progress& p, std::vector<Found>& out, const std::string& from = "/");

// Famille d'un fichier d'après son extension ; 0 pour le reste.
enum Family { OTHER, IMAGE, MEDIA, ARCHIVE, GAME, TEXTFILE, FAMILIES };
Family family(const std::string& name);

std::string badName(const std::string& name); // "" si le nom est accepté par la carte SD
