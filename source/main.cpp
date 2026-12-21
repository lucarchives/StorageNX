// Partie propre à la Switch : écran (SDL2), manettes, liste des jeux (service ns).
#include "app.hpp"
#include "lang.hpp"
#include "gfx.hpp"
#include <SDL.h>
#include <SDL_ttf.h>
#include <algorithm>
#include <cmath>
#include <cstring>
#include <memory>
#include <switch.h>
#include <zlib.h>

static SDL_Renderer* ren;
// Polices : 0 titres, 1 textes (embarquées), puis celles de la console pour les autres écritures.
struct Face { const void* data; size_t size; };
static std::vector<Face> faces;
static std::map<std::pair<int, int>, TTF_Font*> fonts;

static void loadFaces() {
    for (const char* path : {"romfs:/fonts/BebasNeue-Regular.ttf", "romfs:/fonts/InstrumentSans-Medium.ttf"}) {
        Face f{nullptr, 0};
        if (FILE* in = fopen(path, "rb")) {
            fseek(in, 0, SEEK_END);
            f.size = ftell(in);
            rewind(in);
            void* d = malloc(f.size); // gardé jusqu'à la fin : SDL_ttf y lit les caractères
            if (d && fread(d, 1, f.size, in) == f.size) f.data = d;
            fclose(in);
        }
        faces.push_back(f);
    }
    PlFontData pl;
    for (int i = 0; i < 5; i++) if (R_SUCCEEDED(plGetSharedFontByType(&pl, (PlSharedFontType)i))) faces.push_back({pl.address, pl.size});
}
static TTF_Font* font(int face, int size) {
    if (!faces[face].data) return nullptr;
    auto& f = fonts[{face, size}];
    if (!f) f = TTF_OpenFontRW(SDL_RWFromConstMem(faces[face].data, faces[face].size), 1, size);
    return f;
}
// Première police qui contient tous les caractères (japonais, chinois, coréen…).
static TTF_Font* pick(const std::string& s, int size, bool title) {
    TTF_Font* first = nullptr;
    for (size_t f = title ? 0 : 1; f < faces.size(); f++) {
        TTF_Font* t = font(f, size);
        if (!t) continue;
        if (!first) first = t;
        bool ok = true;
        const uint8_t* p = (const uint8_t*)s.c_str();
        while (ok && *p) {
            uint32_t cp;
            ssize_t n = decode_utf8(&cp, p);
            if (n <= 0) break;
            ok = TTF_GlyphIsProvided32(t, cp);
            p += n;
        }
        if (ok) return t;
    }
    return first;
}

struct Tex { SDL_Texture* t; int w, h; };
static std::map<std::string, Tex> cache;
static std::map<std::pair<int, int>, SDL_Texture*> discs;
static std::vector<SDL_Texture*> images(1);

static SDL_Texture* toTexture(const uint8_t* rgba, int w, int h) {
    SDL_Surface* s = SDL_CreateRGBSurfaceWithFormatFrom((void*)rgba, w, h, 32, w * 4, SDL_PIXELFORMAT_RGBA32);
    SDL_Texture* t = s ? SDL_CreateTextureFromSurface(ren, s) : nullptr;
    SDL_FreeSurface(s);
    if (t) SDL_SetTextureBlendMode(t, SDL_BLENDMODE_BLEND);
    return t;
}
// Disque (ou anneau d'épaisseur t) lissé, dont chaque quart sert de coin arrondi.
static SDL_Texture* disc(int r, int t) {
    auto& d = discs[{r, t}];
    if (d) return d;
    std::vector<uint8_t> px(r * r * 16, 255);
    for (int y = 0; y < 2 * r; y++)
        for (int x = 0; x < 2 * r; x++) {
            float dx = x + .5f - r, dy = y + .5f - r, l = sqrtf(dx * dx + dy * dy);
            float a = std::clamp(r - l + .5f, 0.f, 1.f);
            if (t) a = std::min(a, std::clamp(l - (r - t) + .5f, 0.f, 1.f));
            px[(y * 2 * r + x) * 4 + 3] = a * 255;
        }
    return d = toTexture(px.data(), 2 * r, 2 * r);
}

namespace gfx {
void rect(int x, int y, int w, int h, Color c) {
    if (w <= 0 || h <= 0) return;
    SDL_Rect r{x, y, w, h};
    SDL_SetRenderDrawColor(ren, c.r, c.g, c.b, c.a);
    SDL_RenderFillRect(ren, &r);
}
void round(int x, int y, int w, int h, int r, Color c, int t) {
    r = std::min({r, w / 2, h / 2});
    if (r < 1) return rect(x, y, w, h, c);
    if (SDL_Texture* d = disc(r, t)) {
        SDL_SetTextureColorMod(d, c.r, c.g, c.b);
        SDL_SetTextureAlphaMod(d, c.a);
        for (int i = 0; i < 4; i++) {
            int ix = i & 1, iy = i >> 1;
            SDL_Rect s{ix * r, iy * r, r, r}, o{ix ? x + w - r : x, iy ? y + h - r : y, r, r};
            SDL_RenderCopy(ren, d, &s, &o);
        }
    }
    if (t) {
        rect(x + r, y, w - 2 * r, t, c), rect(x + r, y + h - t, w - 2 * r, t, c);
        rect(x, y + r, t, h - 2 * r, c), rect(x + w - t, y + r, t, h - 2 * r, c);
    } else rect(x + r, y, w - 2 * r, h, c), rect(x, y + r, r, h - 2 * r, c), rect(x + w - r, y + r, r, h - 2 * r, c);
}
int upload(const Pixels& p) {
    SDL_Texture* t = toTexture(p.rgba.data(), p.w, p.h);
    if (!t) return 0;
    images.push_back(t);
    return images.size() - 1;
}
void image(int id, int x, int y, int w, int h) {
    SDL_Rect r{x, y, w, h};
    if (id > 0 && images[id]) SDL_RenderCopy(ren, images[id], nullptr, &r);
}
void release(int id) {
    if (id > 0 && images[id]) SDL_DestroyTexture(images[id]), images[id] = nullptr;
}
static int width(const std::string& s, int size, bool title) {
    int w = 0;
    if (TTF_Font* f = pick(s, size, title)) TTF_SizeUTF8(f, s.c_str(), &w, nullptr);
    return w;
}
static void write(const std::string& s, int x, int y, int size, Color c, bool title) {
    if (s.empty()) return;
    char k[32];
    snprintf(k, sizeof k, "%d%d/%02x%02x%02x/", title, size, c.r, c.g, c.b);
    auto it = cache.find(k + s);
    if (it == cache.end()) {
        TTF_Font* f = pick(s, size, title);
        SDL_Surface* sf = f ? TTF_RenderUTF8_Blended(f, s.c_str(), SDL_Color{c.r, c.g, c.b, 255}) : nullptr;
        if (!sf) return;
        it = cache.emplace(k + s, Tex{SDL_CreateTextureFromSurface(ren, sf), sf->w, sf->h}).first;
        SDL_FreeSurface(sf);
    }
    // Centré dans une ligne de 1,35 × la taille, quelle que soit la police.
    SDL_Rect r{x, y + (size * 135 / 100 - it->second.h) / 2, it->second.w, it->second.h};
    if (it->second.t) SDL_RenderCopy(ren, it->second.t, nullptr, &r);
}
int textW(const std::string& s, int size) { return width(s, size, false); }
int titleW(const std::string& s, int size) { return width(s, size, true); }
void text(const std::string& s, int x, int y, int size, Color c) { write(s, x, y, size, c, false); }
void title(const std::string& s, int x, int y, int size, Color c) { write(s, x, y, size, c, true); }
}

// Firmware 21+ : le bloc des titres peut être compressé (u16 taille + deflate brut).
static void unpackTitles(NacpStruct& n) {
    uint8_t* raw = (uint8_t*)&n;
    if (raw[0x3215] != 1) return;
    uint16_t len;
    memcpy(&len, raw, 2);
    if (len > 0x2FFE) return;
    auto out = std::make_unique<uint8_t[]>(0x6000);
    z_stream z{};
    if (inflateInit2(&z, -15) != Z_OK) return;
    z.next_in = raw + 2; z.avail_in = len;
    z.next_out = out.get(); z.avail_out = 0x6000;
    int rc = inflate(&z, Z_FINISH);
    inflateEnd(&z);
    if (rc == Z_STREAM_END) memcpy(raw, out.get(), 0x3000);
    else memset(raw, 0, 0x3000);
}

std::string loadGames(std::vector<Title>& out, fsx::Progress& p) {
    // Structure renvoyée par CalculateApplicationOccupiedSize : une entrée par emplacement.
    struct Occupied { u8 storage; u64 app, patch, dlc; };
    static_assert(sizeof(Occupied) * 4 == sizeof(NsApplicationOccupiedSize));

    Result rc = nsInitialize();
    if (R_FAILED(rc)) return tr("La liste des jeux n'est pas accessible.");
    auto ctl = std::make_unique<NsApplicationControlData>();
    NsApplicationRecord rec;
    s32 n = 0;
    for (s32 i = 0; !p.cancel && R_SUCCEEDED(rc = nsListApplicationRecord(&rec, 1, i, &n)) && n == 1; i++) {
        Title t;
        NsApplicationOccupiedSize raw{};
        if (R_SUCCEEDED(nsCalculateApplicationOccupiedSize(rec.application_id, &raw))) {
            Occupied o[4];
            memcpy(o, &raw, sizeof o);
            for (auto& e : o) {
                u64 sum = e.app + e.patch + e.dlc;
                if (e.storage == NcmStorageId_SdCard) t.app = e.app, t.patch = e.patch, t.dlc = e.dlc, t.size = sum;
                else if (e.storage == NcmStorageId_BuiltInUser) t.internal = sum;
            }
        }
        if (!t.size && !t.internal) continue; // cartouche ou jeu archivé
        u64 got = 0;
        memset(&ctl->nacp, 0, sizeof ctl->nacp);
        if (R_SUCCEEDED(nsGetApplicationControlData(NsApplicationControlSource_Storage, rec.application_id, ctl.get(), sizeof *ctl, &got)) && got >= sizeof(NacpStruct)) {
            unpackTitles(ctl->nacp);
            NacpLanguageEntry* e = nullptr;
            if (R_SUCCEEDED(nacpGetLanguageEntry(&ctl->nacp, &e)) && e) t.name.assign(e->name, strnlen(e->name, sizeof e->name));
        }
        if (got > sizeof(NacpStruct)) decodeImage(ctl->icon, got - sizeof(NacpStruct), 128, 128, t.icon);
        if (t.name.empty()) {
            char id[32];
            snprintf(id, sizeof id, "%016lX", rec.application_id);
            t.name = trf("Titre {}", {id});
        }
        t.id = rec.application_id;
        out.push_back(t);
    }
    nsExit();
    return R_FAILED(rc) && out.empty() ? tr("La liste des jeux n'a pas pu être lue.") : "";
}

bool askText(const std::string& title, const std::string& initial, std::string& out) {
    SwkbdConfig k;
    if (R_FAILED(swkbdCreate(&k, 0))) return false;
    swkbdConfigMakePresetDefault(&k);
    swkbdConfigSetHeaderText(&k, title.c_str());
    swkbdConfigSetInitialText(&k, initial.c_str());
    swkbdConfigSetStringLenMax(&k, 200);
    swkbdConfigSetReturnButtonFlag(&k, 0);
    char buf[1024] = {};
    Result rc = swkbdShow(&k, buf, sizeof buf);
    swkbdClose(&k);
    if (R_SUCCEEDED(rc)) out = buf;
    return R_SUCCEEDED(rc);
}

static unsigned mapButtons(u64 k) {
    static const std::pair<u64, unsigned> M[] = {
        {HidNpadButton_A, A}, {HidNpadButton_B, B}, {HidNpadButton_X, X}, {HidNpadButton_Y, Y},
        {HidNpadButton_L, L}, {HidNpadButton_R, R}, {HidNpadButton_ZL, ZL}, {HidNpadButton_ZR, ZR},
        {HidNpadButton_AnyUp, UP}, {HidNpadButton_AnyDown, DOWN}, {HidNpadButton_AnyLeft, LEFT}, {HidNpadButton_AnyRight, RIGHT},
        {HidNpadButton_Plus, PLUS}, {HidNpadButton_Minus, MINUS}};
    unsigned r = 0;
    for (auto& [n, b] : M) if (k & n) r |= b;
    return r;
}

// Français ou espagnol si la console l'est, anglais sinon.
static void readLanguage() {
    lang = EN;
    if (R_FAILED(setInitialize())) return;
    u64 code; SetLanguage l;
    if (R_SUCCEEDED(setGetSystemLanguage(&code)) && R_SUCCEEDED(setMakeLanguage(code, &l)))
        lang = l == SetLanguage_FR || l == SetLanguage_FRCA ? FR : l == SetLanguage_ES || l == SetLanguage_ES419 ? ES : EN;
    setExit();
}

int main(int, char**) {
    readLanguage();
    plInitialize(PlServiceType_User);
    romfsInit();
    loadFaces();
    SDL_Init(SDL_INIT_VIDEO);
    TTF_Init();
    SDL_SetHint(SDL_HINT_RENDER_SCALE_QUALITY, "1");
    SDL_Window* win = SDL_CreateWindow("StorageNX", 0, 0, 1280, 720, 0);
    ren = SDL_CreateRenderer(win, -1, SDL_RENDERER_ACCELERATED | SDL_RENDERER_PRESENTVSYNC);
    SDL_SetRenderDrawBlendMode(ren, SDL_BLENDMODE_BLEND);
    padConfigureInput(1, HidNpadStyleSet_NpadStandard);
    PadState pad;
    padInitializeDefault(&pad);
    hidInitializeTouchScreen();
    appletLockExit(); // laisse le temps d'annuler proprement une copie en cours

    if (ren) {
        App app;
        const unsigned REPEAT = UP | DOWN | LEFT | RIGHT | ZL | ZR;
        u64 nextRepeat = 0, lastDraw = 0;
        bool dirty = true, awake = false, touched = false;
        int tx = 0, ty = 0;
        while (appletMainLoop() && !app.quit) {
            SDL_Event e;
            while (SDL_PollEvent(&e)) if (e.type == SDL_QUIT) app.quit = true;
            padUpdate(&pad);
            unsigned down = mapButtons(padGetButtonsDown(&pad)), held = mapButtons(padGetButtons(&pad)) & REPEAT;
            u64 now = SDL_GetTicks64();
            if (down) nextRepeat = now + 350;
            else if (held && now >= nextRepeat) down = held, nextRepeat = now + 70;
            if (down) app.input(down), dirty = true;
            HidTouchScreenState ts{};
            bool touch = hidGetTouchScreenStates(&ts, 1) && ts.count > 0;
            if (touch) tx = ts.touches[0].x, ty = ts.touches[0].y;
            if (touch || touched) app.touch(touch, tx, ty), dirty = true;
            touched = touch;
            if (app.opRunning() != awake) awake = !awake, appletSetMediaPlaybackState(awake); // pas de veille pendant une copie
            // Le dernier passage après la fin du travail est couvert par le rafraîchissement lent.
            if (dirty || now - lastDraw > (app.working() ? 100 : 500)) {
                app.tick();
                if (cache.size() > 400) { for (auto& c : cache) SDL_DestroyTexture(c.second.t); cache.clear(); }
                app.draw();
                SDL_RenderPresent(ren);
                lastDraw = now;
                dirty = app.animating;
            } else SDL_Delay(8);
        }
        appletSetMediaPlaybackState(false);
    }
    for (auto& c : cache) SDL_DestroyTexture(c.second.t);
    for (auto& d : discs) SDL_DestroyTexture(d.second);
    for (auto& f : fonts) if (f.second) TTF_CloseFont(f.second);
    TTF_Quit();
    SDL_Quit();
    plExit();
    romfsExit();
    appletUnlockExit();
    return 0;
}
