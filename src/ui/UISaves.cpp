// Rebirth of Civilisation - saved games
// As many named saves as you like, in a folder of their own: the save screen names a new one (or overwrites an
// old one), the load screen lists them newest first with who, when and how far along, and either can delete.
// Three autosaves rotate (every five turns unless the player picks another interval, or none), and F5 / F9 quicksave and quickload.
// SPDX-License-Identifier: MIT
#include "GameUI.h"
#include <algorithm>
#include <ctime>
#include <filesystem>
#include <fstream>

namespace fs = std::filesystem;

namespace {
const int TOP = 36;  // matches GameUI.cpp
const Color C_TEXT = {234, 238, 242};
const Color C_DIM = {150, 160, 174};
const Color C_GOLD = {240, 200, 70};
const Color C_PANEL2 = {40, 48, 62};
const char* SIZES[] = {"Small", "Medium", "Large"};

std::string fieldOf(const std::string& s, int k) {
    size_t a = 0;
    for (int i = 0; i < k; i++) {
        a = s.find('|', a);
        if (a == std::string::npos) return "";
        a++;
    }
    size_t b = s.find('|', a);
    return s.substr(a, b == std::string::npos ? std::string::npos : b - a);
}

std::string whenText(long long t) {
    if (t <= 0) return "";
    std::time_t tt = (std::time_t)t;
    std::tm* lt = std::localtime(&tt);
    if (!lt) return "";
    char buf[64];
    std::strftime(buf, sizeof(buf), "%d %b %Y, %H:%M", lt);
    return buf;
}
}  // namespace

void GameUI::scanSaves() {
    slList.clear();
    std::error_code ec;
    fs::create_directories(saveDir, ec);
    // a save from before there was a folder of them moves in
    if (!savePath.empty() && fs::exists(savePath, ec)) {
        fs::rename(savePath, fs::path(saveDir) / "Earlier save.roc", ec);
        if (fs::exists(savePath + ".autosave", ec)) fs::rename(savePath + ".autosave", fs::path(saveDir) / "Earlier autosave.roc", ec);
    }
    for (auto it = fs::directory_iterator(saveDir, ec); !ec && it != fs::directory_iterator(); it.increment(ec)) {
        if (!it->is_regular_file(ec) || it->path().extension() != ".roc") continue;
        SaveEntry e;
        e.file = it->path().string();
        e.name = it->path().stem().string();
        std::string sum;
        if (!Game::peekSave(e.file, e.version, sum)) continue;
        e.when = std::atoll(fieldOf(sum, 0).c_str());
        e.leader = fieldOf(sum, 1);
        e.species = fieldOf(sum, 2);
        e.turn = std::atoi(fieldOf(sum, 3).c_str());
        e.date = fieldOf(sum, 4);
        e.diff = std::atoi(fieldOf(sum, 5).c_str());
        e.diff = e.version < 48 ? levelFromOld(e.diff) : std::clamp(e.diff, 0, LEVEL_COUNT);
        e.size = std::clamp(std::atoi(fieldOf(sum, 6).c_str()), 0, 2);
        e.humans = std::max(1, std::atoi(fieldOf(sum, 7).c_str()));
        if (e.when == 0) {  // an old save without a summary: go by the file's age order only
            auto ft = fs::last_write_time(it->path(), ec);
            e.when = (long long)(ft.time_since_epoch().count() / 1000000000LL) - 1000000000000LL;  // sorts below the dated ones
        }
        slList.push_back(e);
    }
    std::sort(slList.begin(), slList.end(), [](const SaveEntry& a, const SaveEntry& b) { return a.when > b.when; });
}

void GameUI::openSaveLoad(int mode) {
    slMode = mode;
    if (overlay != OV_SAVELOAD) slBack = overlay == OV_MENU ? OV_NONE : (int)overlay;
    overlay = OV_SAVELOAD;
    slScroll = 0;
    slConfirm.clear();
    slSelected.clear();
    scanSaves();
    if (mode == 1 && game) {  // a name to start from: who and when
        const Civ& me = game->civs[game->player];
        std::string species = me.primate >= 0 ? g_primates[me.primate].name : me.name;
        slName = species + " - turn " + std::to_string(game->turn);
    }
}

bool GameUI::saveAs(const std::string& raw) {
    if (!game) return false;
    std::string name = raw;
    while (!name.empty() && name.back() == ' ') name.pop_back();
    while (!name.empty() && name.front() == ' ') name.erase(name.begin());
    if (name.empty()) { toast = "Give the save a name"; toastMs = 2000; return false; }
    std::error_code ec;
    fs::create_directories(saveDir, ec);
    std::string path = (fs::path(saveDir) / (name + ".roc")).string();
    if (fs::exists(path, ec) && slConfirm != path) {  // overwrite only when asked twice
        slConfirm = path;
        toast = "\"" + name + "\" already exists: save again to overwrite it";
        toastMs = 2500;
        return false;
    }
    bool ok = game->save(path);
    toast = ok ? "Saved as \"" + name + "\"" : "Could not save the game!";
    toastMs = 2200;
    slConfirm.clear();
    if (ok) overlay = (decltype(overlay))slBack;
    return ok;
}

void GameUI::autosave() {
    if (!game) return;
    std::error_code ec;
    fs::create_directories(saveDir, ec);
    int slot = (game->turn / std::max(1, autosaveEvery)) % 3 + 1;  // the three most recent
    game->save((fs::path(saveDir) / ("Autosave " + std::to_string(slot) + ".roc")).string());
}

void GameUI::quickSave() {
    if (!game) return;
    std::error_code ec;
    fs::create_directories(saveDir, ec);
    bool ok = game->save((fs::path(saveDir) / "Quicksave.roc").string());
    toast = ok ? "Quicksaved (F9 to load)" : "Could not save the game!";
    toastMs = 2000;
}

void GameUI::quickLoad() {
    std::string path = (fs::path(saveDir) / "Quicksave.roc").string();
    std::error_code ec;
    if (!fs::exists(path, ec)) { toast = "No quicksave yet (F5 makes one)"; toastMs = 2000; return; }
    loadFrom(path);
}

void GameUI::renderSaveLoad() {
    int pw = std::min(900, W - 40), ph = std::min(H - TOP - 30, 760), px = (W - pw) / 2, py = TOP + (H - TOP - ph) / 2;
    hot(0, 0, W, H, nullptr);
    cv->fillRectA(0, TOP, W, H - TOP, rgb(0, 0, 0), 160);  // the game dims behind
    cv->fillRect(px + 4, py + 4, pw - 8, ph - 8, rgb(20, 24, 32));
    panel(px, py, pw, ph, rgb(20, 24, 32));
    cv->text(px + 24, py + 14, slMode == 1 ? "Save Game" : "Load Game", 24, C_GOLD, AL_LEFT, true);
    button(px + pw - 40, py + 12, 28, 28, "X", true, [this] { overlay = (decltype(overlay))slBack; }, "Close (Esc)");
    if (game && screen == SCR_GAME) {
        button(px + pw - 270, py + 12, 110, 28, "Save", slMode != 1, [this] { openSaveLoad(1); }, "Save this game", slMode == 1 ? rgb(70, 96, 130) : C_PANEL2, 13);
        button(px + pw - 154, py + 12, 106, 28, "Load", slMode != 0, [this] { openSaveLoad(0); }, "Load a saved game", slMode == 0 ? rgb(70, 96, 130) : C_PANEL2, 13);
    }
    int y = py + 56;
    if (slMode == 1) {  // the name to save under
        cv->text(px + 24, y + 8, "Name:", 16, C_TEXT, AL_LEFT, true);
        int fx = px + 90, fw = pw - 90 - 150;
        cv->fillRoundRectGrad(fx, y, fw, 34, 6, rgb(12, 14, 20), rgb(26, 30, 40));
        cv->roundRect(fx, y, fw, 34, 6, rgb(220, 190, 110), 1);
        bool caret = (animMs / 500) % 2 == 0;
        cv->text(fx + 10, y + 8, slName + (caret ? "|" : ""), 16, C_TEXT);
        bool exists = false;
        for (auto& e : slList) if (e.name == slName) exists = true;
        button(px + pw - 140, y, 116, 34, exists ? "Overwrite" : "Save", !slName.empty(), [this] { saveAs(slName); },
               exists ? "Replace the save of that name (click twice)" : "Save under this name (Enter)", exists ? rgb(130, 80, 50) : rgb(50, 100, 60), 15);
        y += 46;
        cv->text(px + 24, y, "Type a name, or click a save below to reuse its name. F5 quicksaves at any time.", 13, C_DIM);
        y += 24;
    } else {
        std::string every = autosaveEvery == 0 ? std::string("Autosave is off (Menu)") :
                            autosaveEvery == 1 ? std::string("The last three turns are autosaved") :
                            "Autosaves are kept for the last three of every " + std::to_string(autosaveEvery) + " turns";
        cv->text(px + 24, y, "Newest first. " + every + "; F9 loads the quicksave.", 13, C_DIM);
        y += 24;
    }
    // the list
    int rowH = 58, listTop = y, listH = py + ph - 16 - listTop;
    int rows = std::max(1, listH / rowH);
    Hot area{px, listTop, pw, listH, nullptr, "", true};  // the mouse wheel scrolls the list
    hots.push_back(area);
    slScroll = std::clamp(slScroll, 0, std::max(0, (int)slList.size() - rows));
    if (slList.empty()) cv->text(px + pw / 2, listTop + 40, "No saved games yet.", 16, C_DIM, AL_CENTER);
    for (int i = slScroll; i < (int)slList.size() && i < slScroll + rows; i++) {
        const SaveEntry& e = slList[i];
        int ry = listTop + (i - slScroll) * rowH;
        bool ok = Game::canLoadVersion(e.version);
        bool sel = e.file == slSelected;
        bool hv = over(px + 16, ry, pw - 32, rowH - 6);
        Color bg = sel ? rgb(52, 70, 96) : hv ? rgb(40, 50, 66) : rgb(30, 36, 48);
        cv->fillRoundRectGrad(px + 16, ry, pw - 32, rowH - 6, 6, lighten(bg, 0.08f), darken(bg, 0.85f));
        bool auto_ = e.name.rfind("Autosave", 0) == 0 || e.name == "Quicksave";
        cv->text(px + 30, ry + 8, e.name, 16, ok ? (auto_ ? rgb(200, 210, 225) : C_TEXT) : C_DIM, AL_LEFT, true);
        std::string line = ok ? e.leader + " of the " + e.species + "  -  turn " + std::to_string(e.turn) + " (" + e.date + ")  -  " + g_levels[e.diff].name + ", " +
                                    SIZES[e.size] + " map" + (e.humans > 1 ? ", " + std::to_string(e.humans) + " players" : "")
                              : std::string("Made by an older version of the game: it cannot be loaded");
        cv->text(px + 30, ry + 30, line, 13, ok ? C_DIM : rgb(200, 120, 100));
        if (e.when > 0) cv->text(px + pw - 150, ry + 8, whenText(e.when), 12, C_DIM, AL_RIGHT);
        std::string file = e.file, name = e.name;
        hot(px + 16, ry, pw - 32 - 130, rowH - 6, [this, file, name, ok] {
            if (slMode == 1) { slName = name; slSelected = file; slConfirm.clear(); }
            else if (ok) loadFrom(file);
        }, slMode == 1 ? "Use this name (then Save to overwrite)" : ok ? "Load this game" : "This save is from an older version");
        if (slMode == 0)
            button(px + pw - 138, ry + 12, 64, 28, "Load", ok, [this, file] { loadFrom(file); }, "", rgb(50, 100, 60), 13);
        bool armed = slConfirm == "del:" + file;
        button(px + pw - 68, ry + 12, 44, 28, armed ? "Sure?" : "Del", true, [this, file, armed] {
            if (!armed) { slConfirm = "del:" + file; return; }
            std::error_code ec;
            fs::remove(file, ec);
            slConfirm.clear();
            scanSaves();
        }, armed ? "Click again to delete it for good" : "Delete this save", armed ? rgb(150, 60, 50) : C_PANEL2, 12);
    }
    if ((int)slList.size() > rows) {
        cv->text(px + pw / 2, py + ph - 18, std::to_string(slScroll + 1) + "-" + std::to_string(std::min((int)slList.size(), slScroll + rows)) + " of " +
                     std::to_string(slList.size()) + "  (scroll or arrow keys for more)", 12, C_DIM, AL_CENTER);
    }
}
