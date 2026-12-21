#pragma once
#include "image.hpp"
#include <string>

// Primitives de dessin : SDL sur Switch, CoreGraphics dans les tests.
struct Color { uint8_t r, g, b, a = 255; };
namespace gfx {
void rect(int x, int y, int w, int h, Color c);
void round(int x, int y, int w, int h, int r, Color c, int t = 0); // t > 0 : contour d'épaisseur t
void text(const std::string& s, int x, int y, int size, Color c);
int textW(const std::string& s, int size);
void title(const std::string& s, int x, int y, int size, Color c); // Bebas Neue, capitales
int titleW(const std::string& s, int size);
int upload(const Pixels& p); // 0 en cas d'échec
void image(int id, int x, int y, int w, int h);
void release(int id);
}
