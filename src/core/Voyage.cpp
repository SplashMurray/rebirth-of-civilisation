// Rebirth of Civilisation - sailing round the world
// The map's east and west edges meet. Every unit keeps count of how far east or west it has gone from where it
// started; once the furthest east and the furthest west it has been are a whole world apart, it has closed the circle.
// SPDX-License-Identifier: MIT
#include "Game.h"
#include <algorithm>
#include <deque>

void Game::noteLongitude(Unit& u, int nx) {
    if (u.owner < FIRST_PRIMATE_CIV || g_units[u.type].air()) return;
    u.lon += wrapDx(u.x, nx);
    u.lonMin = std::min(u.lonMin, u.lon);
    u.lonMax = std::max(u.lonMax, u.lon);
    if (u.lonMax - u.lonMin < W) return;
    int c = u.owner;
    u.lon = u.lonMin = u.lonMax = 0;  // any further circle starts from here
    Civ& cv = civs[c];
    if (cv.circledTurn >= 0 || cv.minor) return;
    cv.circledTurn = turn;
    bool first = firstCircled < 0;
    if (first) firstCircled = c;
    std::string who = g_units[u.type].name;
    histEvent(HK_VOYAGE, c, -1, nx, u.y, "The " + cv.name + (first ? " were the first to travel right round the world." : " travelled right round the world."));
    if (human(c) || c == player)
        popup(c, POP_ERA, first ? "The First Voyage Round the World" : "Round the World",
              "Your " + who + " set out one way and has come home from the other. The world is round, and your people have proved it.\n\n" +
                  (first ? std::string("No other civilisation has ever done this. The name of the crew will be sung for ever.")
                         : "The " + civs[firstCircled].name + " did it before you, but the songs at home leave that part out."),
              nx, u.y);
    for (int v : viewers())
        if (v != c && (first || civs[v].met[c]))
            notify(v, (civs[v].met[c] ? "The " + cv.name : std::string("An unknown people")) + (first ? " are the first to sail right round the world!" : " have sailed right round the world."));
}

// A search over the world unrolled: the same tile reached the long way round counts as a different place.
std::vector<Pt> Game::voyageRoute(const Unit& u) const {
    std::vector<Pt> path;
    int span = W + 6, wide = span * 2 + 1;           // columns from -span to +span about the ship
    int east = u.lonMin + W - u.lon, west = u.lonMax - W - u.lon;  // how far to go to close the circle either way
    std::vector<int> from(wide * H, -2);
    std::deque<int> q;
    int start = u.y * wide + span;
    from[start] = -1;
    q.push_back(start);
    Unit probe = u;
    int goal = -1;
    while (!q.empty() && goal < 0) {
        int cur = q.front();
        q.pop_front();
        int off = cur % wide - span, y = cur / wide, x = wrapX(u.x + off);
        if (off >= east || off <= west) { goal = cur; break; }
        Pt nb[6];
        int n = neighbors(x, y, nb);
        for (int k = 0; k < n; k++) {
            int o2 = off + wrapDx(x, nb[k].x);
            if (o2 < -span || o2 > span) continue;
            int ni = nb[k].y * wide + o2 + span;
            if (from[ni] != -2) continue;
            probe.x = x; probe.y = y;
            if (moveCost(probe, x, y, nb[k].x, nb[k].y) < 0) continue;
            from[ni] = cur;
            q.push_back(ni);
        }
    }
    if (goal < 0) return path;
    for (int cur = goal; cur != start; cur = from[cur]) path.push_back({wrapX(u.x + cur % wide - span), cur / wide});
    std::reverse(path.begin(), path.end());
    return path;
}

// Now and then a people with ocean-going ships sends one round the world; more eagerly while nobody has done it yet.
bool Game::aiVoyage(Unit& uref) {
    int uid = uref.id;
    auto U = [&]() -> Unit& { return units[uid]; };
    int c = U().owner, sk = skillOf(c);
    static const int VOYAGE = 5;  // Unit.autoMode of a ship on its way
    if (!isMajor(c) || !g_units[U().type].ocean) return false;
    if (U().autoMode != VOYAGE) {
        if (sk < 1 || civs[c].circledTurn >= 0 || U().hp < 80 || cargoCount(U()) > 0) return false;
        for (int o = FIRST_PRIMATE_CIV; o < (int)civs.size(); o++) if (isMajor(o) && civs[o].alive && civs[c].war[o]) return false;
        for (auto& o : units) if (o.alive && o.owner == c && o.autoMode == VOYAGE) return false;
        if (!rng.chance((firstCircled < 0 ? 0.006 * sk : 0.001) * 100.0 / speedPct)) return false;
        if (voyageRoute(U()).empty()) return false;
        U().autoMode = VOYAGE;
    }
    if (civs[c].circledTurn >= 0 || U().hp < 40) { U().autoMode = 0; return false; }
    bool moved = false;
    while (U().alive && U().moves > 0 && civs[c].circledTurn < 0) {
        std::vector<Pt> p = voyageRoute(U());
        if (p.empty()) { U().autoMode = 0; break; }
        if (!stepUnit(U(), p[0].x, p[0].y)) {  // someone is in the way: step round them if possible
            Pt nb[6];
            int n = neighbors(U().x, U().y, nb), k = rng.range(std::max(1, n));
            if (n == 0 || !stepUnit(U(), nb[k].x, nb[k].y)) break;
        }
        moved = true;
    }
    return moved || (U().alive && U().autoMode == VOYAGE);
}
