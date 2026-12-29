// Tests sur Mac : opérations, puis parcours complets dans l'interface. usage : test <dossier vide> <dossier des images>
#include "../../source/app.hpp"
#include "../ops.hpp"
#include "lang.hpp"
#include "gfx_mac.hpp"
#include <fstream>
#include <unistd.h>

static const uint64_t GB = 1ull << 30, MB = 1ull << 20;
std::string loadGames(std::vector<Title>& out, fsx::Progress&) {
    auto add = [&](const char* n, uint64_t a, uint64_t p, uint64_t d, uint64_t in = 0) {
        Title t; t.name = n; t.app = a; t.patch = p; t.dlc = d; t.size = a + p + d; t.internal = in;
        t.icon = {2, 2, {}};
        for (int i = 0; i < 4; i++) for (unsigned c : {40u + 45 * i, 90u + (unsigned)out.size() * 35, 200u - 40 * i, 255u}) t.icon.rgba.push_back(c);
        t.id = out.size() + 1;
        out.push_back(t);
    };
    add("Jeu de course exemple", 7 * GB, 900 * MB, 4 * GB);
    add("Grande aventure exemple", 14 * GB, 2 * GB, 3 * GB);
    add("Petit jeu de puzzle", 310 * MB, 0, 0);
    add("ポケットの冒険", 6 * GB, 120 * MB, 0);
    add("Jeu sur la console", 0, 0, 0, 5 * GB);
    return "";
}
static std::vector<Installed> installed; // contenu du jeu ouvert ; « refuse » simule un échec
static bool refuse = false;
std::string loadContents(uint64_t app, std::vector<Installed>& out) { if (app == 2) out = installed; return ""; }
std::string uninstall(uint64_t, const Installed& i) {
    if (refuse) return "refus";
    std::erase_if(installed, [&](auto& x) { return x.id == i.id; });
    return "";
}
static std::vector<uint64_t> gamesGone; // jeux supprimés ; « locked » simule un jeu ouvert
static uint64_t locked = 0;
std::string uninstallGame(uint64_t app) { if (app == locked) return "refus"; gamesGone.push_back(app); return ""; }
// Panne simulée à l'appel n° failAt : l'état final doit être cohérent.
struct FakeRegistry : Registry {
    int calls = 0, failAt, failTo;
    bool entry = true, record = true, listed = true, files = true;
    FakeRegistry(int a, int b) : failAt(a), failTo(b) {}
    bool step() { calls++; return calls < failAt || calls > failTo; }
    bool removeEntry() override { if (!step()) return false; entry = false; return true; }
    bool restoreEntry() override { if (!step()) return false; entry = true; return true; }
    bool dropRecord() override { if (!step()) return false; record = false; return true; }
    bool pushRecord(bool w) override { if (!step()) return false; record = true; listed = w; return true; }
    bool deleteFiles() override { if (!step()) return false; files = false; return true; }
    void refresh() override {}
};
static void transactions(Ops& o) {
    bool ok = true;
    for (int i = 0; i <= 5; i++) { // une seule panne : tout est fait, ou tout est comme avant
        FakeRegistry r(i, i);
        auto e = removeInstalled(r);
        bool intact = r.entry && r.record && r.listed && r.files, gone = !r.entry && r.record && !r.listed;
        ok &= e == Removal::DONE ? gone && !r.files : e == Removal::FILES_LEFT ? gone && r.files && i == 4 : e == Removal::UNCHANGED && intact && i >= 1 && i <= 3;
    }
    o.check(ok, "contenu d'un jeu : une panne ne laisse jamais un etat incoherent");
    ok = true;
    for (int i = 1; i <= 3; i++) { // pannes en série : signalées, et les fichiers restent
        FakeRegistry r(i, 99);
        ok &= removeInstalled(r) == Removal::BROKEN && r.files;
    }
    o.check(ok, "contenu d'un jeu : panne totale signalee, fichiers gardes");
}
namespace fsx { extern u64 testTotal, testUsed; extern bool testHide; }
static std::string typed; // ce que « tape » l'utilisateur ; vide = annuler
bool askText(const std::string&, const std::string&, std::string& out) { out = typed; return !typed.empty(); }

static void sparse(const std::string& p, uint64_t n) { // grande taille annoncée, presque rien sur le disque
    std::string r = fsx::root + p;
    for (size_t i = fsx::root.size() + 1; (i = r.find('/', i)) != std::string::npos; i++) mkdir(r.substr(0, i).c_str(), 0777);
    int f = ::open(r.c_str(), O_CREAT | O_WRONLY, 0644);
    if (f < 0 || ftruncate(f, n)) abort();
    close(f);
}
static void settle(App& a) {
    for (int i = 0; i < 1000 && a.working(); i++) usleep(5000);
    a.tick();
    do a.draw(); while (a.animating);
}
static void press(App& a, std::initializer_list<unsigned> bs) { for (unsigned b : bs) { a.input(b); settle(a); } }

static void menu(App& a, const std::string& label, unsigned key = X) { // ouvre le menu et choisit par nom
    press(a, {key});
    auto v = a.menuLabels();
    size_t want = 0;
    while (want < v.size() && v[want].rfind(label, 0)) want++;
    if (want == v.size()) { printf("absent du menu : %s\n", label.c_str()); return; }
    while (a.menuIndex() != (int)want) press(a, {DOWN});
    press(a, {A});
}
static void tap(App& a, int x, int y) { a.touch(true, x, y); a.touch(false, x, y); settle(a); }
static void drag(App& a, int x, int y0, int y1) {
    a.touch(true, x, y0); a.touch(true, x, (y0 + y1) / 2); a.touch(true, x, y1); a.touch(false, x, y1); settle(a);
}
static bool go(App& a, const std::string& name) {
    for (int i = 0; i < 40 && a.selected() != name; i++) press(a, {DOWN});
    if (a.selected() != name) printf("introuvable a l'ecran : %s\n", name.c_str());
    return a.selected() == name;
}

int main(int, char** v) {
    fsx::root = v[1];
    std::string shots = std::string(v[2]) + "/";
    Ops o;
    o.check(trn(0, "{} élément", "{} éléments") == "0 élément" && trf("{} sur {}", {"a{}", "b"}) == "a{} sur b", "textes : accord et noms avec accolades");
    transactions(o);
    if (o.begin()) { o.base(); o.extras(); o.end(); }
    {   // Comme sur la console, qui ne liste pas les noms accentués.
        fsx::testHide = true;
        for (const char* d : {"", "/a", "/a/sous", "/a/été vide", "/outils", "/outils/Été à la mer"}) Ops::dir(std::string("/cache") + d);
        Ops::put("/cache/a/sous/été ポケ.txt", 10, 1);
        fsx::Progress p;
        o.check(fsx::removeTree("/cache", p).find("accents") != std::string::npos && Ops::there("/cache/a/sous/été ポケ.txt"), "noms caches : dossier garde et explique");
        fsx::testHide = false; fsx::removeTree("/cache", p); fsx::testHide = true;
        if (o.begin()) { o.base(); o.extras(); o.end(); }
        fsx::testHide = false;
        std::vector<Found> f;
        Ops::dir("/accents"); Ops::dir("/accents/Été à la mer");
        o.check(searchName("ETE A LA", p, f, "/accents").empty() && f.size() == 1, "rechercher sans accents ni majuscules");
        fsx::removeTree("/accents", p);
    }

    // Noms de homebrew lus dans un vrai NRO, s'il est fourni.
    if (v[3]) {
        std::string cmd = std::string("mkdir -p '") + v[1] + "/switch/StorageNX' && cp '" + v[3] + "' '" + v[1] + "/switch/StorageNX/StorageNX.nro'";
        o.check(!system(cmd.c_str()) && nroName("/switch/StorageNX/StorageNX.nro") == "StorageNX", "lire le nom dans un vrai .nro");
    }
    sparse("/Nintendo/Contents/registered/a.nca", 38 * GB);
    sparse("/emuMMC/SD00/00", 29 * GB);
    sparse("/roms/snes/un nom de fichier vraiment très très long pour vérifier que la fin reste lisible à l'écran (Europe).sfc", 3 * MB);
    sparse("/roms/psx/jeu.chd", 11 * GB);
    sparse("/retroarch/cores/x.nro", 900 * MB);
    sparse("/switch/lecteur/lecteur.nro", 142 * MB);
    sparse("/switch/outil.nro", 5 * MB);
    sparse("/atmosphere/package3", 8 * MB);
    sparse("/bootloader/hekate_ipl.ini", 2048);
    sparse("/Videos/vacances.mp4", 4 * GB + 300 * MB);
    sparse("/hbmenu.nro", 300 * 1024);
    sparse("/notes.txt", 812);
    { // contenus d'essai
        auto file = [&](const std::string& p, const std::string& c) { sparse(p, 0); FILE* f = fopen((fsx::root + p).c_str(), "wb"); fwrite(c.data(), 1, c.size(), f); fclose(f); };
        file("/Videos/.DS_Store", "x");
        file("/Videos/._film.mp4", std::string("\0\5\x16\7\0\2", 6));
        file("/atmosphere/crash_reports/01.log", "crash");
        mkdir((fsx::root + "/ancien").c_str(), 0777); mkdir((fsx::root + "/ancien/vide").c_str(), 0777);
        std::string t = "\xEF\xBB\xBF" "Notice d'essai\r\n\r\nAccents UTF-8 : été, œuvre, ポケット\nAccents Windows : \xE9t\xE9\n\tTabulation\n";
        t += "Une ligne très longue : " + std::string(60, 'x') + " " + [] { std::string r; for (int i = 0; i < 60; i++) r += "mot" + std::to_string(i) + " "; return r; }() + "\n" + std::string(3000, 'W') + "\n";
        for (int i = 1; i < 200; i++) t += "Ligne " + std::to_string(i) + "\n";
        file("/LISEZ.txt", t);
        file("/photo.png", std::string((const char*)PNG_TEST, sizeof PNG_TEST));
        sparse("/photos/sauvegarde/x", 0); unlink((fsx::root + "/photos/sauvegarde/x").c_str());
        for (const char* c : {"/photos/a.raw", "/photos/sauvegarde/a.raw", "/photos/sauvegarde/copie.raw"}) Ops::put(c, 3 * MB, 4);
        Ops::put("/photos/autre.raw", 3 * MB, 6);
        for (int i = 10; i < 60; i++) sparse("/beaucoup/partie " + std::to_string(i) + ".zip", i * MB);
    }
    fsx::testTotal = 119 * GB; fsx::testUsed = 87 * GB;
    {
        App a;
        settle(a);
        go(a, "roms"); savePng(shots + "fichiers.png");
        go(a, "notes.txt"); press(a, {X}); savePng(shots + "menu.png"); press(a, {B});
        menu(a, "Copier");
        go(a, "Videos"); press(a, {A}); menu(a, "Coller");
        o.check(Ops::same("/notes.txt", "/Videos/notes.txt"), "interface : copier puis coller");
        menu(a, "Coller");
        o.check(Ops::there("/Videos/notes (2).txt"), "interface : recoller garde les deux");
        go(a, "notes.txt"); press(a, {Y});
        go(a, "notes (2).txt"); press(a, {Y}); menu(a, "Déplacer"); press(a, {B});
        go(a, "roms"); press(a, {A}); menu(a, "Coller"); savePng(shots + "colle.png");
        o.check(Ops::there("/roms/notes.txt") && Ops::there("/roms/notes (2).txt") && !Ops::there("/Videos/notes.txt")
                && !Ops::there("/Videos/notes (2).txt") && Ops::there("/Videos/vacances.mp4"), "interface : selection multiple et deplacer");
        go(a, "notes.txt"); menu(a, "Supprimer"); savePng(shots + "supprimer.png");
        press(a, {B});
        o.check(Ops::there("/roms/notes.txt"), "interface : annuler ne supprime rien");
        menu(a, "Supprimer"); press(a, {A});
        o.check(!Ops::there("/roms/notes.txt") && Ops::there("/roms/notes (2).txt") && Ops::there("/roms/snes"), "interface : confirmer supprime un seul element");

        typed = "Nouveautés"; menu(a, "Nouveau dossier"); savePng(shots + "accents.png");
        o.check(!Ops::there("/roms/Nouveautés"), "interface : refuser un nom accentue");
        typed = "Nouveau"; menu(a, "Nouveau dossier");
        o.check(Ops::there("/roms/Nouveau") && a.selected() == "Nouveau", "interface : nouveau dossier");
        go(a, "notes (2).txt"); typed = "a/b"; menu(a, "Renommer");
        o.check(Ops::there("/roms/notes (2).txt"), "interface : nom interdit refuse");
        typed = ""; menu(a, "Renommer");
        typed = "mes notes.txt"; menu(a, "Renommer");
        o.check(Ops::there("/roms/mes notes.txt") && !Ops::there("/roms/notes (2).txt") && a.selected() == "mes notes.txt", "interface : renommer");

        go(a, "Nouveau"); menu(a, "Supprimer"); press(a, {A});
        press(a, {B}); go(a, "Nintendo");
        menu(a, "Supprimer"); press(a, {A, A}); savePng(shots + "danger.png");
        o.check(Ops::there("/Nintendo/Contents/registered/a.nca"), "interface : A ne supprime pas un dossier systeme");
        press(a, {B}); typed = "x"; menu(a, "Renommer"); press(a, {A});
        o.check(Ops::there("/Nintendo") && !Ops::there("/x"), "interface : renommer un dossier systeme se confirme");
        press(a, {B}); go(a, "roms"); menu(a, "Copier"); press(a, {A}); menu(a, "Coller"); savePng(shots + "soi.png");
        o.check(!Ops::there("/roms/roms") && Ops::there("/roms/psx/jeu.chd"), "interface : refuser un dossier dans lui-meme");
        press(a, {B});

        go(a, "LISEZ.txt"); press(a, {A}); savePng(shots + "texte.png"); press(a, {RIGHT, RIGHT, UP, B});
        go(a, "photo.png"); press(a, {A}); savePng(shots + "image.png"); press(a, {B});
        go(a, "hbmenu.nro"); press(a, {A});
        press(a, {R}); savePng(shots + "jeux.png");
        installed = {{Installed::UPDATE, 0x800, 131072, true, 2 * GB}, {Installed::DLC, 0x1001, 0, true, 1 * GB}, {Installed::DLC, 0x1002, 0, false, 2 * GB}};
        auto pick = [&](const char* n) { for (int i = 0; i < 9 && a.selected() != n; i++) press(a, {DOWN}); };
        pick("Jeu de course exemple"); press(a, {A});
        o.check(!a.contentCount() && a.selected() == "Jeu de course exemple", "jeux : aucun contenu a supprimer");
        pick("Grande aventure exemple"); press(a, {A}); savePng(shots + "contenu.png");
        o.check(a.contentCount() == 3 && a.selected() == "Mise à jour v131072", "jeux : mises a jour et DLC");
        press(a, {DOWN, A}); savePng(shots + "contenu-confirmer.png"); press(a, {A, B});
        o.check(installed.size() == 3, "jeux : A et B ne suppriment pas un DLC");
        refuse = true; press(a, {A, X}); refuse = false;
        o.check(a.contentCount() == 3 && installed.size() == 3, "jeux : echec de suppression, liste intacte");
        press(a, {A, X}); savePng(shots + "contenu-apres.png");
        o.check(a.contentCount() == 2 && installed.size() == 2 && installed[0].id == 0x800 && installed[1].id == 0x1002, "jeux : supprimer un seul DLC");
        press(a, {B}); o.check(!a.contentCount() && a.selected() == "Grande aventure exemple", "jeux : retour a la liste");
        press(a, {A, A, X, A, X});
        o.check(installed.empty() && !a.contentCount() && a.selected() == "Grande aventure exemple", "jeux : plus aucun contenu, retour a la liste");
        press(a, {R}); savePng(shots + "homebrews.png");

        press(a, {R}); savePng(shots + "outils.png");
        typed = "zzz"; press(a, {A});
        o.check(a.resultCount() == 0, "interface : recherche sans resultat");
        typed = "VACANCES"; press(a, {A}); savePng(shots + "recherche.png");
        o.check(a.resultCount() == 1 && a.selected() == "/Videos/vacances.mp4", "interface : rechercher");
        press(a, {A});
        o.check(a.selected() == "vacances.mp4", "interface : ouvrir le resultat dans les fichiers");
        press(a, {L, B, DOWN, A}); savePng(shots + "gros.png");
        o.check(a.selected() == "/roms/psx/jeu.chd" && a.resultCount() > 50 && a.resultCount() <= 100, "interface : plus gros fichiers, sans Nintendo ni emuMMC");
        press(a, {DOWN, A});
        o.check(a.selected() == "vacances.mp4", "interface : ouvrir le dossier d'un gros fichier");
        press(a, {L, B}); savePng(shots + "outils-gros.png");
        press(a, {DOWN, A}); savePng(shots + "nettoyage.png");
        size_t junk = a.resultCount();
        menu(a, "Supprimer"); savePng(shots + "nettoyage-confirmer.png"); press(a, {A});
        o.check(junk == 4 && !Ops::there("/Videos/.DS_Store") && !Ops::there("/Videos/._film.mp4") && !Ops::there("/atmosphere/crash_reports")
                && Ops::there("/ancien/vide") && Ops::there("/Videos/vacances.mp4") && a.resultCount() == 1, "interface : nettoyer, dossiers vides non coches d'office");
        menu(a, "Supprimer"); press(a, {A});
        o.check(!Ops::there("/ancien") && a.resultCount() == 0, "interface : nettoyer un dossier vide");
        press(a, {DOWN, A}); menu(a, "Garder"); savePng(shots + "doublons.png");
        o.check(a.resultCount() == 3, "interface : doublons");
        menu(a, "Supprimer"); press(a, {A});
        int left = Ops::there("/photos/a.raw") + Ops::there("/photos/sauvegarde/a.raw") + Ops::there("/photos/sauvegarde/copie.raw");
        o.check(left == 1 && Ops::there("/photos/a.raw"), "interface : garder un seul exemplaire");
        for (const char* c : {"/photos/b.raw", "/photos/c.raw"}) Ops::put(c, 2 * MB, 5);
        press(a, {A}); menu(a, "Tout"); menu(a, "Supprimer"); savePng(shots + "doublons-tous.png"); press(a, {A, B});
        o.check(Ops::there("/photos/b.raw") && Ops::there("/photos/c.raw"), "interface : A ne supprime pas tous les exemplaires");
        press(a, {B});

        for (int i = 0; i < 1100; i++) sparse("/masse/" + std::to_string(i) + ".dat", 20 * MB + i);
        press(a, {UP, UP, A});
        o.check(a.resultCount() == 100 && a.selected() == "/roms/psx/jeu.chd", "interface : limite a 100 parmi plus de 1000");
        press(a, {B});
        // Tri et filtre du classement : les plus gros de chaque type, même au-delà des 100 premiers.
        press(a, {A}); menu(a, "Textes", MINUS); savePng(shots + "tri.png"); press(a, {B});
        o.check(a.selected() == "/LISEZ.txt" && a.resultCount() >= 2, "filtre : textes parmi plus de 1000 gros fichiers");
        menu(a, "Vidéos", MINUS); press(a, {B}); savePng(shots + "gros-videos.png");
        o.check(a.resultCount() == 1 && a.selected() == "/Videos/vacances.mp4", "filtre : videos");
        menu(a, "Images", MINUS); press(a, {B});
        o.check(a.resultCount() == 1 && a.selected() == "/photo.png", "filtre : images");
        menu(a, "Tous", MINUS); press(a, {B}); menu(a, "Nom", MINUS); press(a, {B});
        o.check(a.resultCount() == 100 && a.selected() != "/roms/psx/jeu.chd", "tri : resultats par nom");
        press(a, {B});
        // Dans Fichiers : le filtre garde les dossiers, « tout sélectionner » ne les prend pas.
        press(a, {R, B, B, B});
        mkdir((fsx::root + "/filtre").c_str(), 0777); mkdir((fsx::root + "/filtre/dossier").c_str(), 0777);
        for (const char* n : {"a.png", "b.jpg", "c.txt"}) sparse(std::string("/filtre/") + n, n[0] * 10);
        press(a, {MINUS, B}); menu(a, "Nom", MINUS); press(a, {B});
        while (a.selected() != "Videos" && a.selected() != "filtre") press(a, {DOWN});
        go(a, "filtre"); press(a, {A}); menu(a, "Images", MINUS); press(a, {B}); savePng(shots + "filtre-fichiers.png");
        menu(a, "Sélectionner tous"); menu(a, "Supprimer"); press(a, {A});
        o.check(!Ops::there("/filtre/a.png") && !Ops::there("/filtre/b.jpg") && Ops::there("/filtre/c.txt") && Ops::there("/filtre/dossier"), "filtre : tout selectionner epargne les dossiers et les fichiers caches");
        menu(a, "Tous", MINUS); press(a, {B});
        menu(a, "Taille", MINUS); press(a, {B});
        o.check(a.selected() == "c.txt" || a.selected() == "dossier", "filtre : retour a tous les fichiers");
        press(a, {R, LEFT, DOWN, DOWN}); std::string third = a.selected(); menu(a, "Nom", MINUS); press(a, {B, LEFT, DOWN, DOWN});
        o.check(third == "ポケットの冒険" && a.selected() == "Jeu sur la console", "tri : jeux par nom"); savePng(shots + "jeux-nom.png");
        menu(a, "Taille", MINUS); press(a, {B, R, R, UP});
        press(a, {DOWN});
        // Pendant le travail : la barre ne recule pas dans une étape, les deux étapes s'affichent, B annule.
        for (int i = 0; i < 1500; i++) mkdir((fsx::root + "/masse/d" + std::to_string(i)).c_str(), 0777);
        sparse("/masse/gros1.iso", 3 * GB); sparse("/masse/gros2.iso", 3 * GB);
        press(a, {DOWN, DOWN});
        auto follow = [&](const char* step, const std::string& png, double until) {
            bool seen = false, back = false; double last = 0;
            for (int i = 0; i < 20000 && a.opRunning(); i++, usleep(500)) {
                std::string s = a.stepText(); double v = a.stepPart();
                if (s.find(step) == std::string::npos || s != a.stepText()) continue;
                seen = true; back |= v < last; last = v;
                if (v > until) { a.draw(); savePng(png); break; }
            }
            return seen && !back;
        };
        a.input(A);
        bool one = follow("Étape 1 sur 2", shots + "etape1.png", 0.3), two = follow("Étape 2 sur 2", shots + "etape2.png", 0.35);
        a.input(B); settle(a);
        o.check(one && two && !a.opRunning() && a.selected().empty(), "interface : etapes des doublons, puis annuler");
        // Tactile : onglet, choisir puis ouvrir, fil d'Ariane, défilement.
        tap(a, 130, 178);
        while (a.selected() != "Nintendo") press(a, {B, LEFT, LEFT});
        tap(a, 700, 144 + 44); std::string first = a.selected();
        tap(a, 700, 144 + 44); std::string in = a.selected();
        o.check(first == "emuMMC" && in == "SD00", "tactile : choisir puis ouvrir");
        tap(a, 350, 96);
        o.check(a.selected() == "Nintendo" || a.selected() == "emuMMC", "tactile : fil d'Ariane");
        press(a, {LEFT, LEFT}); go(a, "beaucoup"); press(a, {A}); std::string before = a.selected();
        drag(a, 700, 600, 200); savePng(shots + "longue-liste.png");
        o.check(a.selected() != before && !a.quit, "tactile : faire defiler");
        tap(a, 1180, 680);
        o.check(a.quit, "tactile : bouton quitter");
    }
    // Mêmes écrans en anglais et en espagnol.
    for (Lang l : {EN, ES}) {
        lang = l;
        const std::string pre = shots + (l == EN ? "en-" : "es-");
        App a; settle(a);
        go(a, "Videos"); savePng(pre + "fichiers.png");
        press(a, {X}); savePng(pre + "menu.png"); press(a, {B});
        menu(a, tr("Copier")); savePng(pre + "copier.png");
        go(a, "Nintendo"); menu(a, tr("Supprimer")); savePng(pre + "danger.png"); press(a, {A});
        o.check(Ops::there("/Nintendo") && !strcmp(tr("Supprimer"), l == EN ? "Delete" : "Eliminar"), "langue : suppression protegee");
        press(a, {B, R}); savePng(pre + "jeux.png");
        installed = {{Installed::UPDATE, 0x800, 131072, true, 2 * GB}, {Installed::DLC, 0x1001, 0, false, 1 * GB}};
        while (a.selected() != "Grande aventure exemple") press(a, {DOWN});
        press(a, {A, A}); savePng(pre + "contenu.png"); press(a, {B, B});
        press(a, {R}); savePng(pre + "homebrews.png");
        press(a, {R}); savePng(pre + "outils.png");
        typed = "vacances"; press(a, {A}); savePng(pre + "recherche.png"); press(a, {B, DOWN, A}); savePng(pre + "gros.png");
        menu(a, tr("Vidéos et musique"), MINUS); savePng(pre + "tri.png"); press(a, {B, B, DOWN, A}); savePng(pre + "nettoyage.png");
        o.check(human(1536) == (l == EN ? "1.5 KB" : "1,5 KB"), "langue : unites et decimales");
    }
    lang = FR;
    {   // Sélection multiple : jeux entiers, contenus d'un jeu, homebrews.
        for (const char* n : {"Alpha", "Beta", "Gamma", "StorageNX"}) sparse(std::string("/switch/") + n + "/" + n + ".nro", 5 * MB);
        App a; settle(a); press(a, {R});
        auto pick = [&](const std::string& n) { for (int i = 0; i < 20 && a.selected() != n; i++) press(a, {DOWN}); return a.selected() == n; };
        auto labels = [&] { press(a, {X}); auto v = a.menuLabels(); press(a, {B}); return v; };
        o.check(labels().size() == 2, "selection : menu des jeux");
        pick("Jeu de course exemple"); press(a, {Y}); pick("Petit jeu de puzzle"); press(a, {Y}); savePng(shots + "multi-jeux.png");
        menu(a, "Supprimer"); savePng(shots + "multi-jeux-confirmer.png"); press(a, {A, B});
        o.check(gamesGone.empty(), "selection : A et B ne suppriment aucun jeu");
        locked = 3; menu(a, "Supprimer"); press(a, {X}); locked = 0; savePng(shots + "multi-jeux-erreur.png");
        o.check(gamesGone == std::vector<uint64_t>{1} && pick("Petit jeu de puzzle") && !pick("Jeu de course exemple"), "selection : une erreur arrete la suite, la liste reste juste");
        gamesGone.clear();
        pick("Petit jeu de puzzle"); press(a, {Y}); pick("Jeu sur la console"); press(a, {Y});
        menu(a, "Supprimer"); press(a, {X});
        o.check(gamesGone.size() == 2 && !pick("Petit jeu de puzzle") && !pick("Jeu sur la console") && pick("Grande aventure exemple"), "selection : supprimer plusieurs jeux");

        installed = {{Installed::UPDATE, 0x800, 131072, true, 2 * GB}, {Installed::DLC, 0x1001, 0, true, 1 * GB}, {Installed::DLC, 0x1002, 0, false, 2 * GB}};
        press(a, {A, DOWN, Y, Y}); savePng(shots + "multi-dlc.png"); press(a, {A}); savePng(shots + "multi-dlc-confirmer.png"); press(a, {X});
        o.check(installed.size() == 1 && installed[0].id == 0x800 && a.contentCount() == 1, "selection : supprimer plusieurs DLC, garder la mise a jour");
        menu(a, "Tout"); menu(a, "Supprimer"); press(a, {X});
        o.check(installed.empty() && !a.contentCount(), "selection : tout supprimer dans un jeu");
        gamesGone.clear(); menu(a, "Tout"); menu(a, "Supprimer"); press(a, {X}); savePng(shots + "multi-aucun-jeu.png"); press(a, {A, Y, X, MINUS, B});
        o.check(gamesGone.size() == 2 && a.selected().empty(), "selection : supprimer tous les jeux");

        press(a, {R});
        o.check(pick("Alpha"), "selection : homebrews lus"); press(a, {Y}); pick("Gamma"); press(a, {Y}); savePng(shots + "multi-homebrews.png");
        menu(a, "Supprimer"); savePng(shots + "multi-homebrews-confirmer.png"); press(a, {B});
        o.check(Ops::there("/switch/Alpha"), "selection : B garde les homebrews");
        menu(a, "Supprimer"); press(a, {A});
        o.check(!Ops::there("/switch/Alpha") && !Ops::there("/switch/Gamma") && Ops::there("/switch/Beta") && !pick("Alpha") && pick("Beta"), "selection : supprimer plusieurs homebrews");
        pick("StorageNX"); menu(a, "Supprimer"); savePng(shots + "multi-soi.png"); press(a, {A});
        o.check(Ops::there("/switch/StorageNX"), "selection : StorageNX demande X");
        press(a, {B}); menu(a, "Tout"); menu(a, "Supprimer"); press(a, {A});
        o.check(Ops::there("/switch/StorageNX") && !Ops::there("/switch/Beta"), "selection : tout, sauf StorageNX");
    }
    {   // Fichiers corrompus : sur une petite carte à part, chaque format intact, coupé, puis modifié.
        std::string card = fsx::root, small = fsx::root + "/mini";
        mkdir(small.c_str(), 0777);
        fsx::root = small;
        using Bytes = std::string;
        auto write = [&](const std::string& p, const Bytes& c) { FILE* f = fopen((fsx::root + p).c_str(), "wb"); if (c.size()) fwrite(c.data(), 1, c.size(), f); fclose(f); };
        auto read = [&](const std::string& p) { Bytes c; FILE* f = fopen((fsx::root + p).c_str(), "rb"); if (!f) return c; char b[4096]; while (size_t n = fread(b, 1, sizeof b, f)) c.append(b, n); fclose(f); return c; };
        auto num = [](uint64_t n, int bytes) { return Bytes((const char*)&n, bytes); };
        auto big = [](uint32_t n) { Bytes b; for (int i = 24; i >= 0; i -= 8) b += (char)(n >> i); return b; };
        Bytes text; for (int i = 0; i < 20000; i++) text += "ligne " + std::to_string(i * 7919) + "\n";
        write("/t.txt", text);
        o.check(!system(("cd '" + small + "' && zip -q a.zip t.txt && zip -q0 b.zip t.txt && bsdtar -a -cf c.7z t.txt").c_str()), "corrompus : preparer les archives");
        std::vector<std::pair<std::string, Bytes>> good = {
            {"a.zip", read("/a.zip")}, {"b.zip", read("/b.zip")}, {"c.7z", read("/c.7z")},
            {"d.png", Bytes((const char*)PNG_TEST, sizeof PNG_TEST)}, {"e.jpg", Bytes((const char*)JPG_TEST, sizeof JPG_TEST)},
            {"f.nsp", "PFS0" + num(1, 4) + num(8, 4) + num(0, 4) + num(0, 8) + num(500, 8) + num(0, 8) + Bytes("jeu.nca\0", 8) + Bytes(500, 'n')},
            {"g.xci", Bytes(0x100, 's') + "HEAD" + Bytes(0x14, 'h') + num(7, 4) + Bytes(0x1000 - 0x11C, 'x')},
            {"h.mp4", big(16) + "ftypisom" + Bytes(4, '\0') + big(108) + "mdat" + Bytes(100, 'v') + big(58) + "moov" + Bytes(50, 'i')},
            {"i.nro", Bytes(16, 'n') + "NRO0" + num(0, 4) + num(600, 4) + num(0, 4) + Bytes(568, 'c')}};
        if (v[3]) { std::ifstream in(v[3], std::ios::binary); good.push_back({"j.nro", Bytes(std::istreambuf_iterator<char>(in), {})}); }
        fsx::Progress p; std::vector<Found> f;
        auto scan = [&] { p.reset(); return findCorrupt(p, f); };
        auto notes = [&](const std::string& what) { return std::count_if(f.begin(), f.end(), [&](auto& x) { return x.note == what; }); };
        for (auto& [n, c] : good) write("/" + n, c);
        write("/vide.txt", ""); write("/save.srm", Bytes(9000, '\0')); write("/._d.png", "Mac"); write("/photo.jpg", good[3].second); write("/inconnu.dat", "abc");
        fsx::makeDir("/Nintendo"); write("/Nintendo/x.png", "casse");
        bool ok = scan().empty() && f.empty();
        for (auto& x : f) printf("  signale a tort : %s (%s)\n", x.path.c_str(), x.note.c_str());
        o.check(ok, "corrompus : aucun fichier intact signale");
        o.check(p.bytes == p.total && p.step == 2 && p.walk > 0.999, "corrompus : progression jusqu'a 100 %");
        for (auto& [n, c] : good) write("/" + n, c.substr(0, c.size() * 3 / 5));
        scan();
        o.check(f.size() == good.size(), "corrompus : tous les fichiers coupes sont trouves");
        if (f.size() != good.size()) for (auto& x : f) printf("  trouve : %s (%s)\n", x.path.c_str(), x.note.c_str());
        for (auto& [n, c] : good) write("/" + n, c);
        for (int i : {0, 1, 3}) { Bytes c = good[i].second; c[c.size() / 2] ^= 0x55; write("/" + good[i].first, c); } // un seul octet
        { Bytes c = good[2].second; c[c.size() - 5] ^= 0x55; write("/c.7z", c); }
        scan();
        o.check(f.size() == 4 && notes("Contenu abîmé") == 4, "corrompus : un seul octet modifie");
        for (auto& [n, c] : good) write("/" + n, Bytes(c.size(), '\0'));
        scan(); bool blank = f.size() == good.size() && notes("Contenu effacé") == (long)good.size();
        for (auto& [n, c] : good) write("/" + n, "");
        scan();
        o.check(blank && f.size() == good.size() && notes("Fichier vide") == (long)good.size(), "corrompus : fichiers effaces ou vides");
        for (auto& [n, c] : good) write("/" + n, c);
        chmod((small + "/t.txt").c_str(), 0); fsx::makeDir("/ferme"); chmod((small + "/ferme").c_str(), 0);
        scan();
        o.check(f.size() == 2 && notes("Fichier illisible") == 1 && notes("Dossier illisible") == 1, "corrompus : illisibles");
        chmod((small + "/t.txt").c_str(), 0644); chmod((small + "/ferme").c_str(), 0755);
        p.reset(); p.cancel = true;
        o.check(!findCorrupt(p, f).empty() && f.empty(), "corrompus : annuler");
        {
            write("/d.png", good[3].second.substr(0, 60)); write("/a.zip", good[0].second.substr(0, 9000));
            App a; settle(a);
            press(a, {L, UP}); savePng(shots + "outils5.png");
            press(a, {A}); savePng(shots + "corrompus.png");
            o.check(a.resultCount() == 2 && a.selected() == "/a.zip", "interface : fichiers corrompus");
            menu(a, "Supprimer"); press(a, {A});
            o.check(!Ops::there("/a.zip") && Ops::there("/d.png") && a.resultCount() == 1, "interface : supprimer un fichier corrompu");
            press(a, {B});
            sparse("/lourd.iso", 40 * GB);
            a.input(A);
            for (int i = 0; i < 20000 && a.opRunning() && a.stepPart() < 0.02; i++) usleep(500);
            a.draw(); savePng(shots + "corrompus-etape.png");
            o.check(a.stepText() == "Étape 2 sur 2 : vérification des fichiers", "interface : etapes de la verification");
            a.input(B); settle(a); savePng(shots + "corrompus-arret.png");
            o.check(!a.opRunning() && a.resultCount() == 1 && a.selected() == "/d.png", "interface : arreter garde ce qui est trouve");
        }
        fsx::root = card;
        p.reset();
        o.check(fsx::removeTree("/mini", p).empty(), "corrompus : ranger");
    }
    {   // Tailles gardées d'une ouverture à l'autre.
        const std::string F = "/switch/StorageNX/sizes.txt";
        auto right = [&](const char* dir) { // la taille enregistrée est la vraie
            fsx::SizeIndex kept, now; fsx::Progress p; uint64_t u, a = 0, b = 1;
            return kept.load(F, u) && kept.complete && kept.get(dir, a) && now.scan(dir, p, b) && a == b;
        };
        { App a; settle(a); menu(a, "Actualiser"); o.check(a.scanned() > 0, "tailles : actualiser relit la carte"); savePng(shots + "actualiser.png"); }
        o.check(right("/roms") && right("/Videos"), "tailles : enregistrees");
        { App a; settle(a); o.check(a.scanned() == 0 && a.selected() == "Nintendo", "tailles : pas de relecture a l'ouverture"); }
        sparse("/roms/ajout.bin", 2 * GB); sparse("/neuf/sous/x.bin", 3 * GB);
        fsx::testUsed += 5 * GB;
        {
            App a; settle(a); settle(a); savePng(shots + "carte-changee.png");
            go(a, "neuf"); go(a, "roms"); press(a, {A}); settle(a);
            o.check(a.scanned() > 0 && a.scanned() < 5, "tailles : seul le nouveau dossier est lu");
            press(a, {B});
        }
        o.check(right("/roms") && right("/neuf"), "tailles : corrigees en ouvrant un dossier");
        sparse("/roms/psx/cache.bin", 1 * GB);
        { App a; settle(a); menu(a, "Actualiser"); }
        o.check(right("/roms/psx") && right("/roms"), "tailles : changement profond vu apres actualisation");
        { App a; settle(a); go(a, "photos"); menu(a, "Copier"); go(a, "neuf"); press(a, {A}); menu(a, "Coller"); go(a, "sous"); menu(a, "Supprimer"); press(a, {A}); }
        o.check(right("/neuf") && !Ops::there("/neuf/sous"), "tailles : suivent les copies et suppressions");
        truncate((fsx::root + F).c_str(), 300);
        { App a; settle(a); o.check(a.scanned() > 0, "tailles : fichier abime, tout est relu"); }
        o.check(right("/neuf"), "tailles : fichier abime remplace");
        { App a; } // quitter aussitôt
        o.check(right("/neuf"), "tailles : quitter aussitot garde les tailles");
        fsx::Progress p;
        fsx::removeTree("/neuf", p); unlink((fsx::root + "/roms/ajout.bin").c_str()); unlink((fsx::root + "/roms/psx/cache.bin").c_str());
        fsx::testUsed -= 5 * GB;
    }
    {   // Un dossier pas encore compté ne change pas la taille de ses parents.
        fsx::SizeIndex x; fsx::Progress p; uint64_t s = 0, t = 0, u = 0;
        sparse("/idx/a", 100); x.scan("/idx", p, s);
        sparse("/idx/new/b", 500); x.forget("/idx/new/b", 500); x.get("/idx", t); x.forget("/idx/a", 900); x.get("/idx", u);
        o.check(s == 100 && t == 100 && u == 0, "tailles : jamais negatives");
        fsx::removeTree("/idx", p);
    }
    {   // Interrompre l'analyse puis la reprendre donne les mêmes tailles.
        fsx::SizeIndex x, y; fsx::Progress p; uint64_t s1 = 0, s2 = 0, t;
        p.cancel = true; x.scan("/", p, t); p.cancel = false;
        x.scan("/roms", p, t); x.scan("/", p, s1); y.scan("/", p, s2);
        o.check(s1 == s2 && s1 > 50 * GB, "analyse reprise apres interruption");
    }
    printf("\n%d passed, %d failed\n", o.passed, o.failed);
    return o.failed != 0;
}
