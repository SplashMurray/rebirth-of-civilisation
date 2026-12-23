// Rebirth of Civilisation - how the computer players go to war
// A people that has made up its mind to attack first looks for a city its army can really march (or paddle) to,
// gathers troops just outside the victim's borders, and declares war only when they stand ready. If the army
// cannot be raised in time, or the moment has passed, the plan is dropped and nobody is any the wiser.
// SPDX-License-Identifier: MIT
#include "Game.h"
#include <algorithm>

static const int INVASION_REACH = 20;  // the longest march, in tiles, an invasion is planned over (steam and later ages: 26)

void Game::noteClash(int a, int b) {
    if (a < FIRST_PRIMATE_CIV || b < FIRST_PRIMATE_CIV) return;
    for (auto p : {std::make_pair(a, b), std::make_pair(b, a)}) {
        std::vector<int>& v = civs[p.first].lastClash;
        if (v.size() < civs.size()) v.resize(civs.size(), -1);
        v[p.second] = turn;
    }
}

int Game::idleWar(int a, int b) const {
    if (!civs[a].war[b]) return 0;
    int last = civs[a].warSince[b];
    if ((size_t)b < civs[a].lastClash.size()) last = std::max(last, civs[a].lastClash[b]);
    return turn - last;
}

bool Game::aiInvasionRoute(int c, int o, int* city, int* rx, int* ry) {
    // the way there as it will be once war opens the borders
    uint8_t w1 = civs[c].war[o], w2 = civs[o].war[c];
    civs[c].war[o] = civs[o].war[c] = 1;
    int reach = INVASION_REACH + (era(c) >= 6 ? 6 : 0);
    double bs = 1e9;
    for (auto& T : cities) {
        if (!T.alive || T.owner != o) continue;
        const City* home = nullptr;
        for (auto& m : cities)
            if (m.alive && m.owner == c && (!home || dist(m.x, m.y, T.x, T.y) < dist(home->x, home->y, T.x, T.y))) home = &m;
        if (!home || dist(home->x, home->y, T.x, T.y) > reach - 4) continue;
        Unit probe;
        probe.type = ID.uWarband;
        probe.owner = c;
        probe.x = home->x; probe.y = home->y;
        std::vector<Pt> path = findPath(probe, T.x, T.y, true);
        if (path.empty() || (int)path.size() > reach) continue;
        int sea = 0;
        Pt spot = {home->x, home->y};
        for (auto& p : path) {
            if (isWater(p.x, p.y)) { sea++; continue; }
            if (at(p.x, p.y).owner == o) break;
            if (!cityAt(p.x, p.y)) spot = p;  // the last open ground before their border
        }
        double s = (double)path.size() + sea * 1.5 + cityStrength(T) / 25.0 + T.walls / 40.0 + (T.capital ? 4 : 0) - (T.origOwner == c ? 15 : 0);
        if (s < bs) { bs = s; *city = T.id; *rx = spot.x; *ry = spot.y; }
    }
    civs[c].war[o] = w1;
    civs[o].war[c] = w2;
    return bs < 1e9;
}

int Game::aiPrepNeed(int c) const {
    const Civ& cv = civs[c];
    int need = skillOf(c) == 0 ? 3 : 4;
    if (cv.warPrepCity >= 0) {
        const City& T = cities[cv.warPrepCity];
        need += T.pop / 4 + (T.walls > 0 ? 1 : 0);
    }
    return std::min(need, 9);
}

bool Game::aiPrepareWar(int c, int o) {
    Civ& cv = civs[c];
    int city = -1, rx = -1, ry = -1;
    if (!isMajor(c) || !isMajor(o) || !aiInvasionRoute(c, o, &city, &rx, &ry)) return false;
    cv.warPrep = o;
    cv.warPrepCity = city;
    cv.warPrepX = rx; cv.warPrepY = ry;
    cv.warPrepSince = turn;
    cv.warPrepSeen = false;
    return true;
}

void Game::aiPrepTurn(int c) {
    Civ& cv = civs[c];
    if (cv.warPrep < 0) return;
    int o = cv.warPrep;
    auto drop = [&] { cv.warPrep = cv.warPrepCity = cv.warPrepX = cv.warPrepY = -1; };
    bool wars = false;
    for (int x = FIRST_PRIMATE_CIV; x < (int)civs.size(); x++) if (cv.war[x] && civs[x].alive && !civs[x].minor) wars = true;
    const PrimateDef* pd = primate(c);
    bool sworn = (hasAgreement(AG_FRIENDSHIP, c, o) || hasAgreement(AG_DEFENSIVE, c, o)) && !(pd && pd->loyalty <= 2);
    // attacked by someone, sworn friends by now, or no longer the stronger: another time
    if (wars || !civs[o].alive || !canDeclareWar(c, o) || sworn || opinion(c, o) >= 25 || numCities(c) == 0 ||
        militaryPower(c) * 10 < militaryPower(o) * (skillOf(c) == 0 ? 8 : 10) || turn - cv.warPrepSince > dur(35)) {
        drop();
        return;
    }
    if (cv.warPrepCity < 0 || !cities[cv.warPrepCity].alive || cities[cv.warPrepCity].owner != o || (turn - cv.warPrepSince) % 8 == 7) {
        if (!aiInvasionRoute(c, o, &cv.warPrepCity, &cv.warPrepX, &cv.warPrepY)) { drop(); return; }  // borders move, cities change hands
    }
    int army = 0, seen = 0, shooters = 0;
    for (auto& u : units) {
        const UnitDef& d = g_units[u.type];
        if (!u.alive || u.owner != c || !d.landMilitary() || d.cls == UnitClass::Recon || dist(u.x, u.y, cv.warPrepX, cv.warPrepY) > 3) continue;
        if (u.hp >= 50) { army++; if (d.ranged()) shooters++; }
        if (civs[o].visible.size() == tiles.size() && civs[o].visible[idx(u.x, u.y)]) seen++;
    }
    if (seen >= 2 && !cv.warPrepSeen && human(o)) {
        cv.warPrepSeen = true;
        const City& T = cities[cv.warPrepCity];
        notify(o, "Your lookouts report " + cv.adjective + " troops gathering beyond the border near " + T.name + ".", cv.warPrepX, cv.warPrepY);
    }
    int need = aiPrepNeed(c) - (turn - cv.warPrepSince > dur(18) ? 2 : 0);  // long enough: go with what there is
    bool walls = cities[cv.warPrepCity].walls > 0 && skillOf(c) >= 1;
    if (army >= need && (!walls || shooters > 0 || turn - cv.warPrepSince > dur(20))) {
        drop();
        declareWar(c, o);
    }
}

bool Game::aiMusterUnit(Unit& uref) {
    int c = uref.owner;
    if (c < FIRST_PRIMATE_CIV || civs[c].warPrep < 0) return false;
    Unit& u = uref;
    const UnitDef& d = g_units[u.type];
    if (!d.landMilitary() || d.cls == UnitClass::Recon || u.carrier >= 0 || u.hp < 60) return false;
    const Civ& cv = civs[c];
    int d0 = dist(u.x, u.y, cv.warPrepX, cv.warPrepY);
    if (d0 <= 2 && !isWater(u.x, u.y) && !cityAt(u.x, u.y)) { u.order = ORD_FORTIFY; return true; }
    if (d0 > 24) return false;
    // a free place in the camp that nobody else is making for
    int bx = -1, by = -1, bd = 1 << 20;
    for (auto& p : ring(cv.warPrepX, cv.warPrepY, 3)) {
        const Tile& t = at(p.x, p.y);
        if (t.mountain || isWater(p.x, p.y) || t.owner == cv.warPrep || cityAt(p.x, p.y) || !canEnter(u, p.x, p.y)) continue;
        bool taken = false;
        for (auto& q : units) if (q.alive && q.id != u.id && q.owner == c && q.order == ORD_GOTO && q.gx == p.x && q.gy == p.y) { taken = true; break; }
        if (taken) continue;
        int s = dist(p.x, p.y, cv.warPrepX, cv.warPrepY) * 3 + dist(p.x, p.y, u.x, u.y);
        if (s < bd) { bd = s; bx = p.x; by = p.y; }
    }
    if (bx < 0) return false;
    if (bx == u.x && by == u.y) { u.order = ORD_FORTIFY; return true; }
    if (findPath(u, bx, by).empty()) return false;
    u.order = ORD_GOTO; u.gx = bx; u.gy = by;
    continueGoto(u);
    return true;
}
