// Rebirth of Civilisation - choosing land for a deal on the map, and showing the land named in a proposal
// SPDX-License-Identifier: MIT
#include "GameUI.h"
#include <algorithm>

namespace {
const int TOP = 36;  // matches GameUI.cpp
const Color C_TEXT = {234, 238, 242};
const Color C_DIM = {150, 160, 174};
}

static const Color LAND_MINE = rgb(255, 196, 90), LAND_THEIRS = rgb(110, 190, 255), LAND_IN = rgb(120, 235, 120);

void GameUI::openLand() {
    Game& g = *game;
    auto a = g.borderTiles(draft.a, draft.b), b = g.borderTiles(draft.b, draft.a);
    a.insert(a.end(), b.begin(), b.end());
    if (a.empty()) return;
    // look at the border: the tile with the most other tradeable land around it
    int best = a[0], bn = -1;
    for (int i : a) {
        int n = 0;
        for (int j : a) if (g.dist(i % g.W, i / g.W, j % g.W, j / g.W) <= 5) n++;
        if (n > bn) { bn = n; best = i; }
    }
    centerOn(best % g.W, best / g.W);
    overlay = OV_LAND;
}

void GameUI::toggleLand(int i) {
    Game& g = *game;
    int giver = g.tiles[i].owner, a = draft.a, b = draft.b;
    std::string why;
    if (giver != a && giver != b) { toast = "Choose land that belongs to you or to the " + g.civs[b].name + "."; toastMs = 2500; return; }
    if (draftItem(DI_TILE, giver, i)) { toggleDraft(DI_TILE, giver, i); return; }
    if (!g.tileCedable(giver, giver == a ? b : a, i, &why)) { toast = why + "."; toastMs = 2500; return; }
    if (g.civs[a].war[b] && !draftItem(DI_PEACE, -1)) toggleDraft(DI_PEACE, -1, 0);  // in war, land comes with peace
    if (g.tiles[i].city >= 0 && draftItem(DI_CITY, giver, g.tiles[i].city)) { toast = "That land already goes with its city."; toastMs = 2500; return; }
    toggleDraft(DI_TILE, giver, i);
}

void GameUI::outlineTile(int i, Color col, int alpha, int width) {
    int sx, sy, xy[12];
    tileCenter(i % game->W, i / game->W, sx, sy);
    if (sx < -hs * 2 || sy < -hs * 2 || sx > W + hs * 2 || sy > H + hs * 2) return;
    hexCorners(sx, sy, hs - 2, xy);
    if (alpha > 0) cv->fillPolyA(xy, 6, col, alpha);
    cv->polylineA(xy, 6, col, width, 235, true);
}

void GameUI::renderLand() {
    Game& g = *game;
    int a = draft.a, b = draft.b;
    if (b < 0 || !g.civs[b].alive) { overlay = OV_NONE; return; }
    int hov = g.inMap(hoverX, hoverY) ? g.idx(hoverX, hoverY) : -1;
    int count[2] = {0, 0};
    for (int k = 0; k < 2; k++) {
        int giver = k ? b : a, taker = k ? a : b;
        for (int i : g.borderTiles(giver, taker)) {
            bool in = draftItem(DI_TILE, giver, i) != nullptr;
            count[k] += in;
            outlineTile(i, in ? LAND_IN : k ? LAND_THEIRS : LAND_MINE, in ? 110 : i == hov ? 90 : 42, in ? 4 : 2);
            if (in) {  // a tick
                int sx, sy;
                tileCenter(i % g.W, i / g.W, sx, sy);
                int r = std::max(8, hs / 4);
                cv->fillCircle(sx, sy, r, rgb(30, 90, 40));
                cv->line(sx - r / 2, sy, sx - r / 8, sy + r / 2, rgb(240, 255, 240), 3);
                cv->line(sx - r / 8, sy + r / 2, sx + r / 2, sy - r / 2, rgb(240, 255, 240), 3);
            }
        }
    }
    // the banner: what to do, what is chosen, and what they think of it
    int bw = std::min(760, W - 20), bx = (W - bw) / 2, by = TOP + 8;
    hot(bx, by, bw, 92, nullptr);
    panel(bx, by, bw, 92);
    cv->text(bx + 16, by + 10, "Choose land to trade with the " + g.civs[b].name, 18, C_TEXT, AL_LEFT, true);
    auto key = [&](int x, Color c, const std::string& s) {
        cv->fillRect(x, by + 40, 14, 14, c);
        cv->text(x + 20, by + 39, s, 13, C_TEXT);
        return x + 20 + cv->textWidth(s, 13) + 18;
    };
    int kx = key(bx + 16, LAND_MINE, "Yours to give");
    kx = key(kx, LAND_THEIRS, "Theirs to ask for");
    key(kx, LAND_IN, "In the deal (" + std::to_string(count[0]) + " from you, " + std::to_string(count[1]) + " from them)");
    std::string verdict = "Click a tile to add it or take it out.", why;
    Color vc = C_DIM;
    if (count[0] + count[1] > 0 && !g.human(b)) {
        bool ok = g.aiAccepts(b, draft, &why);
        verdict = ok ? "They would accept the deal as it stands." : g.civs[b].leader + ": \"" + why + ".\"";
        vc = ok ? rgb(130, 220, 120) : rgb(240, 140, 110);
    }
    cv->text(bx + 16, by + 64, verdict, 14, vc);
    button(bx + bw - 126, by + 27, 110, 38, "Done", true, [this] { overlay = OV_TRADE; }, "Back to the negotiation (Esc)", rgb(50, 100, 60), 15);
    // the tile under the mouse
    if (hov < 0 || (mouseY < by + 92 && mouseX >= bx && mouseX < bx + bw) || !g.civs[a].explored[hov]) return;
    int o = g.tiles[hov].owner;
    if (o != a && o != b) return;
    std::string line = (o == a ? "Your " : "Their ") + g.tileText(hov, a), line2;
    if (g.tileCedable(o, o == a ? b : a, hov, &why)) {
        Yields y = g.tileYields(o, hov % g.W, hov / g.W);
        auto add = [&](int v, const char* n) { if (v) line2 += (line2.empty() ? "" : ", ") + std::to_string(v) + " " + n; };
        add(y.food, "food"); add(y.prod, "production"); add(y.gold, "gold"); add(y.sci, "science"); add(y.cult, "culture"); add(y.faith, "faith");
        if (line2.empty()) line2 = "No yields";
        int r = g.tiles[hov].res;
        if (g.resourceVisible(a, hov % g.W, hov / g.W) && r != R_SCRAP)
            line2 += g_resources[r].kind == RK_STRATEGIC ? " - strategic resource" : g_resources[r].kind == RK_LUXURY ? " - luxury" : " - bonus resource";
    } else line2 = why;
    int lw = std::max(cv->textWidth(line, 13, true), cv->textWidth(line2, 13)) + 18;
    int lx = std::min(mouseX + 14, W - lw - 4), ly = std::min(mouseY + 12, H - 50);
    cv->fillRectA(lx, ly, lw, 44, rgb(14, 17, 23), 230);
    cv->text(lx + 9, ly + 5, line, 13, rgb(255, 240, 210), AL_LEFT, true);
    cv->text(lx + 9, ly + 23, line2, 13, C_DIM);
}
