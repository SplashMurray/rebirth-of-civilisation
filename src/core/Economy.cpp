// Rebirth of Civilisation - the treasury and the upkeep of armies
// Before Currency a people keeps its wealth as FOOD STORES - once it has a Food Cache to keep them in, at least one, somewhere:
// from then on each city puts by 1 food a turn, and 1 more for every 3
// citizens, and 3% of what is in store spoils every turn. The stores are the treasury - they pay for soldiers and can be traded in deals (peace above all) - and
// when Currency is discovered they become the first gold, one for one.
//
// Soldiers, ships, aircraft and spotters cost upkeep: a people supports 2 units for free, and 2 more for every city;
// every unit beyond that costs 1 a turn, more for the costly ones of later ages (1 + cost / 120). A treasury that
// runs dry cannot feed its army: the costliest units are disbanded until the books balance.
//
// A city with nothing left to build can work for PROSPERITY: a fifth of its production goes into the treasury - or, from
// Writing, Storytelling and Symbols, for SCHOLARSHIP, FESTIVITIES or OFFERINGS: a fifth as science, culture or faith.
// Until a people has somewhere to keep its stores (or coin), its soldiers cost nothing.
// SPDX-License-Identifier: MIT
#include "Game.h"
#include <algorithm>

bool Game::paysUpkeep(const Unit& u) const {
    if (!u.alive || u.owner < FIRST_PRIMATE_CIV || civs[u.owner].minor || civs[u.owner].feral) return false;
    const UnitDef& d = g_units[u.type];
    return d.military() || d.support();
}

int Game::upkeepOf(const Unit& u) const { return 1 + g_units[u.type].cost / 120; }

int Game::unitSupply(int c) const { return 2 + 2 * numCities(c); }

bool Game::hasTreasury(int c) const {
    if (hasGold(c)) return true;
    static const int cache = buildingIndex("Food Cache");
    for (auto& ci : cities) if (ci.alive && ci.owner == c && ci.has[cache]) return true;
    return false;
}

int Game::buildingStores(const City& city) const {
    int n = 0;
    for (size_t b = 0; b < g_buildings.size(); b++) if (city.has[b]) n += g_buildings[b].stores;
    return n;
}

int Game::unitUpkeep(int c) const {
    if (c < FIRST_PRIMATE_CIV || civs[c].minor || civs[c].feral || !hasTreasury(c)) return 0;  // no stores, nothing to pay with yet
    std::vector<int> costs;
    for (auto& u : units)
        if (u.owner == c && paysUpkeep(u)) costs.push_back(upkeepOf(u));
    int free = unitSupply(c);
    if ((int)costs.size() <= free) return 0;
    std::sort(costs.begin(), costs.end());  // the free places go to the dearest units
    int total = 0;
    for (size_t i = 0; i + free < costs.size(); i++) total += costs[i];
    return total;
}

int Game::storesIncome(const City& city) const { return 1 + city.pop / 3; }

const char* Game::projectName(int id) {
    static const char* N[PRJ_COUNT] = {"Repair Walls", "Prosperity", "Scholarship", "Festivities", "Offerings"};
    return id >= 0 && id < PRJ_COUNT ? N[id] : "";
}

int Game::projectTech(int id) {
    static const int T[PRJ_COUNT] = {-1, -1, techIndex("Writing"), techIndex("Storytelling"), techIndex("Symbols")};
    return id >= 0 && id < PRJ_COUNT ? T[id] : -1;
}

int Game::prosperityOf(const City& city) const {
    return city.buildKind == BK_PROJECT && city.buildId == PRJ_PROSPERITY ? std::max(0, city.yields.prod) / 5 : 0;
}

std::string Game::treasuryName(int c) const { return hasGold(c) ? "Gold" : "Food stores"; }

std::string Game::treasuryAmount(int c, int amount) const {
    return std::to_string(amount) + (hasGold(c) ? " gold" : " food");
}

void Game::payUpkeep(int c) {
    Civ& cv = civs[c];
    if (cv.gold >= 0) return;
    // the treasury is empty: disband the costliest soldiers - those far from danger first - until the books balance
    int lost = 0;
    std::string names;
    while (cv.gold < 0) {
        Unit* worst = nullptr;
        int ws = -1;
        for (auto& u : units) {
            if (u.owner != c || !paysUpkeep(u)) continue;
            int s = upkeepOf(u) * 10;
            const City* here = cityAt(u.x, u.y);
            if (here && here->owner == c) s -= 5;  // the garrison goes last
            if (s > ws) { ws = s; worst = &u; }
        }
        if (!worst || unitUpkeep(c) == 0) break;
        int before = unitUpkeep(c);
        if (lost < 3) names += (names.empty() ? "" : ", ") + g_units[worst->type].name;
        killUnit(*worst);
        lost++;
        cv.gold += std::max(1, before - unitUpkeep(c)) * 5;  // each disbanded unit saves a few turns of upkeep
    }
    cv.gold = std::max(0, cv.gold);
    if (lost > 0)
        notify(c, "Your " + std::string(hasGold(c) ? "treasury is empty" : "food stores are empty") + ": " + std::to_string(lost) +
                  (lost == 1 ? " unit could not be paid and has" : " units could not be paid and have") + " gone home (" + names +
                  (lost > 3 ? "..." : "") + "). Build fewer soldiers, found more cities or work for Prosperity.");
}

// the AI: how much more upkeep one more unit of this type would cost
int Game::extraUpkeep(int c, int unitType) const {
    int n = 0;
    for (auto& u : units) if (u.owner == c && paysUpkeep(u)) n++;
    for (auto& ci : cities)
        if (ci.alive && ci.owner == c && ci.buildKind == BK_UNIT && (g_units[ci.buildId].military() || g_units[ci.buildId].support())) n++;
    return n + 1 > unitSupply(c) ? 1 + g_units[unitType].cost / 120 : 0;
}

// the AI: dismiss the weakest soldiers when the army costs more than the treasury can bear (in peacetime)
void Game::aiTrimArmy(int c) {
    Civ& cv = civs[c];
    if (cv.goldPerTurn >= 0 || cv.gold > -cv.goldPerTurn * 10) return;
    for (int o = FIRST_PRIMATE_CIV; o < (int)civs.size(); o++) if (cv.war[o] && civs[o].alive) return;
    Unit* weakest = nullptr;
    for (auto& u : units) {
        if (u.owner != c || !paysUpkeep(u) || u.carrier >= 0) continue;
        const UnitDef& d = g_units[u.type];
        if (!weakest || std::max(d.str, d.rstr) < std::max(g_units[weakest->type].str, g_units[weakest->type].rstr)) weakest = &u;
    }
    if (weakest) killUnit(*weakest);
}

// the AI: gold beyond a reserve (more in wartime, more for a big army) is spent finishing buildings, cheapest first -
// a hoard wins nothing
void Game::aiSpend(int c) {
    Civ& cv = civs[c];
    int sk = skillOf(c);
    if (sk == 0 || !hasGold(c)) return;
    bool war = false;
    for (int o = FIRST_PRIMATE_CIV; o < (int)civs.size(); o++) if (cv.war[o] && civs[o].alive && !civs[o].minor) war = true;
    int reserve = sc(100) + 80 * era(c) + 15 * unitUpkeep(c) + (war ? sc(150) : 0) + (sk == 1 ? sc(150) : 0);
    for (int guard = 0; guard < 6; guard++) {
        City* best = nullptr;
        int bc = 0;
        for (auto& ci : cities) {
            if (!ci.alive || ci.owner != c || ci.buildKind != BK_BUILDING) continue;
            if (g_buildings[ci.buildId].wonder || g_buildings[ci.buildId].special == BSpecial::Victory) continue;
            int cost = buyCost(ci);
            if (cost <= 0 || cv.gold - cost < reserve) continue;
            if (!best || cost < bc) { best = &ci; bc = cost; }
        }
        if (!best || !buy(*best)) break;
    }
    // what is still left beyond half again the reserve funds research
    int spare = cv.gold - reserve * 3 / 2;
    if (spare > 0 && cv.research >= 0) fundResearch(c, std::min(grantRoom(c), spare / GRANT_RATE));
}

// a Nuclear Plant melts down now and then: fallout on the land around the city
void Game::meltdowns(int c) {
    static const int plant = buildingIndex("Nuclear Plant");
    for (auto& ci : cities) {
        if (!ci.alive || ci.owner != c || !ci.has[plant] || !rng.chance(0.003 * 100 / std::max(1, speedPct))) continue;
        for (auto& p : ring(ci.x, ci.y, 1)) {
            if (isWater(p.x, p.y) || (p.x == ci.x && p.y == ci.y)) continue;
            Tile& t = at(p.x, p.y);
            if (t.fallout < 2) t.fallout = 2;
        }
        for (int v : viewers())
            if (v == c || civs[v].met[c]) notify(v, "MELTDOWN: the Nuclear Plant of " + ci.name + " has melted down. Fallout covers the land around the city.", ci.x, ci.y);
    }
}

int Game::grantRoom(int c) const {
    const Civ& cv = civs[c];
    if (!hasGold(c) || cv.research < 0 || (c >= FIRST_PRIMATE_CIV && !hasTrait(c, TR_NEOCORTEX))) return 0;
    int used = cv.grantTurn == turn ? cv.granted : 0;
    return std::max(0, std::min(cv.sciencePerTurn / 5 - used, techCost(cv.research) - cv.techProgress[cv.research]));
}

bool Game::fundResearch(int c, int science) {
    Civ& cv = civs[c];
    science = std::min(science, grantRoom(c));
    if (science <= 0 || cv.gold < science * GRANT_RATE) return false;
    cv.gold -= science * GRANT_RATE;
    if (cv.grantTurn != turn) { cv.grantTurn = turn; cv.granted = 0; }
    cv.granted += science;
    addScience(c, science);
    return true;
}
