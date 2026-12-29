// Clicks through the title screen the way a player would: every button must do something that can be seen,
// and a saved game must load from there.
// SPDX-License-Identifier: MIT
#include "SvgCanvas.h"
#include "../src/ui/GameUI.h"
#include <cstdio>
#include <filesystem>

struct UiTest { static int run(const std::string& sprites); };

int UiTest::run(const std::string& sprites) {
    initData();
    int bad = 0;
    auto check = [&](bool ok, const char* what) { if (!ok) { bad++; std::printf("FAIL: %s\n", what); } };
    namespace fs = std::filesystem;
    fs::path dir = fs::temp_directory_path() / "rebirth_title_test";
    fs::remove_all(dir);
    fs::create_directories(dir);
    {
        Game g;
        GameSettings s;
        s.seed = 7;
        s.mapSize = 0;
        g.newGame(s);
        check(g.save((dir / "Test save.roc").string()), "saving a game");
    }
    GameUI ui;
    ui.saveDir = dir.string() + "/";
    auto look = [&] { SvgCanvas c(1600, 900); ui.render(c); };
    auto click = [&](int x, int y) { ui.mouseDown(x, y, MOUSE_LEFT); ui.mouseUp(x, y, MOUSE_LEFT); look(); };
    const int W = 1600, H = 900, by = H / 6 + 72 + 70;  // as renderTitle lays its buttons out
    look();
    size_t plain = ui.hots.size();
    for (int k = 2; k <= 4; k++) {  // Load Game, How to Play, Achievements: a window opens, and Esc closes it
        click(W / 2, by + 58 * k + 20);
        check(ui.overlay != GameUI::OV_NONE && ui.hots.size() > plain, k == 2 ? "Load Game shows nothing" : k == 3 ? "How to Play shows nothing" : "Achievements shows nothing");
        ui.key(KEY_ESC, false, false);
        look();
        check(ui.overlay == GameUI::OV_NONE && ui.screen == GameUI::SCR_TITLE, "Esc does not go back to the title");
    }
    click(W / 2, by + 58 * 2 + 20);
    bool loaded = false;
    for (size_t i = 0; i < ui.hots.size() && !loaded; i++)
        if (ui.hots[i].tip == "Load this game") {
            click(ui.hots[i].x + 40, ui.hots[i].y + 10);
            loaded = true;
        }
    check(loaded && ui.screen == GameUI::SCR_GAME && ui.game, "a saved game does not load from the title");
    for (int k = 0; k < 2; k++) {  // New Game, Tutorial
        GameUI fresh;
        fresh.saveDir = ui.saveDir;
        SvgCanvas c(W, H);
        fresh.render(c);
        fresh.mouseDown(W / 2, by + 58 * k + 20, MOUSE_LEFT);
        fresh.mouseUp(W / 2, by + 58 * k + 20, MOUSE_LEFT);
        check(fresh.screen == GameUI::SCR_SETUP, "New Game or Tutorial does nothing");
    }
    {   // the opening splash: shown first, gone after a click or by itself, and nothing under it can be clicked
        for (int skip = 0; skip < 2; skip++) {
            GameUI fresh;
            fresh.saveDir = ui.saveDir;
            check(fresh.sprites.open(sprites), "no sprites");
            fresh.startSplash();
            SvgCanvas c(W, H);
            fresh.render(c);
            check(fresh.splashOn() && fresh.hots.empty(), "the splash is not shown");
            if (skip) { fresh.mouseDown(W / 2, by + 20, MOUSE_LEFT); fresh.mouseUp(W / 2, by + 20, MOUSE_LEFT); }
            int ms = 0;
            for (; fresh.splashT >= 0 && ms < 20000; ms += 33) fresh.tick(33);
            check(skip ? ms < 1500 : ms > 3000 && ms < 6000, "the splash lasts too long or too short");
            check(fresh.screen == GameUI::SCR_TITLE, "a click on the splash reached the title under it");
            fresh.render(c);
            check(!fresh.hots.empty(), "no title after the splash");
        }
        GameUI bare;  // without the picture: straight to the title
        bare.saveDir = ui.saveDir;
        bare.startSplash();
        SvgCanvas c(W, H);
        bare.render(c);
        check(!bare.splashOn() && !bare.hots.empty(), "no title when the splash picture is missing");
    }
    fs::remove_all(dir);
    std::printf(bad ? "%d problems\n" : "title ok\n", bad);
    return bad ? 1 : 0;
}

int main(int argc, char** argv) { return UiTest::run(argc > 1 ? argv[1] : "assets/sprites/"); }
