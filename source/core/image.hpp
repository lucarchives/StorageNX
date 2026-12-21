#pragma once
#include <cstddef>
#include <cstdint>
#include <vector>

struct Pixels { int w = 0, h = 0; std::vector<uint8_t> rgba; };
bool isImage(const uint8_t* data, size_t n); // JPEG ou PNG, d'après le contenu
// Décode, et réduit si besoin pour tenir dans maxW × maxH.
bool decodeImage(const uint8_t* data, size_t n, int maxW, int maxH, Pixels& out);
