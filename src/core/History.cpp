// Rebirth of Civilisation - history: what the timeline at the end of a game replays
// Every turn the game notes each people's score, cities, population, land, gold, science, culture, faith,
// military strength, technologies, wonders and era, the tiles that changed hands and the cities that were
// founded, taken or lost; great events (wars, wonders, religions, the Fall) are kept as a list.
// SPDX-License-Identifier: MIT
#include "Game.h"
#include <algorithm>

const char* Game::histStatName(int stat) {
    static const char* N[HS_COUNT] = {"Score", "Cities", "Population", "Land", "Gold per turn", "Science per turn", "Culture per turn",
                                      "Faith per turn", "Military strength", "Technologies", "Wonders", "Era"};
    return stat >= 0 && stat < HS_COUNT ? N[stat] : "?";
}

int Game::histStat(int c, int stat) const {
    const Civ& cv = civs[c];
    if (!cv.alive) return 0;
    switch (stat) {
        case HS_SCORE: return score(c);
        case HS_CITIES: return numCities(c);
        case HS_POP: {
            int p = 0;
            for (auto& ci : cities) if (ci.alive && ci.owner == c) p += ci.pop;
            if (p == 0) for (auto& u : units) if (u.alive && u.owner == c && g_units[u.type].cls == UnitClass::Band) p += u.band;
            return p;
        }
        case HS_LAND: {
            int n = 0;
            for (auto& t : tiles) if (t.owner == c) n++;
            return n;
        }
        case HS_GOLD: return cv.goldPerTurn;
        case HS_SCIENCE: return cv.sciencePerTurn;
        case HS_CULTURE: return cv.culturePerTurn;
        case HS_FAITH: return cv.faithPerTurn;
        case HS_MILITARY: return militaryPower(c);
        case HS_TECHS: {
            int n = 0;
            for (size_t t = 0; t < g_techs.size() && t < cv.techs.size(); t++) n += cv.techs[t] ? 1 : 0;
            return n;
        }
        case HS_WONDERS: {
            int n = 0;
            for (size_t b = 0; b < g_buildings.size(); b++)
                if (g_buildings[b].wonder && wonderCity[b] >= 0 && cities[wonderCity[b]].alive && cities[wonderCity[b]].owner == c) n++;
            return n;
        }
        case HS_ERA: return era(c);
    }
    return 0;
}

void Game::histEvent(int kind, int civ, int other, int x, int y, const std::string& text) {
    HistEvent e;
    e.turn = turn;
    e.kind = kind;
    e.civ = civ;
    e.other = other;
    e.x = x;
    e.y = y;
    e.text = text;
    histEvents.push_back(e);
}

void Game::recordHistory() {
    HistTurn h;
    h.turn = turn;
    h.date = shortDate();
    int nc = (int)civs.size();
    h.stats.assign((size_t)nc * HS_COUNT, 0);
    for (int c = 0; c < nc; c++)
        if (c >= FIRST_PRIMATE_CIV && civs[c].alive && !civs[c].minor)
            for (int s = 0; s < HS_COUNT; s++) h.stats[(size_t)c * HS_COUNT + s] = histStat(c, s);
    // a new era for anyone is an event
    if (!history.empty() && history.back().stats.size() == h.stats.size())
        for (int c = FIRST_PRIMATE_CIV; c < nc; c++) {
            int was = history.back().stats[(size_t)c * HS_COUNT + HS_ERA], now = h.stats[(size_t)c * HS_COUNT + HS_ERA];
            if (civs[c].alive && !civs[c].minor && now > was)
                histEvent(HK_ERA, c, -1, -1, -1, "The " + civs[c].name + " entered the " + ERA_NAMES[now] + " era.");
        }
    // land that changed hands
    if (histOwner.size() != tiles.size()) histOwner.assign(tiles.size(), -1);
    for (size_t i = 0; i < tiles.size(); i++)
        if (tiles[i].owner != histOwner[i]) {
            h.tiles.push_back((int)i);
            h.tiles.push_back(tiles[i].owner);
            histOwner[i] = tiles[i].owner;
        }
    // cities founded, changing hands, or gone
    if (histCityOwner.size() < cities.size()) histCityOwner.resize(cities.size(), -2);
    for (auto& ci : cities) {
        int now = ci.alive ? ci.owner : -1;
        if (histCityOwner[ci.id] == now) continue;
        if (histCityOwner[ci.id] == -2 && now == -1) continue;  // never seen alive
        if (histCityOwner[ci.id] == -2 && turn > 0 && ci.owner >= FIRST_PRIMATE_CIV && !civs[ci.owner].minor)
            histEvent(HK_FOUND, ci.owner, -1, ci.x, ci.y, "The " + civs[ci.owner].name + " founded " + ci.name + ".");
        histCityOwner[ci.id] = now;
        h.cities.push_back({ci.id, now, ci.x, ci.y});
    }
    // religions founded since last time
    int known = 0;
    for (auto& e : histEvents) if (e.kind == HK_RELIGION) known++;
    for (size_t r = known; r < religions.size(); r++) {
        int f = religions[r].founder;
        histEvent(HK_RELIGION, f, -1, -1, -1, std::string(f >= 0 ? "The " + civs[f].name + " founded " : "A new faith: ") + RELIGION_NAMES[religions[r].nameIdx] + ".");
    }
    if (!history.empty() && history.back().turn == turn) history.back() = h;
    else history.push_back(h);
}
