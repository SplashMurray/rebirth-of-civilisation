// Renders the README screenshots (and a few more UI checks) to SVG; convert them with tools/screenshots.sh.
// Usage: rebirth_screens <outdir>
// SPDX-License-Identifier: MIT
#include "SvgCanvas.h"
#include "../src/ui/GameUI.h"
#include <cstdio>
#include <cstdlib>
#include <functional>

// ScreenTour is a friend of GameUI, so it can open any window directly
struct ScreenTour {
static inline std::string outDir = ".";
static inline std::string spriteDir;
static void shot(GameUI& ui, const char* name, int w = 1600, int h = 900) {
    SvgCanvas c(w, h);
    if (const char* ch = std::getenv("REBIRTH_CHUNK")) c.chunk = std::atoi(ch);  // exercise the chunked terrain path
    ui.render(c);
    c.save(outDir + "/" + name + ".svg");
    std::printf("wrote %s\n", name);
}

// a view with no unit selected, no pop-ups and no window open
static void clean(GameUI& ui) {
    ui.game->popups.clear();
    ui.overlay = GameUI::OV_NONE;
    ui.selUnit = -1;
    ui.selCity = -1;
    ui.nukeT = -1;
    ui.tip.active = false;
    ui.toast.clear();
    ui.toastMs = 0;
}

// let the AI play the human's seat for a while, looking out for moments worth a picture after each turn
static void autoplay(GameUI& ui, int turns, const std::function<void()>& watch = nullptr) {
    Game& g = *ui.game;
    for (int i = 0; i < turns && !g.gameOver; i++) {
        if (watch) watch();
        g.popups.clear();
        g.aiTurn(g.player);
        if (g.civs[g.player].evoGoal < 0) g.setEvoGoal(g.player, g.aiChooseTrait(g.player));
        ui.endTurnNow();
        ui.nukeT = -1;
    }
    g.popups.clear();
}

static bool seen(const Game& g, int x, int y) { return g.civs[g.player].visible[y * g.W + x] != 0; }

// the first of the player's units that matches
static const Unit* findUnit(const Game& g, const std::function<bool(const Unit&)>& pred) {
    for (auto& u : g.units)
        if (u.alive && u.owner == g.player && pred(u)) return &u;
    return nullptr;
}

// the tile scoring best, among those the player can see
static bool bestTile(const Game& g, const std::function<int(int, int)>& score, int& bx, int& by) {
    int best = 0;
    for (int y = 0; y < g.H; y++)
        for (int x = 0; x < g.W; x++) {
            if (!seen(g, x, y)) continue;
            int s = score(x, y);
            if (s > best) { best = s; bx = x; by = y; }
        }
    return best > 0;
}

// count what is near a tile
static int around(const Game& g, int x, int y, int r, const std::function<int(int, int)>& f) {
    int n = 0;
    for (int dy = -r; dy <= r; dy++)
        for (int dx = -r; dx <= r; dx++) {
            int tx = (x + dx + g.W) % g.W, ty = y + dy;
            if (ty < 0 || ty >= g.H) continue;
            n += f(tx, ty);
        }
    return n;
}

// The world map of each map type and sea level, one character per tile, for tools/screenshots.sh to draw
static void mapTypes() {
    std::string path = outDir + "/39_map_types.txt";
    FILE* f = std::fopen(path.c_str(), "w");
    if (!f) return;
    for (int sea = 0; sea < 3; sea++)
        for (int mt = 0; mt < MT_COUNT; mt++) {
            Game g;
            GameSettings s;
            s.seed = 2;  // a world where each type shows its shape clearly
            s.mapSize = 1;
            s.allAI = true;
            s.mapType = mt;
            s.seaLevel = sea;
            g.newGame(s);
            std::fprintf(f, "map %d %d %d %d\n", sea, mt, g.W, g.H);
            for (int y = 0; y < g.H; y++) {
                for (int x = 0; x < g.W; x++) {
                    const Tile& t = g.at(x, y);
                    char ch = "OCGPDTS"[t.terrain];
                    if (t.mountain) ch = 'M';
                    else if (t.hills) ch = 'H';
                    else if (t.veg != V_NONE && t.terrain != T_OCEAN && t.terrain != T_COAST) ch = 'F';
                    std::fputc(ch, f);
                }
                std::fputc('\n', f);
            }
            for (auto& u : g.units)
                if (u.alive && g.civs[u.owner].primate >= 0) std::fprintf(f, "start %d %d\n", u.x, u.y);
        }
    std::fclose(f);
    std::printf("wrote 39_map_types.txt\n");
}

static int run() {
    mapTypes();
    GameUI ui;
    ui.sprites.open(spriteDir);
    ui.animOn = false;
    ui.saveDir = outDir + "/saves/";
    SvgCanvas warm(1600, 900);
    ui.render(warm);
    shot(ui, "01_title");
    ui.screen = GameUI::SCR_SETUP;
    ui.mouseMove(700, 300);
    shot(ui, "02_setup");
    shot(ui, "02b_setup_small", 1280, 720);

    // the tutorial, in a game of its own
    {
        GameSettings s;
        s.primate = 1;
        s.seed = 11;
        s.mapSize = 0;
        s.tutorial = true;
        ui.startGame(s);
        ui.game->popups.clear();
        ui.render(warm);
        shot(ui, "33_tutorial");
    }
    ui.advisorTips = false;  // keep the advisors' pop-ups out of the other pictures

    GameSettings s;
    s.primate = 0;
    s.seed = 42;
    s.mapSize = 1;
    ui.startGame(s);
    shot(ui, "03_intro_popup");
    ui.game->popups.clear();
    ui.render(warm);
    ui.mouseMove(800, 470);
    shot(ui, "04_start_map");
    ui.overlay = GameUI::OV_EVO;
    shot(ui, "04b_evolution_start");
    ui.overlay = GameUI::OV_TECH;
    shot(ui, "04c_tech_start");
    ui.overlay = GameUI::OV_NONE;
    shot(ui, "05_roaming_band");  // the roaming band, with its foraging overlay
    autoplay(ui, 5);
    // the Fall
    ui.game->aiTurn(ui.game->player);
    ui.endTurnNow();
    ui.nukeT = 1700;
    shot(ui, "06_nuke_anim");
    ui.nukeT = -1;
    shot(ui, "07_fall_popup");
    ui.game->popups.clear();
    // wander until the species settles down, and catch the moment
    int wandered = 0;
    {
        Game& g0 = *ui.game;
        while (wandered < 150 && g0.numCities(g0.player) == 0 && !g0.gameOver) {
            g0.popups.clear();
            g0.aiTurn(g0.player);
            if (g0.civs[g0.player].evoGoal < 0) g0.setEvoGoal(g0.player, g0.aiChooseTrait(g0.player));
            ui.endTurnNow();
            ui.nukeT = -1;
            wandered++;
        }
        std::vector<Popup> keep;
        for (auto& p : g0.popups) if (p.kind == POP_SETTLE) keep.push_back(p);
        g0.popups = keep;
        if (!keep.empty()) ui.centerOn(keep[0].x, std::min(g0.H - 1, keep[0].y + 5));  // city above the popup
        ui.selUnit = -1;
        std::printf("settled after %d turns of wandering (turn %d)\n", wandered, g0.turn);
        shot(ui, "07b_first_settlement");
        g0.popups.clear();
    }
    autoplay(ui, std::max(10, 110 - wandered));
    Game& g = *ui.game;
    auto capital = [&] {
        if (g.civs[g.player].capital >= 0) ui.centerOn(g.cities[g.civs[g.player].capital].x, g.cities[g.civs[g.player].capital].y);
    };
    clean(ui);
    capital();
    ui.render(warm);
    ui.mouseMove(900, 500);
    shot(ui, "08_midgame_map");
    if (const Unit* u = findUnit(g, [](const Unit& u) { return g_units[u.type].cls == UnitClass::Worker; })) ui.selectUnit(u->id, true);
    ui.render(warm);
    shot(ui, "09_unit_panel");
    ui.overlay = GameUI::OV_TECH;
    shot(ui, "10_tech_tree");
    ui.overlay = GameUI::OV_POLICY;
    shot(ui, "11_traditions");
    ui.overlay = GameUI::OV_EVO;
    shot(ui, "11b_evolution_mid");
    clean(ui);
    for (int d = 1; d < 8; d++) if (g.triggerDisaster(g.player, d)) break;  // a drought, if possible
    if (!g.popups.empty() && g.popups.front().x >= 0) ui.centerOn(g.popups.front().x, g.popups.front().y);
    shot(ui, "11c_disaster");
    clean(ui);
    for (auto& c : g.cities)
        if (c.alive && c.owner == g.player) {
            ui.openCity(c.id);
            break;
        }
    ui.render(warm);
    shot(ui, "13_city_midgame");
    clean(ui);
    ui.overlay = GameUI::OV_HELP;
    shot(ui, "14_help");
    clean(ui);
    capital();
    shot(ui, "15_small_window", 1280, 720);

    // the middle of the game
    autoplay(ui, 60);
    clean(ui);
    ui.overlay = GameUI::OV_DIPLO;
    shot(ui, "20_diplomacy");
    ui.openTrade(ui.diploSel);
    shot(ui, "20b_negotiate");
    shot(ui, "20c_negotiate_small", 1100, 640);
    ui.overlay = GameUI::OV_DIPLO;
    shot(ui, "20d_diplomacy_small", 1100, 640);
    ui.overlay = GameUI::OV_TRIBES;
    shot(ui, "30_tribes");
    ui.overlay = GameUI::OV_ADVISORS;
    shot(ui, "34_advisors");
    ui.overlay = GameUI::OV_EMPIRE;
    shot(ui, "36_empire");
    ui.overlay = GameUI::OV_RELIGION;
    shot(ui, "41_religion");
    clean(ui);
    // rivers: the stretch of river the player can see with the most river tiles
    {
        int rx = 0, ry = 0;
        if (bestTile(g, [&](int x, int y) { return around(g, x, y, 4, [&](int tx, int ty) { return g.hasRiver(tx, ty) ? 1 : 0; }); }, rx, ry)) {
            ui.centerOn(rx, ry);
            shot(ui, "26_rivers", 1400, 800);
        }
    }
    clean(ui);
    // the next turns: catch a caravan in a city choosing where to trade
    bool caravan = false;
    // a battle: the turn with the most of the player's soldiers face to face with an enemy's, kept if a bigger one comes
    int battle = 1;
    auto battleScore = [&](int x, int y) {
        const Unit* mine = nullptr;
        for (auto& u : g.units)
            if (u.alive && u.x == x && u.y == y && u.owner == g.player && g_units[u.type].military()) mine = &u;
        if (!mine) return 0;
        return around(g, x, y, 1, [&](int tx, int ty) {
            int n = 0;
            for (auto& u : g.units)
                if (u.alive && u.x == tx && u.y == ty && u.owner != g.player && g_units[u.type].military() && g.atWar(g.player, u.owner))
                    n += g.isMajor(u.owner) ? 3 : 1;  // a war with another species before a fight with wild beasts
            return n; });
    };
    auto watch = [&] {
        int bx = 0, by = 0, best = 0;
        for (int y = 0; y < g.H; y++)
            for (int x = 0; x < g.W; x++) {
                int sc = battleScore(x, y);
                if (!sc) continue;
                sc += around(g, x, y, 3, [&](int tx, int ty) { return battleScore(tx, ty) ? 1 : 0; });
                if (sc > best) { best = sc; bx = x; by = y; }
            }
        if (best > battle) {
            battle = best;
            clean(ui);
            int keep = ui.hs;
            ui.hs = 56;
            ui.centerOn(bx, by);
            shot(ui, "22_combat");  // tools/screenshots.sh keeps the middle of it, without the interface
            ui.hs = keep;
            clean(ui);
        }
        if (!caravan)
            if (const Unit* u = findUnit(g, [&g](const Unit& u) { return g_units[u.type].cls == UnitClass::Trader && g.cityAt(u.x, u.y); })) {
                clean(ui);
                ui.selectUnit(u->id, true);
                ui.openRoutes(u->id);
                ui.render(warm);
                shot(ui, "24_trade_routes");
                clean(ui);
                caravan = true;
            }
    };
    autoplay(ui, 60, watch);
    clean(ui);
    autoplay(ui, 60, watch);
    clean(ui);
    // a fleet: the visible water with the most ships about
    {
        int bx = 0, by = 0;
        if (bestTile(g, [&](int x, int y) {
                if (!g.isWater(x, y) || !g.civs[g.player].visible[g.idx(x, y)]) return 0;
                return around(g, x, y, 2, [&](int tx, int ty) {
                    int n = 0;
                    for (auto& u : g.units) if (u.alive && u.x == tx && u.y == ty && g_units[u.type].cls == UnitClass::Naval) n++;
                    return n; });
            }, bx, by)) {
            int keep = ui.hs;
            ui.hs = 60;
            ui.centerOn(bx, by);
            shot(ui, "19_naval");
            ui.hs = keep;
        } else
            std::printf("no fleet for 19_naval\n");
    }
    clean(ui);
    clean(ui);
    autoplay(ui, 40, watch);
    clean(ui);
    {   // the heart of the empire: where most of the player's cities are close together
        int bx = 0, by = 0;
        if (bestTile(g, [&](int x, int y) { return around(g, x, y, 6, [&](int tx, int ty) {
                const City* c = g.cityAt(tx, ty);
                return c && c->owner == g.player ? 1 : 0; }); }, bx, by))
            ui.centerOn(bx, by);
        else
            capital();
    }
    ui.render(warm);
    ui.mouseMove(700, 420);
    shot(ui, "16_lategame");
    ui.overlay = GameUI::OV_COUNCIL;
    shot(ui, "42_council");
    // the palace, built up over the ages (favours granted here, so every part shows)
    {
        Civ& cv = g.civs[g.player];
        int era = std::max(1, g.era(g.player));
        cv.palaceFavours += PAL_COUNT + 2;
        g.buildPalace(g.player, PAL_HALL, era);
        for (int p = 1; p < PAL_COUNT; p++) g.buildPalace(g.player, p, std::max(1, era - (p % 3)));
        cv.palaceFavours = 1;
        ui.overlay = GameUI::OV_PALACE;
        ui.palacePart = -1;
        shot(ui, "45_palace");
    }
    clean(ui);
    // saves
    ui.saveAs("Rise of the Chimpanzees");
    ui.autosave();
    ui.quickSave();
    clean(ui);
    ui.openSaveLoad(0);
    shot(ui, "46_saves");
    clean(ui);
    ui.overlay = GameUI::OV_MENU;
    shot(ui, "47_menu");
    clean(ui);
    // the timeline, half way through the game, then its graphs
    ui.openTimeline();
    ui.tlSeek((int)g.history.size() * 3 / 4);
    ui.tlIdx = (int)g.history.size() * 3 / 4;
    shot(ui, "44_timeline");
    ui.tlTab = 1;
    shot(ui, "44b_timeline_graphs");
    if (!caravan) std::printf("no caravan in a city for 24_trade_routes\n");
    std::printf("turn %d, %s\n", g.turn, g.dateString(g.turn).c_str());
    return 0;
}
};

int main(int argc, char** argv) {
    if (argc > 1) ScreenTour::outDir = argv[1];
    if (argc > 2) ScreenTour::spriteDir = argv[2];  // assets/sprites/, to show the painted units
    return ScreenTour::run();
}
