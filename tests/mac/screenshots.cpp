// Captures d'écran en anglais du README, sur une carte SD fictive. usage : MAIN=screenshots tests/mac/run.sh docs
#include "../../source/app.hpp"
#include "gfx_mac.hpp"
#include "lang.hpp"
#include <fcntl.h>
#include <sys/stat.h>
#include <unistd.h>

static const uint64_t GB = 1ull << 30, MB = 1ull << 20;
std::string loadGames(std::vector<Title>& out, fsx::Progress&) {
    auto add = [&](const char* n, double a, double p, double d) {
        Title t; t.name = n; t.app = a * GB; t.patch = p * GB; t.dlc = d * GB; t.size = t.app + t.patch + t.dlc;
        t.icon = {2, 2, {}};
        for (int i = 0; i < 4; i++) for (unsigned c : {40u + 45 * i, 90u + (unsigned)out.size() * 25, 200u - 40 * i, 255u}) t.icon.rgba.push_back(c);
        t.id = out.size() + 1;
        out.push_back(t);
    };
    add("Sky Harbor", 13.4, 1.8, 2.6); add("Pixel Racers", 6.9, .7, 1.2); add("The Quiet Valley", 5.2, .4, 0);
    add("Tiny Dungeon Club", 1.6, .2, .1); add("Puzzle Garden", .4, 0, 0);
    return "";
}
std::string loadContents(uint64_t, std::vector<Installed>& out) {
    out = {{Installed::UPDATE, 0x800, 458752, true, (uint64_t)(1.8 * GB)}, {Installed::DLC, 0x1001, 0, true, (uint64_t)(1.5 * GB)}, {Installed::DLC, 0x1002, 0, true, (uint64_t)(1.1 * GB)}};
    return "";
}
std::string uninstall(uint64_t, const Installed&) { return ""; }
std::string uninstallGame(uint64_t) { return ""; }
namespace fsx { extern u64 testTotal, testUsed; }
bool askText(const std::string&, const std::string&, std::string&) { return false; }

static void file(const std::string& p, uint64_t n) {
    std::string r = fsx::root + p;
    for (size_t i = fsx::root.size() + 1; (i = r.find('/', i)) != std::string::npos; i++) mkdir(r.substr(0, i).c_str(), 0777);
    int f = open(r.c_str(), O_CREAT | O_WRONLY, 0644);
    if (f < 0 || ftruncate(f, n)) abort();
    close(f);
}
static void press(App& a, std::initializer_list<unsigned> bs) {
    for (unsigned b : bs) {
        a.input(b);
        for (int i = 0; i < 2000 && a.working(); i++) usleep(5000);
        a.tick();
        do a.draw(); while (a.animating);
    }
}

int main(int, char** v) {
    fsx::root = v[1];
    const std::string out = std::string(v[2]) + "/";
    lang = EN;
    file("/Nintendo/Contents/registered/a.nca", 34 * GB);
    file("/emuMMC/SD00/00", 29 * GB);
    file("/roms/psx/Space Pilot.chd", 640 * MB); file("/roms/psx/Comet Courier.chd", 580 * MB);
    file("/roms/gba/Forest Run.gba", 16 * MB); file("/roms/snes/Castle Quest.sfc", 3 * MB);
    file("/Videos/Holidays 2025.mp4", 4300 * MB); file("/Videos/Birthday.mp4", 1900 * MB); file("/Videos/Speedrun.mkv", 2700 * MB);
    file("/backups/sd-backup-march.zip", 5200 * MB); file("/backups/saves.zip", 210 * MB); file("/backups/themes.7z", 88 * MB);
    file("/Music/live-set.flac", 730 * MB); file("/Music/album.zip", 320 * MB);
    file("/Album/2025/capture 01.jpg", 2 * MB); file("/Album/2025/capture 02.jpg", 3 * MB); file("/Album/2025/clip.mp4", 28 * MB);
    file("/switch/retro-player/retro-player.nro", 142 * MB); file("/switch/save-keeper/save-keeper.nro", 9 * MB); file("/switch/theme-studio.nro", 5 * MB);
    file("/atmosphere/package3", 8 * MB); file("/bootloader/hekate_ipl.ini", 2048); file("/hbmenu.nro", 300 << 10);
    // Deux copies d'une même vidéo, pour la fenêtre de progression.
    file("/Videos/copy of Holidays 2025.mp4", 4300 * MB);
    fsx::testTotal = 119 * GB; fsx::testUsed = 87 * GB;

    App a;
    press(a, {DOWN, DOWN, UP, UP});
    while (a.selected() != "Videos") press(a, {DOWN});
    savePng(out + "files.png");
    press(a, {X}); savePng(out + "actions.png"); press(a, {B});
    press(a, {R}); savePng(out + "games.png");
    press(a, {A}); savePng(out + "updates-and-dlc.png"); press(a, {B, Y, Y, UP}); savePng(out + "multi-select.png"); press(a, {UP, Y, Y});
    press(a, {R, R}); savePng(out + "tools.png");
    press(a, {DOWN, A}); savePng(out + "largest-files.png");
    press(a, {MINUS, DOWN, DOWN, DOWN, DOWN}); savePng(out + "sort-and-filter.png");
    press(a, {B, B, DOWN, DOWN});
    a.input(A);
    for (int i = 0; i < 40000 && a.opRunning() && !(a.stepText().find("2 of 2") != std::string::npos && a.stepPart() > 0.4); i++) usleep(500);
    a.draw(); savePng(out + "duplicates.png");
    press(a, {B});
    return 0;
}
