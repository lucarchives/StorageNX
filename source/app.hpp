#pragma once
#include "finder.hpp"
#include "titles.hpp"
#include "uninstall.hpp"
#include <condition_variable>
#include <set>
#include <thread>

enum Btn : unsigned {
    A = 1, B = 2, X = 4, Y = 8, L = 16, R = 32, ZL = 64, ZR = 128,
    UP = 256, DOWN = 512, LEFT = 1024, RIGHT = 2048, PLUS = 4096, MINUS = 8192,
};

std::string human(uint64_t bytes); // "1,5 Go"
// Propre à la plateforme : clavier. Faux si l'utilisateur annule.
bool askText(const std::string& title, const std::string& initial, std::string& out);

class App {
public:
    App();
    ~App();
    void input(unsigned pressed);
    void touch(bool down, int x, int y); // à appeler à chaque image
    void tick();             // récupère l'avancement du travail de fond
    void draw();
    bool working() const { return opBusy || bgBusy; }
    bool opRunning() const { return opBusy; }
    bool animating = false;  // le curseur glisse : redessiner tout de suite
    bool quit = false;

    // Lecture de l'état, pour les tests
    std::string selected() const;
    std::vector<std::string> menuLabels() const;
    int menuIndex() const { return menuSel; }
    size_t scanned() const { return bg.files; } // fichiers lus pour les tailles
    std::string stepText() const; // étape en cours d'un outil
    double stepPart() const; // avancement de cette étape, de 0 à 1
    size_t resultCount() const { return found.size(); }
    size_t contentCount() const { return showContents ? contents.size() : 0; }

private:
    enum Tab { FILES, GAMES, HOMEBREW, TOOLS };
    enum Modal { NONE, MENU, SORT, CONFIRM, VIEWER };
    enum Kind { DELETE, COPY, MOVE, RENAME, MKDIR, VIEW, CONTENTS, UNINSTALL, SEARCH, BIG, JUNK, DUPES, CORRUPT };
    static const int TOOL_COUNT = CORRUPT - SEARCH + 1;
    enum Act { DO_OPEN, DO_COPY, DO_CUT, DO_PASTE, DO_RENAME, DO_MKDIR, DO_KEEP1, DO_DELETE, DO_ALL, DO_REFRESH };
    enum ZoneKind { Z_BTN, Z_TAB, Z_ROW, Z_MARK, Z_MENU, Z_CRUMB };
    struct Target { uint64_t app; std::string name; bool whole; Installed item; }; // à désinstaller ; whole : le jeu entier
    struct Op { Kind kind; std::vector<std::string> paths; std::string arg; uint64_t app = 0; std::vector<Target> what{}; }; // arg : destination, nom ou recherche
    struct Row { std::string name; bool dir; uint64_t size; bool known; };
    struct Item { std::string label; Act act; bool on = true; };
    struct Choice { std::string label; bool filter; int value; bool on; }; // fenêtre de tri
    struct Zone { int x, y, w, h; ZoneKind kind; int v; };

    // Interface (fil principal)
    Tab tab = FILES;
    Modal modal = NONE;
    std::string cwd = "/";
    std::vector<Row> rows;
    std::vector<Title> games, homes;
    std::vector<Installed> contents; // mises à jour et DLC du jeu ouvert
    bool showContents = false;
    int gameSel = 0; // jeu ouvert
    std::vector<Found> foundAll, found; // tout, et ce que le filtre laisse voir
    size_t bigLimit = BIG_MAX;
    Kind foundKind = SEARCH;
    bool showFound = false; // onglet Outils : résultats au lieu des outils
    std::string query;
    int sel[4] = {}, scroll[4] = {}, menuSel = 0;
    std::set<std::string> marked;
    std::vector<std::string> clip;
    bool clipCut = false, readable = true, hidden = false; // hidden : le filtre cache tout
    bool byName[4] = {};
    int filter[4] = {}; // 0 : tout, sinon Family
    std::string toast;
    uint64_t freeB = 0, totalB = 0;
    std::vector<std::pair<std::string, uint64_t>> blocks; // éléments de la racine, du plus gros au plus petit
    Op pending;
    std::string confirmTitle, confirmText;
    bool confirmDanger = false;
    std::string viewTitle;
    std::vector<std::string> viewLines;
    int viewTex = 0, viewW = 0, viewH = 0, viewScroll = 0;
    int logoTex = 0;
    int slide = 0; // va-et-vient de la barre sans mesure
    float curY = -1;
    int curTab = -1;

    std::vector<Zone> zones; // ce qui se touche, d'après le dernier dessin
    std::vector<std::string> crumbs;
    bool touching = false, dragging = false;
    int startX = 0, startY = 0, lastX = 0, lastY = 0, startScroll = 0;

    int count() const;
    bool listing() const { return tab != TOOLS || showFound; }
    void open(const std::string& dir, const std::string& select = "");
    void updateSizes(bool resort);
    void updateBlocks();
    size_t markCount() const;
    std::vector<std::string> targets() const;
    std::vector<Item> menu() const;
    size_t selectable() const;
    std::vector<Choice> choices() const;
    void choose(const Choice& c);
    void sortTitles(int t);
    void refilter();
    void drawSort();
    void menuInput(unsigned b);
    void toolInput(unsigned b);
    void reveal(const std::string& path);
    void ask(Kind k, std::vector<std::string> paths, const std::string& arg);
    void submit(Kind k, std::vector<std::string> paths, const std::string& arg);
    void closeViewer();
    void closeContents();
    void askUninstall();
    std::string uninstallAll(const Op& op);
    void toggle(int i);
    void markAll(bool on);
    const Title& game() const { return games[showContents ? gameSel : sel[GAMES]]; }
    void tap(int x, int y);
    int button(const std::string& key, unsigned btn, const std::string& label, int x, int y);
    void drawCard(), drawList(), drawHead(const std::string& title, const std::string& info), drawTools();
    void drawFooter(), drawModal(), drawViewer(), drawProgress();
    uint64_t selectedSize(bool& known);

    // Travail de fond
    void worker();
    void background();
    std::string run(const Op& op);
    std::string view(const std::string& path);
    fsx::SizeIndex index;
    void saveSizes();
    std::atomic<bool> rescan{false}, freshSizes{false}, outdated{false}; // relire tout ; tailles arrivées ; carte modifiée ailleurs
    std::vector<std::string> unsized; // dossiers apparus sans passer par l'application
    bool refreshing = false; // relecture demandée par l'utilisateur
    fsx::Progress bg, prog;
    std::mutex m;
    std::condition_variable cv;
    bool stop = false, hasOp = false, gamesDone = false, homesDone = false, freshHomes = false, freshGames = false;
    Op op;
    std::string opResult, gamesError, newText;
    Pixels newPix;
    std::vector<Title> newGames, newHomes;
    std::vector<Found> newFound;
    std::vector<Installed> newContents;
    size_t newGone = 0; // jeux entiers supprimés, dans l'ordre demandé
    std::atomic<bool> opBusy{false}, bgBusy{true}, opEnded{false};
    std::thread th; // en dernier : démarre quand tout le reste existe
};
