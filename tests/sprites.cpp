// Checks the painted unit sprites: every one listed belongs to a unit, reads, stands inside its picture and takes its owner's colour.
// SPDX-License-Identifier: MIT
#include "../src/ui/Sprites.h"
#include "../src/core/Game.h"
#include <cstdio>
#include <fstream>
#include <string>

int main(int argc, char** argv) {
    initData();
    std::string dir = argc > 1 ? argv[1] : "assets/sprites/";
    int bad = 0, listed = 0;
    auto check = [&](bool ok, const std::string& what) { if (!ok) { bad++; std::printf("FAIL: %s\n", what.c_str()); } };
    std::ifstream f(dir + "sprites.txt");
    for (std::string l; std::getline(f, l);) if (!l.empty()) listed++;
    Sprites sp;
    check(sp.open(dir) && sp.count() == listed && listed > 0, "every sprite in the list belongs to a unit, once");
    for (size_t u = 0; u < g_units.size(); u++) for (int people = -1; people < Sprites::peoples(); people++) {
        if (!sp.has((int)u, people)) continue;
        auto* s = sp.find((int)u, people);
        if (!s) continue;
        check(people < 0 || s != sp.find((int)u), g_units[u].name + ": a people's own sprite is not used");
        listed--;
        check(s->footX > 0 && s->footX < s->w && s->footY > 0 && s->footY <= s->h, g_units[u].name + ": feet outside the picture");
        uint64_t kr = 0, kb = 0;
        long red = 0, blue = 0;
        int solid = 0;
        auto sum = [&](const Sprites::Image& im, long& r, long& b) {
            check(im.w == 60 && im.h == 70 && im.argb.size() == 60u * 70u, g_units[u].name + ": wrong size");
            for (uint32_t p : im.argb) {
                uint32_t a = p >> 24;
                if (a > 128) solid++;
                check(((p >> 16) & 255) <= a && ((p >> 8) & 255) <= a && (p & 255) <= a, g_units[u].name + ": not premultiplied");
                r += (p >> 16) & 255; b += p & 255;
            }
        };
        long r1 = 0, b1 = 0, r2 = 0, b2 = 0;
        sum(sp.painted((int)u, people, rgb(230, 20, 20), 60, 70, kr), r1, b1);
        sum(sp.painted((int)u, people, rgb(20, 20, 230), 60, 70, kb), r2, b2);
        red = r1 - r2; blue = b2 - b1;
        bool wild = g_units[u].primate == -2;
        check(kr != kb && solid > 1000 && (wild || (red > 3000 && blue > 3000)), g_units[u].name + ": does not show its owner's colour");
    }
    for (int p = 0; p < (int)g_primates.size(); p++) {
        if (!sp.has(Sprites::LEADER, p)) continue;
        listed--;
        uint64_t k = 0;
        for (int d : {24, 48, 108}) {
            auto& im = sp.portrait(p, rgb(230, 20, 20), d, k);
            int solid = 0;
            for (uint32_t a : im.argb) solid += (a >> 24) > 128;
            check(im.w == d && im.h == d && solid > d * d * 4 / 10, g_primates[p].name + ": no portrait");
        }
    }
    for (int part = 0; part < 6; part++)
        for (int style = 1; style <= 8; style++) {
            bool ok = sp.has(Sprites::PALACE + part, style) && sp.find(Sprites::PALACE + part, style);
            check(ok, "a part of the palace is missing");
            if (ok) listed--;
        }
    check(sp.grounds(800, 400).w == 800, "the palace grounds are missing");
    for (int w : {1600, 1024}) {
        auto& im = sp.title(w, 768);
        check(im.w == w && im.h == 768 && (im.argb[im.argb.size() / 2] >> 24) == 255, "the title scene is missing");
    }
    check(listed == 0, "a sprite file is missing or damaged");
    int w, h;
    std::vector<uint8_t> out, junk(40, 0xAB);
    check(!Sprites::decodeQoi(junk, w, h, out), "rubbish is refused");
    std::printf(bad ? "%d problems\n" : "sprites ok\n", bad);
    return bad ? 1 : 0;
}
