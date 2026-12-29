// Rebirth of Civilisation - canals
// A city digs a canal one tile at a time: each tile is a build of its own (BK_CANAL, whose id is the tile), so a
// longer canal is simply several of them in the city's queue. Every ship can use a canal, unlike a river. A canal tile
// joins whatever water touches it: the sea, a lake, a river, another canal, or a city, which it makes a port.
// SPDX-License-Identifier: MIT
#include "Game.h"
#include <algorithm>
#include <queue>

bool Game::canalPlanned(int c, int tile, int exceptCity) const {
    for (auto& ci : cities) {
        if (!ci.alive || ci.owner != c || ci.id == exceptCity) continue;
        if (ci.buildKind == BK_CANAL && ci.buildId == tile) return true;
        for (size_t q = 0; q + 1 < ci.queue.size(); q += 2) if (ci.queue[q] == BK_CANAL && ci.queue[q + 1] == tile) return true;
    }
    return false;
}

// Could this land carry a canal at all, whatever it would join?
bool Game::canalGround(int c, int x, int y, std::string* why) const {
    auto fail = [&](const char* w) { if (why) *why = w; return false; };
    const Tile& t = at(x, y);
    if (isWater(x, y)) return fail("That is water already");
    if (t.canal) return fail("There is a canal here already");
    if (cityAt(x, y)) return fail("A city is a port already: ships pass through it");
    if (t.owner != c) return fail("Canals can only be dug in your own land");
    if (t.mountain) return fail("No canal can cross a mountain");
    if (hasRiver(x, y)) return fail("The river runs here already");
    if (t.feature == F_WONDER || t.feature == F_OASIS || t.feature == F_VOLCANO) return fail("Not through this place");
    if (t.site >= 0 || t.ruin != RUIN_NONE) return fail("Human ruins are in the way");
    if (t.hills && !hasTech(c, ID.tSteam)) return fail("An ordinary canal cannot climb hills: a lock can, with Steam Power");
    return true;
}

// Can this city dig here? With planned set, tiles that are being dug or wait in a queue count as finished.
bool Game::canCanal(const City& city, int tile, bool planned, std::string* why) const {
    auto fail = [&](const char* w) { if (why) *why = w; return false; };
    if (tile < 0 || tile >= W * H) return false;
    int c = city.owner, x = tile % W, y = tile / W;
    if (c < FIRST_PRIMATE_CIV || !hasTech(c, ID.tCanals)) return fail("Canals need Mechanics");
    if (dist(city.x, city.y, x, y) > CANAL_RANGE) return fail("Too far away: a city digs within 3 tiles");
    if (!canalGround(c, x, y, why)) return false;
    if (planned && canalPlanned(c, tile, -1)) return fail("Already being dug, or waiting in a queue");
    Pt nb[6];
    int n = neighbors(x, y, nb);
    for (int k = 0; k < n; k++) {
        int nx = nb[k].x, ny = nb[k].y;
        const City* ci = cityAt(nx, ny);
        if (isWater(nx, ny) || at(nx, ny).canal || (hasRiver(nx, ny) && !isFalls(nx, ny)) || (ci && ci->owner == c)) return true;
        if (planned && canalPlanned(c, idx(nx, ny), -1)) return true;
    }
    return fail("A canal must start at water, a river, one of your cities or another canal");
}

std::vector<int> Game::canalSites(const City& city) const {
    std::vector<int> out;
    if (city.owner < FIRST_PRIMATE_CIV || !hasTech(city.owner, ID.tCanals)) return out;
    for (auto& p : ring(city.x, city.y, CANAL_RANGE)) if (canCanal(city, idx(p.x, p.y), true)) out.push_back(idx(p.x, p.y));
    return out;
}

int Game::canalCost(int tile) const {
    const Tile& t = tiles[tile];
    int cost = 110;
    if (t.hills) cost += 110;  // a lock
    if (t.veg != V_NONE || t.feature == F_MARSH) cost += 30;
    return sc(cost);
}

// Is there a canal beside this place, and does it lead to open water?
bool Game::canalToSea(int x, int y) const {
    std::vector<int> open = {idx(x, y)};
    for (size_t k = 0; k < open.size(); k++) {
        Pt nb[6];
        int n = neighbors(open[k] % W, open[k] / W, nb);
        for (int j = 0; j < n; j++) {
            int ni = idx(nb[j].x, nb[j].y);
            if (isWater(nb[j].x, nb[j].y)) { if (k > 0) return true; continue; }
            if (tiles[ni].canal && std::find(open.begin(), open.end(), ni) == open.end()) open.push_back(ni);
        }
    }
    return false;
}

void Game::finishCanal(City& city, int tile) {
    int c = city.owner, x = tile % W, y = tile / W;
    Tile& t = tiles[tile];
    std::vector<int> ports;  // which of our cities does this open to the sea?
    for (auto& ci : cities) if (ci.alive && ci.owner == c && dist(ci.x, ci.y, x, y) <= 8 && !seaPort(ci.x, ci.y)) ports.push_back(ci.id);
    t.canal = 1;
    t.veg = V_NONE;
    if (t.feature == F_MARSH) t.feature = F_NONE;
    if (t.imp == IMP_LUMBER) t.imp = IMP_NONE;
    std::string s = city.name + (t.hills ? " has finished a lock: ships can now climb the hills there." : " has finished a stretch of canal.");
    for (int id : ports) if (seaPort(cities[id].x, cities[id].y)) s += " " + cities[id].name + " is now a port!";
    notify(c, s, x, y);
}

// The computer's engineers: a short cut between waters that are far apart by ship, or a way to the sea for a big
// inland city. Returns the tiles in the order they should be dug; empty if nothing here is worth it.
std::vector<int> Game::aiCanalPlan(const City& city) const {
    int c = city.owner;
    std::vector<int> best;
    if (!hasTech(c, ID.tCanals)) return best;
    for (auto& ci : cities) {  // one canal at a time
        if (!ci.alive || ci.owner != c) continue;
        if (ci.buildKind == BK_CANAL) return best;
        for (size_t q = 0; q < ci.queue.size(); q += 2) if (ci.queue[q] == BK_CANAL) return best;
    }
    std::vector<uint8_t> ground(W * H, 0);
    std::vector<int> starts;
    for (auto& p : ring(city.x, city.y, CANAL_RANGE)) ground[idx(p.x, p.y)] = canalGround(c, p.x, p.y);
    for (auto& p : ring(city.x, city.y, CANAL_RANGE + 1)) {
        if (!isWater(p.x, p.y)) continue;
        Pt nb[6];
        int n = neighbors(p.x, p.y, nb);
        for (int k = 0; k < n; k++) if (ground[idx(nb[k].x, nb[k].y)]) { starts.push_back(idx(p.x, p.y)); break; }
    }
    // the shortest dig from a place to every water (or to this city) within three tiles of digging
    auto dig = [&](int from, std::vector<std::vector<int>>& ways) {
        std::vector<std::vector<int>> open = {{from}};
        std::vector<int> seen = {from};
        for (size_t k = 0; k < open.size(); k++) {
            std::vector<int> way = open[k];
            Pt nb[6];
            int n = neighbors(way.back() % W, way.back() / W, nb);
            for (int j = 0; j < n; j++) {
                int ni = idx(nb[j].x, nb[j].y);
                if (std::find(seen.begin(), seen.end(), ni) != seen.end()) continue;
                bool water = isWater(nb[j].x, nb[j].y);
                if (!water && (!ground[ni] || way.size() > 3)) continue;
                if (water && way.size() < 2) continue;
                seen.push_back(ni);
                std::vector<int> w2 = way;
                w2.push_back(ni);
                if (water) ways.push_back(w2);
                else open.push_back(w2);
            }
        }
    };
    double bestGain = 0;
    const int FAR = 60;
    for (int s : starts) {
        std::vector<std::vector<int>> ways;
        dig(s, ways);
        if (ways.empty()) continue;
        std::vector<int> d(W * H, -1);  // how far everything is by ship today
        std::vector<int> q = {s};
        d[s] = 0;
        for (size_t k = 0; k < q.size(); k++) {
            if (d[q[k]] >= FAR) break;
            int x = q[k] % W, y = q[k] / W;
            Pt nb[6];
            int n = neighbors(x, y, nb);
            for (int j = 0; j < n; j++) {
                int ni = idx(nb[j].x, nb[j].y);
                if (d[ni] >= 0 || !waterStep(x, y, nb[j].x, nb[j].y, true, false)) continue;
                const City* ci = cityAt(nb[j].x, nb[j].y);
                if (ci && ci->owner != c) continue;
                d[ni] = d[q[k]] + 1;
                q.push_back(ni);
            }
        }
        if ((int)q.size() < 40) continue;  // only a pond
        for (auto& w : ways) {
            int len = (int)w.size() - 2, far = d[w.back()] < 0 ? FAR : d[w.back()];
            if (far < 24) continue;
            if (far == FAR) {  // cut off from here: is it a sea worth reaching?
                std::vector<int> sea = {w.back()};
                for (size_t k = 0; k < sea.size() && sea.size() < 40; k++) {
                    Pt nb[6];
                    int n = neighbors(sea[k] % W, sea[k] / W, nb);
                    for (int j = 0; j < n; j++) {
                        int ni = idx(nb[j].x, nb[j].y);
                        if (isWater(nb[j].x, nb[j].y) && std::find(sea.begin(), sea.end(), ni) == sea.end()) sea.push_back(ni);
                    }
                }
                if (sea.size() < 40) continue;
            }
            double gain = far - 10.0 * len;
            if (gain > bestGain) { bestGain = gain; best.assign(w.begin() + 1, w.end() - 1); }
        }
    }
    if (best.empty() && city.pop >= 8 && !seaPort(city.x, city.y)) {  // a big inland city gets its way to the sea
        std::vector<std::vector<int>> ways;
        dig(idx(city.x, city.y), ways);
        for (auto& w : ways) {
            if (w.size() > 4 || at(w.back() % W, w.back() / W).feature == F_LAKE) continue;
            if (best.empty() || w.size() - 2 < best.size()) best.assign(w.begin() + 1, w.end() - 1);
        }
    }
    return best;
}
