// Rebirth of Civilisation - canals: drawing them, and choosing where a city digs
// SPDX-License-Identifier: MIT
#include "GameUI.h"
#include <algorithm>
#include <cmath>

namespace {
const int TOP = 36;  // matches GameUI.cpp
const Color C_TEXT = {234, 238, 242}, C_DIM = {150, 160, 174};
const Color CAN_DIG = {90, 190, 255}, PLANNED = {120, 235, 120}, CAN_LOCK = {255, 190, 80};
const int EDGE[6][2] = {{0, 1}, {5, 0}, {4, 5}, {3, 4}, {2, 3}, {1, 2}};  // hex corners on each side
}  // namespace

// Straight cuts lined with stone, from the middle of the tile to each water, river, canal or city it joins. On a river
// or city tile, only the arms that meet a canal next door.
void GameUI::drawCanal(int x, int y, int sx, int sy) {
    Game& g = *game;
    if (hs < 6) return;
    bool own = g.hasCanal(x, y);
    if (!own && !g.hasRiver(x, y) && !g.cityAt(x, y)) return;
    bool arm[6] = {}, sea[6] = {};
    int arms = 0;
    for (int d = 0; d < 6; d++) {
        Pt n;
        if (!g.neighborDir(x, y, d, n)) continue;
        if (own && g.isWater(n.x, n.y)) sea[d] = true;
        else if (g.hasCanal(n.x, n.y) || (own && ((g.hasRiver(n.x, n.y) && !g.isFalls(n.x, n.y)) || g.cityAt(n.x, n.y)))) arm[d] = true;
    }
    // one mouth for each stretch of shore, in its middle
    int from = 0;
    while (from < 6 && sea[from]) from++;
    if (from == 6) arm[0] = arm[3] = true;  // an islet: straight through
    else
        for (int k = 1; k <= 6; k++) {
            int d = (from + k) % 6, len = 0;
            if (!sea[d] || sea[(d + 5) % 6]) continue;
            while (sea[(d + len) % 6]) len++;
            arm[(d + (len - 1) / 2) % 6] = true;
        }
    for (int d = 0; d < 6; d++) arms += arm[d];
    if (!own && !arms) return;
    int xy[12], w = std::max(3, hs * 24 / 100), rim = std::max(2, hs / 10);
    hexCorners(sx, sy, hs, xy);
    const Color STONE = rgb(176, 166, 146), DARK = rgb(74, 66, 54), WATER = rgb(54, 124, 176), SHEEN = rgb(176, 218, 240);
    for (int pass = 0; pass < 4; pass++) {
        if (own) {
            int r = pass == 0 ? w / 2 + rim : pass == 1 ? w / 2 + rim / 2 : pass == 2 ? w / 2 : 0;
            if (r) cv->fillCircleA(sx, sy, r, pass == 0 ? DARK : pass == 1 ? STONE : WATER, pass == 0 ? 120 : 255);
        }
        for (int d = 0; d < 6; d++) {
            if (!arm[d]) continue;
            int a = EDGE[d][0], b = EDGE[d][1], ex = (xy[a * 2] + xy[b * 2]) / 2, ey = (xy[a * 2 + 1] + xy[b * 2 + 1]) / 2;
            if (pass == 0) cv->lineA(sx, sy, ex, ey, DARK, w + rim * 2, 120);
            else if (pass == 1) cv->lineA(sx, sy, ex, ey, STONE, w + rim, 255);
            else if (pass == 2) cv->lineA(sx, sy, ex, ey, WATER, w, 255);
            else if (w >= 5) cv->lineA(sx - w / 5, sy - w / 5, ex - w / 5, ey - w / 5, SHEEN, std::max(1, w / 5), 100);
        }
    }
    if (own && g.at(x, y).road > 0 && hs >= 12)  // the road crosses on a bridge
        for (int d = 0; d < 6; d++) {
            if (!arm[d]) continue;
            int a = EDGE[d][0], b = EDGE[d][1];
            double dx = (xy[a * 2] + xy[b * 2]) / 2 - sx, dy = (xy[a * 2 + 1] + xy[b * 2 + 1]) / 2 - sy, len = std::max(1.0, std::sqrt(dx * dx + dy * dy));
            int nx = (int)(-dy / len * (w / 2 + rim * 2)), ny = (int)(dx / len * (w / 2 + rim * 2)), th = std::max(4, hs / 6);
            cv->lineA(sx - nx, sy - ny + 2, sx + nx, sy + ny + 2, rgb(20, 24, 30), th + 2, 120);
            cv->line(sx - nx, sy - ny, sx + nx, sy + ny, rgb(120, 88, 56), th);
            cv->line(sx - nx, sy - ny, sx + nx, sy + ny, rgb(186, 150, 104), std::max(2, th / 2));
            break;
        }
    if (g.isLock(x, y) && hs >= 12) {  // a lock: walled chambers with a pair of gates at each end, and the keeper's hut
        for (int d = 0; d < 6; d++) {
            if (!arm[d]) continue;
            int a = EDGE[d][0], b = EDGE[d][1];
            double dx = (xy[a * 2] + xy[b * 2]) / 2 - sx, dy = (xy[a * 2 + 1] + xy[b * 2 + 1]) / 2 - sy, len = std::max(1.0, std::sqrt(dx * dx + dy * dy));
            double ux = dx / len, uy = dy / len, half = w / 2.0 + rim * 0.6;
            for (int side = -1; side <= 1; side += 2) {  // the thick walls of the chamber
                int ox = (int)(-uy * half * side), oy = (int)(ux * half * side);
                cv->line(sx + ox + (int)(dx * 0.3), sy + oy + (int)(dy * 0.3), sx + ox + (int)(dx * 0.86), sy + oy + (int)(dy * 0.86), rgb(120, 112, 100), std::max(3, rim + 1));
                cv->line(sx + ox + (int)(dx * 0.3), sy + oy + (int)(dy * 0.3) - 1, sx + ox + (int)(dx * 0.86), sy + oy + (int)(dy * 0.86) - 1, rgb(214, 206, 188), std::max(1, rim / 2));
            }
            for (double at : {0.36, 0.8}) {  // mitred gates, pointing uphill, with their long balance beams
                int tipX = sx + (int)(dx * (at - 0.1)), tipY = sy + (int)(dy * (at - 0.1));
                for (int side = -1; side <= 1; side += 2) {
                    int hx = sx + (int)(dx * at - uy * half * side), hy = sy + (int)(dy * at + ux * half * side);
                    cv->line(hx, hy, tipX, tipY, rgb(84, 52, 28), std::max(2, hs / 14));
                    cv->line(hx, hy, hx - (int)(uy * w * 0.5 * side), hy + (int)(ux * w * 0.5 * side), rgb(240, 236, 226), std::max(1, hs / 20));
                }
            }
        }
        if (hs >= 20) {
            int hx = sx + hs * 34 / 100, hy = sy - hs * 26 / 100, s = std::max(3, hs / 9);
            cv->fillRect(hx - s, hy - s, s * 2, s * 3 / 2, rgb(206, 192, 164));
            cv->fillRect(hx - s / 4, hy - s / 4, std::max(1, s / 2), s * 3 / 4, rgb(80, 52, 30));
            int roof[6] = {hx - s * 4 / 3, hy - s, hx, hy - s * 2, hx + s * 4 / 3, hy - s};
            cv->fillPoly(roof, 3, rgb(150, 70, 48));
        }
    }
}

void GameUI::openCanal(int city, bool queue) {
    canalCity = city;
    canalQueue = queue;
    const City& c = game->cities[city];
    centerOn(c.x, c.y);
    overlay = OV_CANAL;
}

void GameUI::pickCanal(int tile) {
    Game& g = *game;
    if (canalCity < 0 || !g.cities[canalCity].alive) { overlay = OV_NONE; return; }
    City& c = g.cities[canalCity];
    if (c.buildKind == BK_CANAL && c.buildId == tile) {  // a second click takes it out again
        c.buildKind = BK_NONE;
        c.buildId = -1;
        g.startNextInQueue(c);
        return;
    }
    for (size_t q = 0; q + 1 < c.queue.size(); q += 2)
        if (c.queue[q] == BK_CANAL && c.queue[q + 1] == tile) { c.queue.erase(c.queue.begin() + q, c.queue.begin() + q + 2); return; }
    std::string why;
    if (!g.canCanal(c, tile, true, &why)) { toast = why + "."; toastMs = 2500; return; }
    if (!canalQueue && g.canBuild(c, BK_CANAL, tile)) g.setProduction(c, BK_CANAL, tile);
    else if (c.queue.size() >= 16) { toast = "The queue is full."; toastMs = 2500; return; }
    else g.enqueue(c, BK_CANAL, tile);
    canalQueue = true;  // any more tiles come after it
}

void GameUI::renderCanal() {
    Game& g = *game;
    if (canalCity < 0 || !g.cities[canalCity].alive || g.cities[canalCity].owner != g.player) { overlay = OV_NONE; return; }
    const City& c = g.cities[canalCity];
    int hov = g.inMap(hoverX, hoverY) ? g.idx(hoverX, hoverY) : -1;
    std::vector<int> sites = g.canalSites(c), mine;
    bool locks = false;
    for (int i : sites) locks = locks || g.tiles[i].hills;
    for (int i : sites) outlineTile(i, g.tiles[i].hills ? CAN_LOCK : CAN_DIG, i == hov ? 110 : 50, i == hov ? 4 : 2);
    int place = c.buildKind == BK_NONE ? 0 : 1;
    auto mark = [&](int i, int n) {  // its place in the order of work
        mine.push_back(i);
        outlineTile(i, PLANNED, 90, 4);
        int sx, sy, r = std::max(9, hs / 3);
        tileCenter(i % g.W, i / g.W, sx, sy);
        cv->fillCircle(sx, sy, r, rgb(30, 90, 40));
        cv->text(sx, sy - r * 6 / 10, std::to_string(n), r * 12 / 10, rgb(240, 255, 240), AL_CENTER, true);
    };
    if (c.buildKind == BK_CANAL) mark(c.buildId, 1);
    for (size_t q = 0; q + 1 < c.queue.size(); q += 2) if (c.queue[q] == BK_CANAL) mark(c.queue[q + 1], place + (int)q / 2 + 1);
    int bw = std::min(720, W - 20), bx = (W - bw) / 2, by = TOP + 8;
    hot(bx, by, bw, 74, nullptr);
    panel(bx, by, bw, 74);
    cv->text(bx + 16, by + 10, c.name + ": where should the canal go?", 18, C_TEXT, AL_LEFT, true);
    std::string line = mine.empty() && sites.empty() ? "There is nowhere left to dig within reach of this city."
                       : mine.empty() ? locks ? "Click a blue tile for a canal, or an orange hill for a lock. Click more to go on after it."
                                               : "Click a blue tile to dig there. Click more tiles to go on after it."
                                      : "Click more tiles to dig them next, or a numbered one to take it out.";
    cv->text(bx + 16, by + 42, line, 14, C_DIM);
    button(bx + bw - 126, by + 18, 110, 38, "Done", true, [this] { openCity(canalCity); }, "Back to the city (Esc)", rgb(50, 100, 60), 15);
    if (hov < 0 || (mouseY < by + 74 && mouseX >= bx && mouseX < bx + bw) || !g.civs[g.player].explored[hov]) return;
    if (g.dist(c.x, c.y, hoverX, hoverY) > CANAL_RANGE) return;
    bool planned = std::find(mine.begin(), mine.end(), hov) != mine.end();
    std::string tip, tip2;
    if (planned || g.canCanal(c, hov, true, &tip2)) {
        int cost = g.canalCost(hov), p = std::max(1, c.yields.prod);
        const Tile& t = g.tiles[hov];
        tip = std::string(t.hills ? "Lock: " : "Canal: ") + std::to_string(cost) + " production, about " + std::to_string(std::max(1, (cost + p - 1) / p)) + " turns";
        tip2 = planned ? "Click to take it out" : t.hills ? "Lifts ships over the hills" : t.veg != V_NONE ? "The trees will be cleared" : t.feature == F_MARSH ? "The marsh will be drained" : "Click to dig here";
    } else {
        tip = "Not here";
    }
    int lw = std::max(cv->textWidth(tip, 13, true), cv->textWidth(tip2, 13)) + 18;
    int lx = std::min(mouseX + 14, W - lw - 4), ly = std::min(mouseY + 12, H - 50);
    cv->fillRectA(lx, ly, lw, 44, rgb(14, 17, 23), 230);
    cv->text(lx + 9, ly + 5, tip, 13, rgb(255, 240, 210), AL_LEFT, true);
    cv->text(lx + 9, ly + 23, tip2, 13, C_DIM);
}
