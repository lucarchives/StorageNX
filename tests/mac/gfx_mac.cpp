#include "gfx_mac.hpp"
#include <ApplicationServices/ApplicationServices.h>
#include <algorithm>
#include <cstring>
#include <map>
#include <vector>
#undef check
static const int S = 2; // rendu en double définition
static CGContextRef ctx = [] {
    auto cs = CGColorSpaceCreateDeviceRGB();
    auto c = CGBitmapContextCreate(nullptr, 1280 * S, 720 * S, 8, 0, cs, kCGImageAlphaPremultipliedLast);
    CGContextScaleCTM(c, S, S);
    return c;
}();
static CTLineRef line(const std::string& s, int size, Color c, bool title) {
    static std::map<std::pair<int, bool>, CTFontRef> fonts;
    auto& f = fonts[{size, title}];
    if (!f) { // mêmes fichiers que sur la console
        const char* path = title ? "romfs/fonts/BebasNeue-Regular.ttf" : "romfs/fonts/InstrumentSans-Medium.ttf";
        auto url = CFURLCreateFromFileSystemRepresentation(nullptr, (const UInt8*)path, strlen(path), false);
        auto descs = CTFontManagerCreateFontDescriptorsFromURL(url);
        if (!descs) { fprintf(stderr, "police absente : %s\n", path); abort(); }
        f = CTFontCreateWithFontDescriptor((CTFontDescriptorRef)CFArrayGetValueAtIndex(descs, 0), size, nullptr);
        CFRelease(descs); CFRelease(url);
    }
    CGFloat v[] = {c.r / 255., c.g / 255., c.b / 255., 1};
    static auto cs = CGColorSpaceCreateDeviceRGB();
    auto col = CGColorCreate(cs, v);
    auto str = CFStringCreateWithCString(nullptr, s.c_str(), kCFStringEncodingUTF8);
    if (!str) { fprintf(stderr, "UTF-8 invalide: %s\n", s.c_str()); abort(); }
    const void *k[] = {kCTFontAttributeName, kCTForegroundColorAttributeName}, *o[] = {f, col};
    auto d = CFDictionaryCreate(nullptr, k, o, 2, &kCFTypeDictionaryKeyCallBacks, &kCFTypeDictionaryValueCallBacks);
    auto a = CFAttributedStringCreate(nullptr, str, d);
    auto l = CTLineCreateWithAttributedString(a);
    CFRelease(a); CFRelease(d); CFRelease(str); CGColorRelease(col);
    return l;
}
namespace gfx {
void rect(int x, int y, int w, int h, Color c) {
    if (w <= 0 || h <= 0) return;
    CGContextSetRGBFillColor(ctx, c.r / 255., c.g / 255., c.b / 255., c.a / 255.);
    CGContextFillRect(ctx, CGRectMake(x, 720 - y - h, w, h));
}
void round(int x, int y, int w, int h, int r, Color c, int t) {
    if (w <= 0 || h <= 0) return;
    r = std::min({r, w / 2, h / 2});
    CGRect b = CGRectMake(x, 720 - y - h, w, h);
    double in = t / 2.;
    if (t) b = CGRectInset(b, in, in);
    double k = t ? std::max(0., r - in) : r;
    CGPathRef p = CGPathCreateWithRoundedRect(b, k, k, nullptr);
    CGContextAddPath(ctx, p);
    CGPathRelease(p);
    if (t) CGContextSetRGBStrokeColor(ctx, c.r / 255., c.g / 255., c.b / 255., c.a / 255.), CGContextSetLineWidth(ctx, t), CGContextStrokePath(ctx);
    else CGContextSetRGBFillColor(ctx, c.r / 255., c.g / 255., c.b / 255., c.a / 255.), CGContextFillPath(ctx);
}
static std::vector<Pixels> images(1);
int upload(const Pixels& p) { images.push_back(p); return images.size() - 1; }
void release(int id) { if (id) images[id] = {}; }
void image(int id, int x, int y, int w, int h) {
    auto& p = images[id];
    if (!p.w) { fprintf(stderr, "image déjà libérée\n"); abort(); }
    auto cs = CGColorSpaceCreateDeviceRGB();
    auto b = CGBitmapContextCreate(p.rgba.data(), p.w, p.h, 8, p.w * 4, cs, kCGImageAlphaPremultipliedLast);
    auto i = CGBitmapContextCreateImage(b);
    CGContextDrawImage(ctx, CGRectMake(x, 720 - y - h, w, h), i);
    CGImageRelease(i); CGContextRelease(b); CGColorSpaceRelease(cs);
}
static int width(const std::string& s, int size, bool t) {
    auto l = line(s, size, {0, 0, 0}, t);
    double w = CTLineGetTypographicBounds(l, nullptr, nullptr, nullptr);
    CFRelease(l);
    return w + .99;
}
static void write(const std::string& s, int x, int y, int size, Color c, bool t) {
    auto l = line(s, size, c, t);
    CGFloat up, down;
    CTLineGetTypographicBounds(l, &up, &down, nullptr);
    CGContextSetTextPosition(ctx, x, 720 - (y + (size * 1.35 - up - down) / 2 + up)); // centré comme sur la console
    CTLineDraw(l, ctx);
    CFRelease(l);
}
int textW(const std::string& s, int size) { return width(s, size, false); }
int titleW(const std::string& s, int size) { return width(s, size, true); }
void text(const std::string& s, int x, int y, int size, Color c) { write(s, x, y, size, c, false); }
void title(const std::string& s, int x, int y, int size, Color c) { write(s, x, y, size, c, true); }
}
void savePng(const std::string& path) {
    auto img = CGBitmapContextCreateImage(ctx);
    auto url = CFURLCreateFromFileSystemRepresentation(nullptr, (const UInt8*)path.c_str(), path.size(), false);
    auto d = CGImageDestinationCreateWithURL(url, CFSTR("public.png"), 1, nullptr);
    CGImageDestinationAddImage(d, img, nullptr);
    CGImageDestinationFinalize(d);
    CFRelease(d); CFRelease(url); CGImageRelease(img);
}

bool decodeImage(const uint8_t* d, size_t n, int maxW, int maxH, Pixels& o) {
    auto data = CFDataCreate(nullptr, d, n);
    auto src = CGImageSourceCreateWithData(data, nullptr);
    auto img = src ? CGImageSourceCreateImageAtIndex(src, 0, nullptr) : nullptr;
    if (img) {
        double w = CGImageGetWidth(img), h = CGImageGetHeight(img), s = std::min({1., maxW / w, maxH / h});
        o.w = w * s; o.h = h * s;
        o.rgba.assign((size_t)o.w * o.h * 4, 0);
        auto cs = CGColorSpaceCreateDeviceRGB();
        auto c = CGBitmapContextCreate(o.rgba.data(), o.w, o.h, 8, o.w * 4, cs, kCGImageAlphaPremultipliedLast);
        CGContextDrawImage(c, CGRectMake(0, 0, o.w, o.h), img);
        CGContextRelease(c); CGColorSpaceRelease(cs); CGImageRelease(img);
    }
    if (src) CFRelease(src);
    CFRelease(data);
    return img;
}
