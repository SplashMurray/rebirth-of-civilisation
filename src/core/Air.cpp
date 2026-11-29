// Rebirth of Civilisation - aircraft
// With Flight, the humans' warplanes are rebuilt. Aircraft are based in cities (up to four in each) and fly
// one mission a turn: a strike on units or a city within their range, or a move to another of their people's
// cities within twice that range. Fighters rise to meet enemy air strikes within their range, one interception
// each a turn; bombers hit hardest, especially against cities, but are easy prey for fighters. Defended cities
// and modern troops and ships fire flak back at any aircraft that attacks them. Aircraft cannot be attacked
// on the ground except by taking their city - and when a city falls, the aircraft based there are lost.
// SPDX-License-Identifier: MIT
#include "Game.h"
#include <algorithm>

int Game::airUnitsAt(int x, int y, int c, int exclude) const {
    int n = 0;
    forUnitsAt(x, y, [&](const Unit& o) {
        if (o.owner == c && o.id != exclude && g_units[o.type].air()) n++;
    });
    return n;
}

int Game::rebaseRange(const Unit& u) const { return g_units[u.type].range * 2; }

bool Game::canRebase(const Unit& u, int x, int y, std::string* why) const {
    auto fail = [&](const std::string& w) { if (why) *why = w; return false; };
    if (!g_units[u.type].air()) return fail("Only aircraft rebase");
    if (u.moves <= 0 || u.attacked) return fail("This aircraft has flown this turn");
    const City* ci = cityAt(x, y);
    if (!ci || ci->owner != u.owner) return fail("Aircraft can only be based in your own cities");
    if (x == u.x && y == u.y) return fail("Already based here");
    if (dist(u.x, u.y, x, y) > rebaseRange(u)) return fail("Too far: this aircraft can rebase up to " + std::to_string(rebaseRange(u)) + " tiles");
    if (airUnitsAt(x, y, u.owner, u.id) >= AIR_CAP) return fail(ci->name + " has no room: " + std::to_string(AIR_CAP) + " aircraft at most");
    return true;
}

bool Game::rebase(Unit& u, int x, int y) {
    if (!canRebase(u, x, y)) return false;
    u.x = x;
    u.y = y;
    u.moves = 0;
    u.acted = true;
    u.order = ORD_NONE;
    updateVisibility(u.owner);
    return true;
}

// How hard a tile hits back at an aircraft attacking it: a city with walls and its people's know-how, or
// the units there - modern ones carry anti-aircraft guns, older ones only their rifles and bows.
double Game::flakStrength(int attacker, int tx, int ty) const {
    if (const City* ci = cityAt(tx, ty)) {
        if (!atWar(attacker, ci->owner)) return 0;
        double f = cityStrength(*ci) * (hasTech(ci->owner, ID.tFlight) ? 0.3 : 0.12);
        return f;
    }
    double best = 0;
    forUnitsAt(tx, ty, [&](const Unit& o) {
        const UnitDef& od = g_units[o.type];
        if (!od.military() || od.air() || !atWar(attacker, o.owner)) return;
        int e = od.techId >= 0 ? g_techs[od.techId].era : 0;
        double f = unitStrength(o, false, false, tx, ty) * (e >= 6 ? 0.32 : e >= 5 ? 0.2 : 0.08);
        best = std::max(best, f);
    });
    return best;
}

// Enemy fighters that would rise to meet a strike on (tx, ty) by people c
const Unit* Game::interceptorFor(int c, int tx, int ty) const {
    const Unit* best = nullptr;
    for (auto& f : units) {
        const UnitDef& fd = g_units[f.type];
        if (!f.alive || !fd.interceptor || f.owner == c || !atWar(c, f.owner) || f.hp < 25 || f.interceptTurn == turn) continue;
        if (dist(f.x, f.y, tx, ty) > fd.range) continue;
        if (!best || fd.str * f.hp > g_units[best->type].str * best->hp) best = &f;
    }
    return best;
}

// An enemy fighter meets the incoming aircraft. Returns true if the attacker was shot down.
bool Game::airIntercept(Unit& u, int tx, int ty, CombatResult& res) {
    const Unit* fp = interceptorFor(u.owner, tx, ty);
    if (!fp) return false;
    Unit& f = units[fp->id];
    f.interceptTurn = turn;
    meet(u.owner, f.owner);
    double F = unitStrength(f, true, false, f.x, f.y), D = unitStrength(u, false, false, u.x, u.y);
    int toAtt = combatDamage(F, D), toFighter = combatDamage(D, F) / (g_units[u.type].interceptor ? 1 : 2);  // a bomber's gunners only half as deadly
    u.hp -= toAtt;
    f.hp = std::max(1, f.hp - toFighter);
    gainXP(f, 4, false);
    CombatFx fx;
    fx.attacker = f.id;
    fx.atkType = f.type;
    fx.atkOwner = f.owner;
    fx.ax = f.x; fx.ay = f.y; fx.tx = u.x; fx.ty = u.y;
    fx.ranged = true;
    fx.seq = ++combatSeq;
    fx.dmgDef = toAtt;
    fx.dmgAtt = toFighter;
    fx.defDied = u.hp <= 0;
    if (combatFx.size() >= 64) combatFx.erase(combatFx.begin());
    combatFx.push_back(fx);
    std::string an = g_units[u.type].name, fn = g_units[f.type].name;
    if (u.hp <= 0) {
        notify(u.owner, "Your " + an + " was shot down by a " + civs[f.owner].adjective + " " + fn + ".", tx, ty);
        notify(f.owner, "Your " + fn + " shot down a " + civs[u.owner].adjective + " " + an + ".", f.x, f.y);
        addGreatPoints(f.owner, GK_WARLEADER, 6);
        addWeariness(u.owner, 3);
        res.happened = true;
        res.attackerDied = true;
        res.dmgToAtt = toAtt;
        killUnit(u);
        return true;
    }
    notify(u.owner, "Your " + an + " fought off a " + civs[f.owner].adjective + " " + fn + " (took " + std::to_string(toAtt) + ").", tx, ty);
    notify(f.owner, "Your " + fn + " intercepted a " + civs[u.owner].adjective + " " + an + " (dealt " + std::to_string(toAtt) + ").", f.x, f.y);
    return false;
}

// ------------------------------------------------------------ AI
int Game::aiBestAir(int c, bool fighter) const {
    int best = -1, bs = -1;
    for (int t : availableUnits(c)) {
        const UnitDef& d = g_units[t];
        if (!d.air() || d.interceptor != fighter) continue;
        int s = fighter ? d.str : d.rstr;
        if (s > bs) { bs = s; best = t; }
    }
    return best;
}

bool Game::aiEnemyFlies(int c) const {
    for (auto& u : units)
        if (u.alive && g_units[u.type].air() && u.owner != c && atWar(c, u.owner)) return true;
    return false;
}

int Game::aiAirWant(int c, bool warNow) const {
    if (aiBestAir(c, true) < 0 && aiBestAir(c, false) < 0) return 0;
    int n = numCities(c), sk = skillOf(c);
    int want = sk == 0 ? n / 4 : n / 3 + 1;
    if (warNow) want += sk >= 2 ? n / 2 + 1 : n / 3;
    // the enemy flies: more fighters to meet them
    if (aiEnemyFlies(c)) want += 1;
    return std::min(want, n * AIR_CAP);
}

void Game::aiAir(Unit& uref) {
    int uid = uref.id;
    auto U = [&]() -> Unit& { return units[uid]; };
    int c = U().owner;
    const UnitDef& d = g_units[U().type];
    int sk = skillOf(c);
    if (U().moves <= 0 || U().attacked) return;
    bool atWarAny = false;
    for (int o = 0; o < (int)civs.size(); o++)
        if (o != c && civs[o].alive && atWar(c, o) && o >= FIRST_PRIMATE_CIV) atWarAny = true;
    // based in a lost or foreign tile (should not happen): fly home
    const City* base = cityAt(U().x, U().y);
    auto nearestBase = [&](int fromX, int fromY, bool reachable) -> const City* {
        const City* b = nullptr;
        for (auto& ci : cities)
            if (ci.alive && ci.owner == c && airUnitsAt(ci.x, ci.y, c, uid) < AIR_CAP && (!reachable || dist(ci.x, ci.y, U().x, U().y) <= rebaseRange(U())) &&
                (!b || dist(ci.x, ci.y, fromX, fromY) < dist(b->x, b->y, fromX, fromY)))
                b = &ci;
        return b;
    };
    if (!base || base->owner != c) {
        if (const City* h = nearestBase(U().x, U().y, true)) rebase(U(), h->x, h->y);
        return;
    }
    if (U().hp < (sk == 0 ? 35 : 55)) return;  // rest and repair

    // 1. a strike worth making
    int bx = -1, by = -1;
    double bv = 0;
    auto consider = [&](int tx, int ty, double v) {
        if (v <= bv || !canAttack(U(), tx, ty)) return;
        // fighters waiting to pounce, and flak, make a strike costlier
        if (sk >= 1) {
            if (const Unit* f = interceptorFor(c, tx, ty)) {
                double F = g_units[f->type].str * f->hp / 100.0, D = d.str * U().hp / 100.0;
                if (F > D * (d.interceptor ? 1.1 : 0.7)) return;
            }
            double flak = flakStrength(c, tx, ty);
            if (flak > 0 && combatDamage(flak, unitStrength(U(), false, false, U().x, U().y)) >= U().hp - 15) return;
        }
        bv = v; bx = tx; by = ty;
    };
    {
        double A = unitStrength(U(), true, true, U().x, U().y);
        for (auto& e : units) {
            if (!e.alive || !atWar(c, e.owner) || g_units[e.type].air() || cityAt(e.x, e.y)) continue;
            if (dist(e.x, e.y, U().x, U().y) > d.range) continue;
            double D = unitStrength(e, false, false, e.x, e.y);
            double dmg = 30.0 * std::pow(A / std::max(1.0, D), 1.25);
            double v = dmg + (dmg >= e.hp ? 80 : 0) + (g_units[e.type].naval() ? 10 : 0);
            // a threat to one of our cities is worth more
            for (auto& ci : cities)
                if (ci.alive && ci.owner == c && dist(ci.x, ci.y, e.x, e.y) <= 3) { v += 25; break; }
            if (g_units[e.type].civilian()) v = 40;
            consider(e.x, e.y, v);
        }
        if (!d.interceptor) {  // bombers soften up enemy cities, above all the war plan's target
            for (auto& ci : cities) {
                if (!ci.alive || !atWar(c, ci.owner) || dist(ci.x, ci.y, U().x, U().y) > d.range) continue;
                double v = 30 + (100 - ci.hp * 100 / std::max(1, cityMaxHP(ci))) * 0.4;
                if (c < (int)aiPlans.size() && aiPlans[c].target == ci.id) v += 40;
                if (ci.owner == CIV_FERAL) v -= 10;
                consider(ci.x, ci.y, v);
            }
        }
    }
    // fighters stay on watch if enemy bombers could come for us
    bool enemyAir = false;
    for (auto& e : units)
        if (e.alive && g_units[e.type].air() && atWar(c, e.owner) && dist(e.x, e.y, U().x, U().y) <= g_units[e.type].range + d.range) enemyAir = true;
    if (bx >= 0 && (!d.interceptor || !enemyAir || bv >= 80)) {
        attack(U(), bx, by);
        return;
    }
    if (!atWarAny) return;

    // 2. move closer to the fighting: bombers toward the enemy, fighters to our most threatened city
    int gx = -1, gy = -1;
    if (d.interceptor) {
        double worst = 0;
        for (auto& ci : cities) {
            if (!ci.alive || ci.owner != c) continue;
            double t = 0;
            for (auto& e : units)
                if (e.alive && atWar(c, e.owner) && g_units[e.type].military() && dist(e.x, e.y, ci.x, ci.y) <= (g_units[e.type].air() ? g_units[e.type].range : 4))
                    t += g_units[e.type].air() ? 2 : 1;
            if (t > worst) { worst = t; gx = ci.x; gy = ci.y; }
        }
    } else {
        int td = 1 << 20;
        if (c < (int)aiPlans.size() && aiPlans[c].target >= 0 && cities[aiPlans[c].target].alive) {
            gx = cities[aiPlans[c].target].x;
            gy = cities[aiPlans[c].target].y;
        } else
            for (auto& ci : cities)
                if (ci.alive && atWar(c, ci.owner) && ci.owner >= FIRST_PRIMATE_CIV && dist(ci.x, ci.y, U().x, U().y) < td) {
                    td = dist(ci.x, ci.y, U().x, U().y);
                    gx = ci.x; gy = ci.y;
                }
    }
    if (gx < 0 || dist(gx, gy, U().x, U().y) <= (d.interceptor ? 0 : d.range - 1)) return;
    // the base within reach closest to the goal (for a bomber: not so close that it sits under the guns)
    const City* best = nullptr;
    int bd = dist(gx, gy, U().x, U().y);
    for (auto& ci : cities) {
        if (!ci.alive || ci.owner != c || !canRebase(U(), ci.x, ci.y)) continue;
        int dd = dist(gx, gy, ci.x, ci.y);
        if (!d.interceptor && dd < 2) continue;
        if (dd < bd) { bd = dd; best = &ci; }
    }
    if (best) rebase(U(), best->x, best->y);
}
