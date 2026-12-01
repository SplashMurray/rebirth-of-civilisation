// Save compatibility test: saves made by earlier versions must keep loading.
//  - The data tables are append-only: every table must still begin with the entries recorded in
//    tests/data/tables.txt (new entries may only be added at the end).
//  - Every save in tests/data must load, play a few turns, save and load again.
// "rebirth_savecompat --dump <dir>" rewrites tables.txt from the current tables (after appending only!).
// SPDX-License-Identifier: MIT
#include "../src/core/Game.h"
#include <cstdio>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <map>
#include <string>
#include <vector>

namespace fs = std::filesystem;

static std::map<std::string, std::vector<std::string>> currentTables() {
    std::map<std::string, std::vector<std::string>> t;
    for (auto& d : g_units) t["units"].push_back(d.name);
    for (auto& d : g_buildings) t["buildings"].push_back(d.name);
    for (auto& d : g_techs) t["techs"].push_back(d.name);
    for (auto& d : g_policies) t["traditions"].push_back(d.name);
    for (auto& d : g_resources) t["resources"].push_back(d.name);
    for (auto& d : g_improvements) t["improvements"].push_back(d.name);
    for (auto& d : g_terrain) t["terrain"].push_back(d.name);
    for (auto& d : g_features) t["features"].push_back(d.name);
    for (auto& d : g_naturals) t["naturals"].push_back(d.name);
    for (auto& d : g_roads) t["roads"].push_back(d.name);
    for (auto& d : g_primates) t["primates"].push_back(d.name);
    for (auto& d : g_tribes) t["tribes"].push_back(d.name);
    for (auto& d : g_traits) t["traits"].push_back(d.name);
    for (int b = 0; b < BL_COUNT; b++) t["beliefs"].push_back(g_beliefs[b].name);
    return t;
}

int main(int argc, char** argv) {
    initData();
    std::string dir = argc > 2 ? argv[2] : argc > 1 && std::strcmp(argv[1], "--dump") != 0 ? argv[1] : "tests/data";
    auto cur = currentTables();
    if (argc > 1 && std::strcmp(argv[1], "--dump") == 0) {
        std::ofstream f(fs::path(dir) / "tables.txt");
        for (auto& kv : cur) {
            f << "[" << kv.first << "]\n";
            for (auto& n : kv.second) f << n << "\n";
        }
        std::printf("wrote %s\n", (fs::path(dir) / "tables.txt").string().c_str());
        return 0;
    }
    int fails = 0;
    // 1. append-only tables
    std::ifstream f(fs::path(dir) / "tables.txt");
    if (!f) { std::printf("FAIL: no tables.txt in %s\n", dir.c_str()); return 1; }
    std::string line, sec;
    std::map<std::string, std::vector<std::string>> rec;
    while (std::getline(f, line)) {
        if (!line.empty() && line.back() == '\r') line.pop_back();
        if (line.size() > 2 && line.front() == '[' && line.back() == ']') sec = line.substr(1, line.size() - 2);
        else if (!sec.empty()) rec[sec].push_back(line);
    }
    for (auto& kv : rec) {
        auto& now = cur[kv.first];
        for (size_t i = 0; i < kv.second.size(); i++) {
            if (i >= now.size()) { std::printf("FAIL: %s lost its entry %zu (%s)\n", kv.first.c_str(), i, kv.second[i].c_str()); fails++; break; }
            if (now[i] != kv.second[i]) {
                std::printf("FAIL: %s entry %zu was \"%s\", is now \"%s\" - add new entries at the end only\n", kv.first.c_str(), i, kv.second[i].c_str(), now[i].c_str());
                fails++;
                break;
            }
        }
    }
    // 2. old saves load and play on
    int saves = 0;
    for (auto& e : fs::directory_iterator(dir)) {
        if (e.path().extension() != ".roc") continue;
        saves++;
        Game g;
        if (!g.load(e.path().string())) { std::printf("FAIL: %s does not load\n", e.path().filename().string().c_str()); fails++; continue; }
        int t0 = g.turn;
        g.settings.allAI = true;
        for (auto& c : g.civs) c.player = false;
        for (int k = 0; k < 3 && !g.gameOver; k++) { g.endTurn(); g.popups.clear(); }
        std::string tmp = (fs::temp_directory_path() / "rebirth_compat.roc").string();
        Game h;
        if (!g.save(tmp) || !h.load(tmp) || h.turn != g.turn) { std::printf("FAIL: %s does not save and reload after playing\n", e.path().filename().string().c_str()); fails++; continue; }
        std::printf("ok: %s (turn %d -> %d)\n", e.path().filename().string().c_str(), t0, g.turn);
    }
    if (saves == 0) { std::printf("FAIL: no saves in %s\n", dir.c_str()); fails++; }
    std::printf(fails ? "save compatibility: %d failure(s)\n" : "save compatibility: all good\n", fails);
    return fails ? 1 : 0;
}
