// Rebirth of Civilisation - land in deals: single tiles change hands along a shared border
// A tile can be given if it touches the taker's land, is not at the gates of (next to) one of the giver's own cities, and
// lies within LAND_REACH of a city of the taker's. In war it goes only with peace, as cities do.
// SPDX-License-Identifier: MIT
#include "Game.h"
#include <algorithm>

static const int LAND_REACH = 5;

static int nearestCity(const Game& g, int c, int x, int y, int* id = nullptr) {
    int best = 99;
    for (auto& ci : g.cities) {
        if (!ci.alive || ci.owner != c) continue;
        int d = g.dist(ci.x, ci.y, x, y);
        if (d < best) { best = d; if (id) *id = ci.id; }
    }
    return best;
}

// Could this tile ever pass between the two? (war, peace and embargoes are dealItemValid's business)
bool Game::tileCedable(int giver, int taker, int i, std::string* why) const {
    auto fail = [&](const char* m) { if (why) *why = m; return false; };
    if (i < 0 || i >= (int)tiles.size() || !isMajor(giver) || !isMajor(taker) || giver == taker) return fail("Not possible");
    const Tile& t = tiles[i];
    int x = i % W, y = i / W;
    if (t.owner != giver) return fail("That land is not theirs to give");
    if (cityAt(x, y)) return fail("A city stands here: cities change hands only in a peace treaty");
    Pt nb[6];
    int n = neighbors(x, y, nb);
    bool border = false, gates = false;
    for (int k = 0; k < n; k++) {
        if (at(nb[k].x, nb[k].y).owner == taker) border = true;
        const City* ci = cityAt(nb[k].x, nb[k].y);
        if (ci && ci->owner == giver) gates = true;
    }
    if (!border) return fail("Only land along your shared border can be traded");
    if (gates) return fail("The land at a city's gates is never traded");
    if (nearestCity(*this, taker, x, y) > LAND_REACH) return fail("Too far from the new owner's cities");
    return true;
}

std::vector<int> Game::borderTiles(int giver, int taker) const {
    std::vector<int> out;
    if (!isMajor(giver) || !isMajor(taker)) return out;
    for (int i = 0; i < (int)tiles.size(); i++)
        if (tiles[i].owner == giver && tileCedable(giver, taker, i)) out.push_back(i);
    return out;
}

// What a tile is worth to civ c, in gold: its yields, and far more for a resource c knows of - most for a strategic one
// it lacks and can use, then a luxury it lacks, then further sources of either, then crops and bonus resources.
double Game::tileWorth(int c, int i) const {
    const Tile& t = tiles[i];
    int x = i % W, y = i / W;
    Yields v = tileYields(c, x, y);
    double land = 12 + v.food * 3 + v.prod * 3 + v.gold * 2 + v.sci * 3 + v.cult * 3 + v.faith * 2;
    if (t.imp != IMP_NONE) land += 6;
    if (t.owner == c && nearestCity(*this, c, x, y) <= 2) land *= 1.25;  // the heart of a city's fields
    if (nearestCity(*this, c, x, y) > 3) land *= 0.4;                    // no city of ours could work it
    double w = land * (1 + 0.2 * era(c));
    if (t.feature == F_WONDER) w += 100;
    if (resourceVisible(c, x, y) && t.res != R_SCRAP) {
        const ResourceDef& rd = g_resources[t.res];
        int others = resourceCount(c, t.res) - (t.owner == c && resourceTapped(x, y) ? 1 : 0);
        if (rd.kind == RK_STRATEGIC) {
            bool useful = false;
            for (auto& u : g_units) for (int need : u.needs) if (need == t.res && hasTech(c, u.techId)) useful = true;
            for (auto& b : g_buildings) for (int need : b.needs) if (need == t.res && hasTech(c, b.techId)) useful = true;
            w += others > 0 ? 80 : useful ? 200 : 110;
        } else if (rd.kind == RK_LUXURY) w += others > 0 ? 55 : 140;
        else w += 30;
    }
    return w;
}

std::string Game::tileText(int i, int viewer) const {
    const Tile& t = tiles[i];
    int x = i % W, y = i / W;
    std::string what = t.feature == F_WONDER && t.natural >= 0 ? g_naturals[t.natural].name : t.mountain ? "Mountains" : t.hills ? "Hills" : g_terrain[t.terrain].name;
    if (t.res != R_NONE && resourceVisible(viewer, x, y)) what = g_resources[t.res].name + ", " + what;
    std::string near = t.city >= 0 && t.city < (int)cities.size() ? " near " + cities[t.city].name : "";
    return "land" + near + " (" + what + ")";
}

void Game::cedeTile(int i, int giver, int taker) {
    Tile& t = tiles[i];
    int x = i % W, y = i / W, id = -1;
    nearestCity(*this, taker, x, y, &id);
    if (t.owner != giver || id < 0) return;  // already gone, e.g. along with a city in the same treaty
    int old = t.city;
    std::string what = tileText(i, giver), whatTaker = tileText(i, taker);
    claimTile(cities[id], x, y);
    for (auto& u : units)  // work on what is now foreign soil stops
        if (u.alive && u.owner == giver && u.x == x && u.y == y && (u.order == ORD_BUILD || u.order == ORD_EXCAVATE || u.order == ORD_DECON)) u.order = ORD_NONE;
    if (old >= 0 && cities[old].alive) computeCity(cities[old]);
    computeCity(cities[id]);
    notify(giver, "You ceded " + what + " to the " + civs[taker].name + ".", x, y);
    notify(taker, "The " + civs[giver].name + " ceded " + whatTaker + " to you.", x, y);
}

// The tile whose passing would gain the taker the most over what it costs the giver (-1: none).
// resourceOnly: only tiles with a resource the taker knows of
int Game::bestBorderTile(int giver, int taker, bool resourceOnly) const {
    int best = -1;
    double bs = 0;
    for (int i : borderTiles(giver, taker)) {
        if (resourceOnly && (tiles[i].res == R_SCRAP || !resourceVisible(taker, i % W, i / W))) continue;
        double s = tileWorth(taker, i) - tileWorth(giver, i);
        if (best < 0 || s > bs) { best = i; bs = s; }
    }
    return best;
}

// The AI: an offer of gold (or food) for a neighbour's tile with a resource on it. False if there is none worth it.
bool Game::aiLandOffer(int c, int o, Deal& d) const {
    int i = bestBorderTile(o, c, true);
    if (i < 0) return false;
    d = Deal();
    d.a = c; d.b = o;
    d.items.push_back({DI_TILE, o, i});
    double mine = dealValue(c, d);
    if (mine <= 0) return false;
    const PrimateDef* pd = primate(c);
    int most = std::min(civs[c].gold / 2, (int)(tileWorth(c, i) / (1.0 + (pd ? pd->greed : 5) / 20.0)));
    int price;
    if (human(o)) price = most * 4 / 5;
    else {  // another computer player: exactly what it would take
        double theirs = dealValue(o, d);
        if (theirs < -1e8) return false;
        price = std::max(5, (int)(6 - theirs) + 1);
    }
    if (price < 5 || price > most) return false;
    d.items.push_back({DI_GOLD, c, price});
    return true;
}
