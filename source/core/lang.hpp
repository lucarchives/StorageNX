#pragma once
#include <initializer_list>
#include <string>

// Les textes du code sont en français et servent de clé ; lang.cpp donne les autres langues.
enum Lang { FR, EN, ES };
extern Lang lang; // fixée au démarrage, avant tout autre fil
const char* tr(const char* fr);
std::string trf(const char* fr, std::initializer_list<std::string> args); // remplace chaque {} dans l'ordre
std::string trn(size_t n, const char* one, const char* many);             // accorde, et remplace {} par n
std::string quoted(const std::string& name);
