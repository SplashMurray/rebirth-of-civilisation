// Rebirth of Civilisation - how the computer players explore
// Scouts and explorer ships head for whichever reachable spot would reveal the most unknown tiles for the
// least travel, keep apart from each other's goals, and steer clear of danger. Cities build a scout while
// there is reachable land still unknown, and coastal peoples keep a ship or two exploring until the seas
// around them are charted and every other people has been met.
// SPDX-License-Identifier: MIT
#include "Game.h"
#include <deque>

namespace {
bool hostileTo(const Game& g, int c, int o) {
    if (o == c) return false;
    if (o < FIRST_PRIMATE_CIV) return true;  // ferals and other wild things
    return g.atWar(c, o);
}
}  // namespace

// How many unknown tiles would be seen from (x, y)
int Game::unknownAround(int c, int x, int y, int r) const {
    const Civ& cv = civs[c];
    int n = 0;
    for (auto& p : ring(x, y, r))
        if (!cv.explored[idx(p.x, p.y)]) n++;
    return n;
}

bool Game::aiExploreTarget(const Unit& u, int& tx, int& ty, int maxSteps) const {
    int c = u.owner;
    const UnitDef& d = g_units[u.type];
    bool naval = d.naval();
    int N = W * H, sight = sightRange(u);
    std::vector<int> steps(N, -1);
    std::deque<int> q;
    int s = idx(u.x, u.y);
    steps[s] = 0;
    q.push_back(s);
    // where the other explorers of this people are already heading
    std::vector<Pt> claimed;
    for (auto& o : units)
        if (o.alive && o.owner == c && o.id != u.id && o.order == ORD_GOTO &&
            (g_units[o.type].cls == UnitClass::Recon || (g_units[o.type].naval() && o.explorer)))
            claimed.push_back({o.gx, o.gy});
    // tiles near hostile fighters are no place for an explorer
    std::vector<uint8_t> danger(N, 0);
    for (auto& e : units)
        if (e.alive && hostileTo(*this, c, e.owner) && g_units[e.type].military() && g_units[e.type].naval() == naval)
            for (auto& p : ring(e.x, e.y, naval ? 1 : 2)) danger[idx(p.x, p.y)] = 1;
    double best = 0;
    tx = ty = -1;
    while (!q.empty()) {
        int cur = q.front();
        q.pop_front();
        int cx = cur % W, cy = cur / W, st = steps[cur];
        if (st > 0 && !danger[cur]) {
            int gain = unknownAround(c, cx, cy, sight);
            if (gain > 0) {
                double v = gain / (st + 3.0);
                for (auto& p : claimed)
                    if (dist(p.x, p.y, cx, cy) <= sight + 2) { v *= 0.25; break; }
                if (v > best) { best = v; tx = cx; ty = cy; }
            }
        }
        if (st >= maxSteps) continue;
        Pt nb[6];
        int n = neighbors(cx, cy, nb);
        for (int k = 0; k < n; k++) {
            int ni = idx(nb[k].x, nb[k].y);
            if (steps[ni] >= 0) continue;
            if (moveCost(u, cx, cy, nb[k].x, nb[k].y) < 0) continue;
            if (!naval && isWater(nb[k].x, nb[k].y)) continue;  // explorers on foot keep to the land
            const City* ci = cityAt(nb[k].x, nb[k].y);
            if (ci && ci->owner != c) continue;
            bool blocked = false;
            forUnitsAt(nb[k].x, nb[k].y, [&](const Unit& o) { if (o.owner != c) blocked = true; });
            if (blocked) continue;
            steps[ni] = st + 1;
            q.push_back(ni);
        }
    }
    return tx >= 0;
}

// Unknown tiles this people could still reach: on foot from its cities (water = false), or by sea from its
// coasts (water = true, and the open ocean only once it can build an ocean-going ship). Worked out once a turn.
int Game::aiFrontier(int c, bool water) const {
    if (c < 0 || c >= (int)civs.size()) return 0;
    if ((int)aiFrontierCache.size() < (int)civs.size()) aiFrontierCache.resize(civs.size(), {-1, 0, 0});
    auto& fc = aiFrontierCache[c];
    if (fc[0] != turn) {
        const Civ& cv = civs[c];
        int N = W * H;
        bool ocean = false;
        for (int t : availableUnits(c))
            if (g_units[t].naval() && g_units[t].ocean) ocean = true;
        for (int pass = 0; pass < 2; pass++) {
            std::vector<uint8_t> seen(N, 0);
            std::deque<int> q;
            Unit probe;
            probe.owner = c;
            probe.type = uniqueFor(c, ID.uScout);
            for (auto& ci : cities) {
                if (!ci.alive || ci.owner != c) continue;
                if (pass == 0) { int i = idx(ci.x, ci.y); if (!seen[i]) { seen[i] = 1; q.push_back(i); } }
                else {
                    Pt nb[6];
                    int n = neighbors(ci.x, ci.y, nb);
                    for (int k = 0; k < n; k++) {
                        int i = idx(nb[k].x, nb[k].y);
                        if (isWater(nb[k].x, nb[k].y) && !seen[i]) { seen[i] = 1; q.push_back(i); }
                    }
                }
            }
            int unknown = 0;
            while (!q.empty()) {
                int cur = q.front();
                q.pop_front();
                if (!cv.explored[cur]) unknown++;
                int cx = cur % W, cy = cur / W;
                Pt nb[6];
                int n = neighbors(cx, cy, nb);
                for (int k = 0; k < n; k++) {
                    int ni = idx(nb[k].x, nb[k].y);
                    if (seen[ni]) continue;
                    if (pass == 0) {
                        if (isWater(nb[k].x, nb[k].y) || at(nb[k].x, nb[k].y).mountain) continue;
                        const City* oc = cityAt(nb[k].x, nb[k].y);
                        if (oc && oc->owner != c) continue;
                    } else {
                        if (!isWater(nb[k].x, nb[k].y)) continue;
                        if (at(nb[k].x, nb[k].y).terrain == T_OCEAN && !ocean) continue;
                    }
                    seen[ni] = 1;
                    q.push_back(ni);
                }
            }
            fc[pass + 1] = unknown;
        }
        fc[0] = turn;
    }
    return water ? fc[2] : fc[1];
}

bool Game::aiMetEveryone(int c) const {
    for (int o = FIRST_PRIMATE_CIV; o < (int)civs.size(); o++)
        if (o != c && isMajor(o) && civs[o].alive && !civs[c].met[o]) return false;
    return true;
}

// Should this people build a scout? While there is a fair amount of reachable land still unknown and no scout
// is out looking - or, while others remain unmet, one more.
int Game::aiScoutWant(int c) const {
    if (turn > dur(260)) return 0;
    int land = aiFrontier(c, false);
    if (land < 12) return 0;
    int want = 1;
    if (land > 120 && skillOf(c) >= 1) want++;
    if (!aiMetEveryone(c) && land > 40) want++;
    return std::min(want, 3);
}

int Game::aiExplorerShips(int c) const {
    if (turn < dur(15)) return 0;
    int water = aiFrontier(c, true);
    if (water < 10 && aiMetEveryone(c)) return 0;
    int want = 1;
    if (skillOf(c) >= 1 && (water > 80 || !aiMetEveryone(c))) want = 2;
    return want;
}

// A land explorer's turn. Returns false if it has nothing left to explore.
bool Game::aiScout(Unit& uref) {
    int uid = uref.id;
    auto U = [&]() -> Unit& { return units[uid]; };
    int c = U().owner;
    // in danger: step away from the nearest hostile fighter rather than be caught
    if (!cityAt(U().x, U().y)) {
        const Unit* threat = nullptr;
        for (auto& e : units)
            if (e.alive && hostileTo(*this, c, e.owner) && g_units[e.type].military() && !g_units[e.type].naval() && dist(e.x, e.y, U().x, U().y) <= 2)
                threat = &e;
        if (threat) {
            int ex = threat->x, ey = threat->y;
            Pt nb[6];
            int n = neighbors(U().x, U().y, nb), bk = -1, bd = dist(ex, ey, U().x, U().y);
            for (int k = 0; k < n; k++) {
                int dd = dist(ex, ey, nb[k].x, nb[k].y);
                if (dd > bd && !isWater(nb[k].x, nb[k].y) && moveCost(U(), U().x, U().y, nb[k].x, nb[k].y) >= 0 && canEnter(U(), nb[k].x, nb[k].y)) {
                    bd = dd;
                    bk = k;
                }
            }
            if (bk >= 0) {
                U().order = ORD_NONE;
                stepUnit(U(), nb[bk].x, nb[bk].y);
                if (!U().alive || U().moves <= 0) return true;
            }
        }
    }
    // keep going while the goal is still worth seeing
    if (U().order == ORD_GOTO && unknownAround(c, U().gx, U().gy, sightRange(U())) > 0) {
        continueGoto(U());
        if (!U().alive || U().moves <= 0 || U().order == ORD_GOTO) return true;
    }
    for (int tries = 0; tries < 2 && U().alive && U().moves > 0; tries++) {
        int tx, ty;
        if (!aiExploreTarget(U(), tx, ty, 60)) return false;
        U().order = ORD_GOTO;
        U().gx = tx;
        U().gy = ty;
        int bx = U().x, by = U().y;
        continueGoto(U());
        if (!U().alive) return true;
        if (U().order != ORD_GOTO && U().x == bx && U().y == by) { U().order = ORD_NONE; break; }  // stuck: try again next turn
    }
    return true;
}

// An explorer ship's turn. Returns false if it has found nothing to explore.
bool Game::aiExploreSea(Unit& uref) {
    int uid = uref.id;
    auto U = [&]() -> Unit& { return units[uid]; };
    int c = U().owner;
    if (U().order == ORD_GOTO && unknownAround(c, U().gx, U().gy, sightRange(U())) > 0) {
        continueGoto(U());
        if (!U().alive || U().moves <= 0 || U().order == ORD_GOTO) return true;
    }
    int tx, ty;
    if (!aiExploreTarget(U(), tx, ty, 90)) return false;
    U().order = ORD_GOTO;
    U().gx = tx;
    U().gy = ty;
    continueGoto(U());
    if (U().alive && U().order != ORD_GOTO) U().order = ORD_NONE;
    return true;
}

// What a technology is worth for reaching across the water: the first boats for a coastal people with unknown
// seas nearby, and the first ocean-going ships while there are peoples still unmet or oceans uncharted.
double Game::aiSeafaringValue(int c, int t) const {
    bool coastal = false;
    for (auto& ci : cities)
        if (ci.alive && ci.owner == c && isCoastal(ci.x, ci.y)) { coastal = true; break; }
    if (!coastal) return 0;
    bool unlocksBoat = false, unlocksOcean = false, haveBoat = false, haveOcean = false;
    for (int u : availableUnits(c))
        if (g_units[u].naval()) { haveBoat = true; if (g_units[u].ocean) haveOcean = true; }
    for (auto& u : g_units)
        if (u.techId == t && u.naval() && (u.primate == -1 || u.primate == civs[c].primate)) {
            unlocksBoat = true;
            if (u.ocean) unlocksOcean = true;
        }
    double v = 0;
    if (unlocksBoat && !haveBoat) v += 18 + std::min(40, aiFrontier(c, true) / 4);
    if (unlocksOcean && !haveOcean) {
        int unmet = 0;
        for (int o = FIRST_PRIMATE_CIV; o < (int)civs.size(); o++)
            if (o != c && isMajor(o) && civs[o].alive && !civs[c].met[o]) unmet++;
        int unknownSea = 0;
        for (int i = 0; i < W * H; i++)
            if (!civs[c].explored[i] && isWater(i % W, i / W)) unknownSea++;
        v += 12 * unmet + std::min(30, unknownSea / 40);
    }
    return v;
}

// The player's units on standing orders: automated Gatherers work the land as the AI's would, and explorers
// go on charting unknown lands and seas until there is nothing left within reach.
void Game::autoUnits(int c) {
    for (size_t i = 0; i < units.size(); i++) {
        Unit& u = units[i];
        if (!u.alive || u.owner != c || !u.autoMode || u.moves <= 0 || u.carrier >= 0) continue;
        if (u.order == ORD_BUILD || u.order == ORD_EXCAVATE || u.order == ORD_DECON) continue;
        int uid = u.id;
        if (u.order == ORD_SKIP) u.order = ORD_NONE;  // look again for work
        if (u.autoMode == 1) {
            aiWorker(u);
        } else if (u.autoMode == 3) {
            if (u.order == ORD_GOTO) continueGoto(units[uid]);
            Unit& v = units[uid];
            if (v.alive && v.order != ORD_GOTO && v.moves > 0 && !aiRoadWork(v, true)) units[uid].order = ORD_SKIP;  // all done: wait for better roads or new cities
        } else if (u.autoMode == 4) {
            if (!roadRoute(u)) {
                Unit& v = units[uid];
                v.autoMode = 0;
                v.order = ORD_NONE;
                const City* to = v.routeX >= 0 ? cityAt(v.routeX, v.routeY) : nullptr;
                notify(c, "The road" + (to ? " to " + to->name : std::string()) + " is as good as we can make it.", v.x, v.y);
            }
        } else {
            bool more = g_units[u.type].naval() ? aiExploreSea(u) : aiScout(u);
            Unit& v = units[uid];
            if (!more && v.alive) {
                v.autoMode = 0;
                v.order = ORD_NONE;
                notify(c, "Your " + g_units[v.type].name + " has nothing left to explore within reach.", v.x, v.y);
            }
        }
    }
}
