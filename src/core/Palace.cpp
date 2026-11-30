// Rebirth of Civilisation - the palace
// As in the first Civilizations, the people show their gratitude by adding to their leader's palace. A
// favour is earned for founding the first city, each new era, each wonder, each population milestone and the
// first conquests; the leader then chooses which part to build or rebuild - hall, towers, wings, gardens,
// courtyard or outer wall - in the style of any era the people have reached. It is purely for show.
// SPDX-License-Identifier: MIT
#include "Game.h"
#include <algorithm>

const char* Game::palacePartName(int part) {
    static const char* N[PAL_COUNT] = {"Great Hall", "Left Tower", "Right Tower", "Left Wing", "Right Wing", "Left Garden", "Right Garden",
                                       "Courtyard", "Outer Wall"};
    return part >= 0 && part < PAL_COUNT ? N[part] : "?";
}

static const int POP_STEPS[] = {10, 25, 45, 70, 100, 140, 190, 250, 320, 400};

void Game::palaceTurn(int c) {
    Civ& cv = civs[c];
    if (cv.palace.size() != PAL_COUNT) cv.palace.assign(PAL_COUNT, 0);
    if (numCities(c) == 0) return;
    int earned = 0;
    std::vector<std::string> why;
    if (cv.palace[PAL_HALL] == 0 && cv.palaceBuilt == 0) {  // the first city: a hall is raised for the leader
        cv.palace[PAL_HALL] = 1;
        cv.palaceBuilt = 1;
        notify(c, "Your people have raised a hall for you in your capital. As your civilisation grows they will add to it: see the Palace (Empire screen).");
    }
    int e = era(c);
    if (e > cv.palaceEra) {
        if (cv.palaceEra > 0) { earned++; why.push_back("entering the " + std::string(ERA_NAMES[e]) + " era"); }
        cv.palaceEra = e;
    }
    int pop = 0;
    for (auto& ci : cities) if (ci.alive && ci.owner == c) pop += ci.pop;
    while (cv.palacePopStep < (int)(sizeof(POP_STEPS) / sizeof(POP_STEPS[0])) && pop >= POP_STEPS[cv.palacePopStep]) {
        earned++;
        why.push_back("a people " + std::to_string(POP_STEPS[cv.palacePopStep]) + " strong");
        cv.palacePopStep++;
    }
    int wonders = 0;
    for (size_t b = 0; b < g_buildings.size(); b++)
        if (g_buildings[b].wonder && wonderCity[b] >= 0 && cities[wonderCity[b]].alive && cities[wonderCity[b]].owner == c) wonders++;
    if (wonders > cv.palaceWonders) {
        earned += wonders - cv.palaceWonders;
        why.push_back(wonders - cv.palaceWonders == 1 ? "a new wonder" : "new wonders");
        cv.palaceWonders = wonders;
    }
    int caps = std::min(cv.citiesCaptured, 5);  // the first five conquests
    if (caps > cv.palaceCaps) {
        earned += caps - cv.palaceCaps;
        why.push_back("victory in battle");
        cv.palaceCaps = caps;
    }
    if (earned <= 0) return;
    cv.palaceFavours += earned;
    std::string w;
    for (size_t k = 0; k < why.size(); k++) w += (k ? (k + 1 == why.size() ? " and " : ", ") : "") + why[k];
    notify(c, "In honour of " + w + ", your people wish to add to your palace. Choose what to build on the Palace screen (Empire screen).");
}

bool Game::canBuildPalace(int c, int part, int style, std::string* why) const {
    auto fail = [&](const std::string& m) { if (why) *why = m; return false; };
    const Civ& cv = civs[c];
    if (part < 0 || part >= PAL_COUNT || style < 1 || style > NUM_ERAS - 1) return fail("Not possible");
    if (cv.palaceFavours <= 0) return fail("Your people have no new addition to offer yet");
    if (style > std::max(1, era(c))) return fail("Your people have not yet reached the " + std::string(ERA_NAMES[style]) + " era");
    if ((int)cv.palace.size() == PAL_COUNT && cv.palace[part] == style) return fail("It is already built in that style");
    if (part != PAL_HALL && cv.palace.size() == PAL_COUNT && cv.palace[PAL_HALL] == 0) return fail("Build the Great Hall first");
    return true;
}

bool Game::buildPalace(int c, int part, int style) {
    if (!canBuildPalace(c, part, style)) return false;
    Civ& cv = civs[c];
    if (cv.palace.size() != PAL_COUNT) cv.palace.assign(PAL_COUNT, 0);
    cv.palace[part] = style;
    cv.palaceFavours--;
    cv.palaceBuilt++;
    return true;
}
