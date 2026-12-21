#pragma once
#include "fsops.hpp"
#include "image.hpp"

struct Title {
    std::string name, path;    // path : vide pour un jeu
    uint64_t id = 0;           // jeux
    bool dir = false, mark = false;
    uint64_t size = 0;         // sur la carte SD
    uint64_t internal = 0;     // sur la mémoire de la console
    Pixels icon;               // jeux : vidé une fois envoyé à l'écran
    int tex = 0;
    uint64_t app = 0, patch = 0, dlc = 0; // détail de la part sur carte SD
};

std::string nroName(const std::string& path); // "" si le fichier n'est pas un NRO lisible
std::vector<Title> loadHomebrews();
// Propre à la plateforme. Renvoie un message d'erreur ou "".
std::string loadGames(std::vector<Title>& out, fsx::Progress& p);
