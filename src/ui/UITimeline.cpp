// Rebirth of Civilisation - the timeline
// At the end of a game the whole history can be replayed: the map turn by turn as borders spread and
// cities rise, change hands and fall, with the great events of each age; and graphs of every people's
// score, cities, population, land, gold, science, culture, faith, military strength, technologies and
// wonders over time.
// SPDX-License-Identifier: MIT
#include "GameUI.h"
#include <algorithm>
#include <cmath>

namespace {
const int TOP = 36;  // matches GameUI.cpp
const Color C_TEXT = {234, 238, 242};
const Color C_DIM = {150, 160, 174};
const Color C_GOLD = {240, 200, 70};
const Color C_PANEL2 = {40, 48, 62};
}  // namespace

void GameUI::openTimeline() {
    overlay = OV_TIMELINE;
    tlIdx = std::max(0, (int)game->history.size() - 1);
    tlBuilt = -1;
    tlPlay = false;
}

// Bring the replayed map to history entry i (forwards from where it is, or again from the start)
void GameUI::tlSeek(int i) {
    Game& g = *game;
    i = std::clamp(i, 0, std::max(0, (int)g.history.size() - 1));
    if (tlBuilt < 0 || i < tlBuilt || tlOwner.size() != g.tiles.size()) {
        tlOwner.assign(g.tiles.size(), -1);
        tlCities.clear();
        tlBuilt = -1;
    }
    for (int k = tlBuilt + 1; k <= i && k < (int)g.history.size(); k++) {
        const HistTurn& h = g.history[k];
        for (size_t t = 0; t + 1 < h.tiles.size(); t += 2)
            if (h.tiles[t] >= 0 && h.tiles[t] < (int)tlOwner.size()) tlOwner[h.tiles[t]] = (int8_t)h.tiles[t + 1];
        for (auto& c : h.cities) {
            if (c.owner < 0) tlCities.erase(c.id);
            else tlCities[c.id] = c;
        }
    }
    tlBuilt = i;
    tlIdx = i;
}

void GameUI::renderTimeline() {
    Game& g = *game;
    if (g.history.empty()) { overlay = OV_NONE; return; }
    int n = (int)g.history.size();
    // playing: about 6 turns a second, faster at higher speeds
    if (tlPlay) {
        int now = animMs;
        if (tlLastMs == 0) tlLastMs = now;
        tlAcc += (now - tlLastMs) * 0.006 * tlSpeed;
        tlLastMs = now;
        while (tlAcc >= 1.0) {
            tlAcc -= 1.0;
            if (tlIdx < n - 1) tlSeek(tlIdx + 1);
            else { tlPlay = false; break; }
        }
    } else tlLastMs = 0;
    if (tlBuilt != tlIdx) tlSeek(tlIdx);
    const HistTurn& h = g.history[tlIdx];

    int px = 10, py = TOP + 6, pw = W - 20, ph = H - TOP - 16;
    hot(0, 0, W, H, nullptr);
    panel(px, py, pw, ph, rgb(20, 24, 32));
    cv->text(px + 20, py + 12, "Timeline", 24, C_GOLD, AL_LEFT, true);
    button(px + 150, py + 12, 100, 30, "World", true, [this] { tlTab = 0; }, "Replay the map", tlTab == 0 ? rgb(70, 96, 130) : C_PANEL2, 14);
    button(px + 256, py + 12, 100, 30, "Graphs", true, [this] { tlTab = 1; }, "How each people fared", tlTab == 1 ? rgb(70, 96, 130) : C_PANEL2, 14);
    cv->text(px + pw - 60, py + 16, "Turn " + std::to_string(h.turn) + "  -  " + h.date, 18, C_TEXT, AL_RIGHT, true);
    button(px + pw - 40, py + 12, 28, 28, "X", true, [this] { overlay = OV_NONE; tlPlay = false; });

    // the controls along the bottom: play, speed and a slider through the turns
    int by = py + ph - 46;
    button(px + 20, by, 90, 32, tlPlay ? "Pause" : "Play", true, [this, n] {
        if (!tlPlay && tlIdx >= n - 1) tlSeek(0);
        tlPlay = !tlPlay;
    }, "Space also plays and pauses", rgb(50, 90, 60), 15);
    for (int s : {1, 2, 4}) {
        int sx = px + 118 + (s == 1 ? 0 : s == 2 ? 46 : 92);
        button(sx, by, 42, 32, std::to_string(s) + "x", true, [this, s] { tlSpeed = s; }, "Replay speed", tlSpeed == s ? rgb(70, 96, 130) : C_PANEL2, 13);
    }
    int sx0 = px + 270, sw = pw - 290, sy = by + 12;
    cv->fillRoundRectGrad(sx0, sy, sw, 8, 4, rgb(16, 18, 24), rgb(40, 46, 58));
    // marks on the slider for the great events
    for (auto& e : g.histEvents) {
        if (e.kind != HK_WAR && e.kind != HK_WONDER && e.kind != HK_FALL && e.kind != HK_NUKE && e.kind != HK_VICTORY && e.kind != HK_CAPTURE && e.kind != HK_VOYAGE) continue;
        auto it = std::lower_bound(g.history.begin(), g.history.end(), e.turn, [](const HistTurn& a, int t) { return a.turn < t; });
        int k = (int)(it - g.history.begin());
        int mx = sx0 + (int)((double)k / std::max(1, n - 1) * sw);
        Color mc = e.kind == HK_WAR || e.kind == HK_CAPTURE ? rgb(200, 80, 60) : e.kind == HK_WONDER ? rgb(220, 190, 90) : rgb(240, 240, 240);
        cv->fillRect(mx, sy - 5, 1, 4, mc);
    }
    int kx = sx0 + (int)((double)tlIdx / std::max(1, n - 1) * sw);
    cv->fillRoundRectGrad(sx0, sy, std::max(8, kx - sx0), 8, 4, rgb(240, 210, 120), rgb(160, 120, 50));
    cv->fillCircle(kx, sy + 4, 9, rgb(240, 220, 150));
    cv->circle(kx, sy + 4, 9, rgb(60, 50, 30), 1);
    hot(sx0 - 6, by, sw + 12, 32, [this, sx0, sw, n] {
        tlPlay = false;
        tlSeek((int)std::lround((double)(mouseX - sx0) / std::max(1, sw) * (n - 1)));
    }, "Click to go to a turn");

    int top = py + 56, areaH = by - top - 12;
    if (tlTab == 0) {
        // ---- the world, as it was
        int listW = std::min(380, pw / 3);
        int mw = pw - listW - 50, mh = areaH;
        double sc = std::min((double)mw / (g.W + 0.5), (double)mh / g.H);
        int mapW = (int)(sc * (g.W + 0.5)), mapH = (int)(sc * g.H);
        int mx = px + 20 + (mw - mapW) / 2, my = top + (mh - mapH) / 2;
        cv->fillRect(mx - 3, my - 3, mapW + 6, mapH + 6, rgb(8, 10, 14));
        int cw = std::max(1, (int)std::ceil(sc)), chh = std::max(1, (int)std::ceil(sc));
        for (int y = 0; y < g.H; y++) {
            int runStart = -1;
            Color runC{0, 0, 0};
            auto flush = [&](int xEnd) {
                if (runStart < 0) return;
                int x0 = mx + (int)((runStart + 0.5 * (y & 1)) * sc), x1 = mx + (int)((xEnd - 1 + 0.5 * (y & 1)) * sc) + cw;
                cv->fillRect(x0, my + (int)(y * sc), x1 - x0, chh, runC);
                runStart = -1;
            };
            for (int x = 0; x < g.W; x++) {
                int i = g.idx(x, y);
                const Tile& t = g.tiles[i];
                int o = tlOwner[i];
                Color base = t.mountain ? rgb(120, 116, 110) : g_terrain[t.terrain].color;
                Color c = o >= 0 && o < (int)g.civs.size() ? blend(darken(base, 0.7f), civColor(o), 0.75f) : g.isWater(x, y) ? base : darken(base, 0.85f);
                if (runStart >= 0 && (c.r != runC.r || c.g != runC.g || c.b != runC.b)) flush(x);
                if (runStart < 0) { runStart = x; runC = c; }
            }
            flush(g.W);
        }
        auto tileXY = [&](int x, int y, int& ox, int& oy) {
            ox = mx + (int)((x + 0.5 + 0.5 * (y & 1)) * sc);
            oy = my + (int)((y + 0.5) * sc);
        };
        int cr = std::max(2, (int)(sc * 0.7));
        for (auto& kv : tlCities) {
            const HistCity& c = kv.second;
            int ox, oy;
            tileXY(c.x, c.y, ox, oy);
            cv->fillCircle(ox, oy, cr + 1, rgb(10, 10, 10));
            cv->fillCircle(ox, oy, cr, rgb(250, 250, 245));
            if (c.owner >= 0 && c.owner < (int)g.civs.size()) cv->fillCircle(ox, oy, std::max(1, cr - 2), civColor(c.owner));
        }
        // this turn's events flash on the map
        for (auto& e : g.histEvents) {
            if (e.x < 0 || e.turn > h.turn || e.turn < h.turn - 3) continue;
            int ox, oy;
            tileXY(e.x, e.y, ox, oy);
            double age = (h.turn - e.turn) / 4.0;
            int r = cr + 4 + (int)(age * 10);
            Color ec = e.kind == HK_CAPTURE || e.kind == HK_RAZE || e.kind == HK_NUKE ? rgb(255, 90, 60) : e.kind == HK_WONDER ? rgb(255, 220, 110) : rgb(230, 240, 255);
            cv->circle(ox, oy, r, ec, 2);
        }
        // the story so far, newest first
        int lx = px + pw - listW - 20, ly = top;
        cv->fillRoundRectGrad(lx, ly, listW, areaH, 8, rgb(30, 36, 48), rgb(22, 26, 34));
        cv->text(lx + 14, ly + 10, "Events", 16, C_GOLD, AL_LEFT, true);
        int y = ly + 38;
        for (int k = (int)g.histEvents.size() - 1; k >= 0 && y < ly + areaH - 30; k--) {
            const HistEvent& e = g.histEvents[k];
            if (e.turn > h.turn) continue;
            bool fresh = e.turn >= h.turn - 1;
            auto lines = wrap(e.text, listW - 60, 12);
            Color dot = e.civ >= 0 && e.civ < (int)g.civs.size() ? civColor(e.civ) : rgb(200, 200, 200);
            cv->fillCircle(lx + 18, y + 7, 5, dot);
            cv->text(lx + 30, y, "T" + std::to_string(e.turn), 11, C_DIM, AL_LEFT, true);
            int ty = y;
            for (auto& l : lines) { cv->text(lx + 66, ty, l, 12, fresh ? C_TEXT : rgb(190, 196, 206), AL_LEFT, fresh); ty += 15; }
            y = ty + 6;
        }
        // who is who
        int gx = px + 24, gy = top + 4;
        for (int c = FIRST_PRIMATE_CIV; c < (int)g.civs.size(); c++) {
            if (g.civs[c].minor) continue;
            size_t si = (size_t)c * HS_COUNT;
            bool alive = si < h.stats.size() && h.stats[si + HS_SCORE] > 0;
            cv->fillRectA(gx - 4, gy - 2, 150, 18, rgb(0, 0, 0), 120);
            cv->fillCircle(gx + 5, gy + 7, 5, civColor(c));
            cv->text(gx + 15, gy, g.civs[c].name, 12, alive ? C_TEXT : C_DIM);
            gy += 18;
        }
    } else {
        // ---- the graphs
        int bx = px + 20, bw = 128;
        for (int s = 0; s < HS_COUNT; s++) {
            if (s == HS_ERA) continue;
            button(bx, top, bw, 26, Game::histStatName(s), true, [this, s] { tlStat = s; }, "", tlStat == s ? rgb(70, 96, 130) : C_PANEL2, 12);
            bx += bw + 6;
            if (bx + bw > px + pw - 20) { bx = px + 20; top += 32; }
        }
        top += 40;
        int legendW = 220;
        int gx = px + 70, gy = top, gw = pw - legendW - 110, gh = by - top - 40;
        // range
        int lo = 0, hi = 1;
        for (auto& ht : g.history)
            for (int c = FIRST_PRIMATE_CIV; c < (int)g.civs.size(); c++) {
                size_t si = (size_t)c * HS_COUNT;
                if (si + HS_COUNT > ht.stats.size() || ht.stats[si + HS_SCORE] <= 0) continue;
                lo = std::min(lo, ht.stats[si + tlStat]);
                hi = std::max(hi, ht.stats[si + tlStat]);
            }
        cv->fillRect(gx, gy, gw, gh, rgb(26, 30, 40));
        for (int k = 0; k <= 4; k++) {  // gridlines and values
            int yy = gy + gh - k * gh / 4;
            cv->lineA(gx, yy, gx + gw, yy, rgb(255, 255, 255), 1, 26);
            cv->text(gx - 8, yy - 7, std::to_string(lo + (hi - lo) * k / 4), 11, C_DIM, AL_RIGHT);
        }
        auto X = [&](int k) { return gx + (int)((double)k / std::max(1, n - 1) * gw); };
        auto Y = [&](int v) { return gy + gh - (int)((double)(v - lo) / std::max(1, hi - lo) * gh); };
        // with colour-blind colours, each line also has its own pattern: solid, dashed, dotted, dash-dot
        auto pattern = [&](int c, int px2) {
            if (!colourblind) return true;
            int k = 0;
            for (int o = FIRST_PRIMATE_CIV; o < c; o++) if (!g.civs[o].minor) k++;
            int pos = px2 - gx;
            switch (k % 4) {
                case 1: return (pos / 12) % 2 == 0;
                case 2: return (pos / 4) % 2 == 0;
                case 3: return pos % 22 < 12 || (pos % 22 >= 16 && pos % 22 < 18);
                default: return true;
            }
        };
        for (int c = FIRST_PRIMATE_CIV; c < (int)g.civs.size(); c++) {
            if (g.civs[c].minor) continue;
            int lastX = -1, lastY = -1;
            int step = std::max(1, n / std::max(1, gw / 2));  // no more points than pixels
            for (int k = 0; k < n; k += step) {
                const HistTurn& ht = g.history[k];
                size_t si = (size_t)c * HS_COUNT;
                if (si + HS_COUNT > ht.stats.size() || ht.stats[si + HS_SCORE] <= 0) { lastX = -1; continue; }
                int xx = X(k), yy = Y(ht.stats[si + tlStat]);
                if (lastX >= 0 && pattern(c, xx)) cv->line(lastX, lastY, xx, yy, civColor(c), c == g.player ? 3 : 2);
                lastX = xx; lastY = yy;
            }
        }
        // the turn being looked at
        int cx = X(tlIdx);
        cv->lineA(cx, gy, cx, gy + gh, rgb(255, 230, 150), 1, 200);
        cv->text(gx, gy + gh + 8, g.history.front().date, 11, C_DIM);
        cv->text(gx + gw, gy + gh + 8, g.history.back().date, 11, C_DIM, AL_RIGHT);
        hot(gx, gy, gw, gh, [this, gx, gw, n] {
            tlPlay = false;
            tlSeek((int)std::lround((double)(mouseX - gx) / std::max(1, gw) * (n - 1)));
        }, "Click to go to a turn");
        // legend, highest first at the cursor
        std::vector<std::pair<int, int>> rows;
        for (int c = FIRST_PRIMATE_CIV; c < (int)g.civs.size(); c++) {
            if (g.civs[c].minor) continue;
            size_t si = (size_t)c * HS_COUNT;
            bool alive = si + HS_COUNT <= h.stats.size() && h.stats[si + HS_SCORE] > 0;
            rows.push_back({alive ? h.stats[si + tlStat] : -1000000, c});
        }
        std::sort(rows.rbegin(), rows.rend());
        int lx = gx + gw + 24, ly = gy;
        cv->text(lx, ly, Game::histStatName(tlStat), 15, C_GOLD, AL_LEFT, true);
        ly += 26;
        for (auto& r : rows) {
            int c = r.second;
            for (int sx2 = 0; sx2 < 18; sx2 += 2) if (pattern(c, gx + sx2 * 2)) cv->fillRect(lx + sx2, ly + 6, 2, 4, civColor(c));
            cv->text(lx + 22, ly, g.civs[c].name, 13, c == g.player ? C_GOLD : C_TEXT, AL_LEFT, c == g.player);
            cv->text(lx + legendW - 20, ly, r.first > -1000000 ? std::to_string(r.first) : "-", 13, C_TEXT, AL_RIGHT, true);
            ly += 20;
        }
    }
}
