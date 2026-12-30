// Rebirth of Civilisation - rules engine: map helpers, research, cities, units, combat
// SPDX-License-Identifier: MIT
#include "Game.h"
#include <queue>
#include <cstdio>

const char* orderName(int o) {
    switch (o) {
        case ORD_FORTIFY: return "Fortified";
        case ORD_SLEEP: return "Sleeping";
        case ORD_GOTO: return "Moving";
        case ORD_BUILD: return "Building";
        case ORD_EXCAVATE: return "Excavating";
        case ORD_DECON: return "Decontaminating";
        case ORD_SKIP: return "Skipping turn";
        default: return "Awaiting orders";
    }
}

// ============================================================ hex helpers (odd-r offset, pointy top)
static const int DIRS[2][6][2] = {
    {{+1, 0}, {0, -1}, {-1, -1}, {-1, 0}, {-1, +1}, {0, +1}},
    {{+1, 0}, {+1, -1}, {0, -1}, {-1, 0}, {0, +1}, {+1, +1}},
};

int Game::neighbors(int x, int y, Pt out[6]) const {
    int n = 0;
    int par = y & 1;
    for (int d = 0; d < 6; d++) {
        int nx = x + DIRS[par][d][0], ny = y + DIRS[par][d][1];
        if (ny >= 0 && ny < H) out[n++] = {wrapX(nx), ny};
    }
    return n;
}

bool Game::neighborDir(int x, int y, int d, Pt& out) const {
    int par = y & 1;
    out = {wrapX(x + DIRS[par][d][0]), y + DIRS[par][d][1]};
    return inMap(out.x, out.y);
}

int Game::dist(int x1, int y1, int x2, int y2) const {
    if (x2 - x1 > W / 2) x2 -= W;  // the short way round the world
    else if (x1 - x2 > W / 2) x2 += W;
    int q1 = x1 - (y1 - (y1 & 1)) / 2, q2 = x2 - (y2 - (y2 & 1)) / 2;
    int dq = q1 - q2, dr = y1 - y2;
    return (std::abs(dq) + std::abs(dr) + std::abs(dq + dr)) / 2;
}

std::vector<Pt> Game::ring(int x, int y, int r) const {
    std::vector<Pt> out;
    int x0 = x - r - 1, x1 = std::min(x + r + 1, x0 + W - 1);
    for (int yy = std::max(0, y - r); yy <= std::min(H - 1, y + r); yy++)
        for (int xx = x0; xx <= x1; xx++)
            if (dist(x, y, wrapX(xx), yy) <= r) out.push_back({wrapX(xx), yy});
    return out;
}

// ============================================================ civ queries
int Game::policyPct(int c, PolicyEffect e) const {
    int v = 0;
    for (size_t p = 0; p < g_policies.size(); p++)
        if (civs[c].policies[p] && g_policies[p].eff == e) v += g_policies[p].value;
    return v;
}

bool Game::ownsWonderSpecial(int c, BSpecial s) const {
    for (size_t b = 0; b < g_buildings.size(); b++) {
        if (!g_buildings[b].wonder || g_buildings[b].special != s) continue;
        int cid = wonderCity[b];
        if (cid >= 0 && cities[cid].alive && cities[cid].owner == c) return true;
    }
    return false;
}

bool Game::atWar(int a, int b) const {
    if (a == b || a < 0 || b < 0) return false;
    if (a == CIV_HUMANS || b == CIV_HUMANS) return false;
    if (a == CIV_FERAL || b == CIV_FERAL) return true;
    return civs[a].war[b] != 0;
}

int Game::era(int c) const {
    int e = 0;
    for (size_t t = 0; t < g_techs.size(); t++)
        if (civs[c].techs[t]) e = std::max(e, g_techs[t].era);
    return e;
}

int Game::numCities(int c) const {
    int n = 0;
    for (auto& ci : cities) if (ci.alive && ci.owner == c) n++;
    return n;
}

int Game::militaryPower(int c) const {
    int p = 0;
    for (auto& u : units)
        if (u.alive && u.owner == c && g_units[u.type].military())
            p += std::max(g_units[u.type].str, g_units[u.type].rstr) * u.hp / 100;
    return p;
}

int Game::score(int c) const {
    const Civ& cv = civs[c];
    int s = 0;
    for (auto& ci : cities) if (ci.alive && ci.owner == c) s += 10 + ci.pop * 3;
    for (auto t : cv.techs) if (t) s += 5;
    for (size_t b = 0; b < g_buildings.size(); b++)
        if (g_buildings[b].wonder && wonderCity[b] >= 0 && cities[wonderCity[b]].owner == c) s += 25;
    s += cv.policiesAdopted * 8 + cv.ruinsExcavated * 5 + traitCount(c) * 5 + bandMembers(c);
    return s;
}

// The calendar follows the progress of the most advanced species, not the turn number:
// while brains and language are still evolving each turn spans thousands of years; once
// science takes over, turns shrink era by era as in Civilization (about 40 years down to 1).
int Game::yearsPerTurn() const {
    int trunk = -1, topEra = 0;
    for (int c = FIRST_PRIMATE_CIV; c < (int)civs.size(); c++) {
        if (!civs[c].alive) continue;
        for (int t = TR_NEOCORTEX; t <= TR_ABSTRACT; t++) if (hasTrait(c, t)) trunk = std::max(trunk, t);
        topEra = std::max(topEra, era(c));
    }
    int y;
    if (trunk < TR_ADV_SPEECH) {
        static const int EVO_YEARS[] = {20000, 10000, 6000, 3000, 1000};  // none, Neocortex, Gestures, Proto-Speech, Speech
        y = EVO_YEARS[trunk + 1];
    } else {
        static const int ERA_YEARS[NUM_ERAS] = {50, 50, 40, 25, 20, 10, 5, 2, 1};
        y = ERA_YEARS[std::clamp(topEra, 0, NUM_ERAS - 1)];
    }
    // the same span of history at every speed: phases last more turns on slower speeds, so each turn covers fewer years
    return std::max(1, (int)((long long)y * 170 / costPct));
}

std::string Game::calendarPhase() const {
    int y = yearsPerTurn();
    if (!warHappened) return "The last days of humanity";
    bool science = false;
    for (int c = FIRST_PRIMATE_CIV; c < (int)civs.size(); c++) if (civs[c].alive && hasTrait(c, TR_ADV_SPEECH)) science = true;
    return std::string(science ? "Age of science" : "Age of evolution") + ": " + std::to_string(y) + (y == 1 ? " year" : " years") + " per turn";
}

static std::string withCommas(long long v) {
    std::string s = std::to_string(v), out;
    int n = 0;
    for (int i = (int)s.size() - 1; i >= 0; i--) {
        out.insert(out.begin(), s[i]);
        if (++n % 3 == 0 && i > 0 && s[i - 1] != '-') out.insert(out.begin(), ',');
    }
    return out;
}

std::string Game::dateString(int t) const {
    static const char* pro[] = {"January 2032", "July 2032", "January 2033", "July 2033", "January 2034", "August 2034"};
    if (t <= PROLOGUE_TURNS) return pro[std::max(0, t - 1)];
    std::string s = "Year " + withCommas(std::max(1LL, yearAF)) + " AF";
    if (yearAF < 10000) s += " (" + std::to_string(2034 + yearAF) + " AD)";
    return s;
}

std::string Game::shortDate() const {
    if (turn <= PROLOGUE_TURNS) return dateString(turn);
    return withCommas(std::max(1LL, yearAF)) + " AF";
}

// ============================================================ strategic resources
int Game::resourceCount(int c, int r) const {
    if (c < 0 || c >= (int)civs.size()) return 0;
    if (resDirty || resCache.size() != civs.size()) {
        resCache.assign(civs.size(), std::vector<int>(R_COUNT, 0));
        for (int y = 0; y < H; y++)
            for (int x = 0; x < W; x++) {
                const Tile& t = at(x, y);
                if (t.owner < 0 || t.res == R_NONE || t.owner >= (int)civs.size()) continue;
                if (resourceVisible(t.owner, x, y) && resourceTapped(x, y)) resCache[t.owner][t.res]++;
            }
        resDirty = false;
    }
    return resCache[c][r];
}

bool Game::hasResource(int c, int r) const {
    if (resourceCount(c, r) > 0) return true;
    if (c >= FIRST_PRIMATE_CIV && lentResource(c, r)) return true;
    if (allyResource(c, r)) return true;  // from an allied tribe
    return r == R_IRON && (resourceCount(c, R_SCRAP) > 0 || allyResource(c, R_SCRAP));
}

bool Game::hasNeeds(int c, const std::vector<int>& needs) const {
    for (int r : needs) if (!hasResource(c, r)) return false;
    return true;
}

// ============================================================ research
bool Game::canResearch(int c, int t) const {
    if (t < 0 || civs[c].techs[t]) return false;
    if (g_techs[t].trait >= 0 && !hasTrait(c, g_techs[t].trait)) return false;
    for (int p : g_techs[t].prereqs) if (!civs[c].techs[p]) return false;
    return eraGate(c, t) < 0;
}

// No people can run far ahead of itself: a technology waits until every one of the era two before its own is known.
int Game::eraGate(int c, int t) const {
    int worst = -1;
    for (size_t k = 0; k < g_techs.size(); k++)
        if (g_techs[k].era <= g_techs[t].era - 2 && !civs[c].techs[k] && (worst < 0 || g_techs[k].era < worst)) worst = g_techs[k].era;
    return worst;
}

std::vector<uint8_t> Game::techPath(int c, int goal) const {
    std::vector<uint8_t> need(g_techs.size(), 0);
    if (goal < 0) return need;
    std::vector<int> stack = {goal};
    int gated = -1;  // eras up to this one are needed in full
    while (!stack.empty()) {
        int t = stack.back();
        stack.pop_back();
        if (need[t] || civs[c].techs[t]) continue;
        need[t] = 1;
        for (int p : g_techs[t].prereqs) stack.push_back(p);
        if (g_techs[t].era - 2 > gated) {
            gated = g_techs[t].era - 2;
            for (size_t k = 0; k < g_techs.size(); k++) if (g_techs[k].era <= gated) stack.push_back((int)k);
        }
    }
    return need;
}

void Game::setResearch(int c, int t) {
    Civ& cv = civs[c];
    if (!canResearch(c, t)) return;
    cv.research = t;
    if (cv.scienceBank > 0) {
        int b = cv.scienceBank;
        cv.scienceBank = 0;
        addScience(c, b);
    }
}

int Game::nextTowardGoal(int c, int goal) const {
    if (goal < 0 || civs[c].techs[goal]) return -1;
    std::vector<uint8_t> need = techPath(c, goal);
    int best = -1;
    for (size_t t = 0; t < g_techs.size(); t++)
        if (need[t] && canResearch(c, (int)t) && (best < 0 || techCost(t) < techCost(best))) best = (int)t;
    return best;
}

void Game::setGoal(int c, int t) {
    Civ& cv = civs[c];
    if (t < 0 || cv.techs[t]) return;
    cv.goal = t;
    int n = canResearch(c, t) ? t : nextTowardGoal(c, t);
    if (n >= 0) setResearch(c, n);
}

std::string Game::techUnlocks(int c, int t) const {
    std::string s;
    auto add = [&](const std::string& n) { s += (s.empty() ? "" : ", ") + n; };
    for (auto& u : g_units)
        if (u.techId == t && (u.primate == -1 || u.primate == civs[c].primate) && uniqueFor(c, unitIndex(u.name)) == unitIndex(u.name)) add(u.name);
    for (auto& b : g_buildings) if (b.techId == t) add(b.name + (b.wonder ? " (Wonder)" : ""));
    for (auto& im : g_improvements) if (im.techId == t && !im.name.empty()) add(im.name);
    for (int r = ROAD_TRACK + 1; r < ROAD_LEVELS; r++) if (g_roads[r].techId == t) add(g_roads[r].name);
    if (t == ID.tCanals) add("Canals (a city project)");
    if (t == ID.tSteam) add("Canal Locks (canals over hills)");
    for (auto& p : g_policies) if (p.techId == t) add(p.name + " (tradition)");
    return s;
}

// what the people make of each new age
static const char* ERA_TEXT[NUM_ERAS] = {
    "",
    "The bands have become tribes. They have words for one another, gods in the trees, and gardens worth staying for.",
    "Laws are cut into bark, metal runs into moulds, and the first towns have names that strangers know.",
    "Philosophers argue in the shade of real columns. Your people have begun to ask not only how the world works, but why.",
    "Oaths, guilds and castle walls: an age of banners, when the word of a ruler carries as far as a rider can go.",
    "The humans' machines are no longer mysteries but lessons. What they lost, your people are taking back piece by piece.",
    "Chimneys rise over the old ruins and the nights are bright again. Everything is faster now - including the mistakes.",
    "Your people hold the powers that ended the last world. What is done with them this time is up to you.",
    "All that the humans knew, and the one thing they never learned. The Rebirth of civilisation is within reach."};

void Game::grantTech(int c, int t, bool announce) {
    Civ& cv = civs[c];
    if (cv.techs[t]) return;
    int eraBefore = era(c);
    cv.techs[t] = 1;
    if (t == ID.tLaw) {  // our borders close: foreign armies at peace with us must leave
        for (int x = FIRST_PRIMATE_CIV; x < (int)civs.size(); x++)
            if (x != c && civs[x].alive && !civs[x].war[c] && !hasAgreement(AG_OPEN_BORDERS, c, x)) expelUnits(x, c);
    }
    if (cv.research == t) {
        // completed normally: carry the overflow; granted for free: refund partial progress
        int leftover = cv.techProgress[t] >= techCost(t) ? cv.techProgress[t] - techCost(t) : cv.techProgress[t];
        cv.research = -1;
        cv.scienceBank += leftover;
    }
    if (cv.goal == t) cv.goal = -1;
    markResourcesDirty();
    if (announce && (c == player || human(c))) {
        std::string unlocks = techUnlocks(c, t);
        std::string extra;
        if (t == ID.tCurrency) {
            extra = "\n\nYour civilisation now earns GOLD. Gold can be used to purchase units and buildings in cities.";
            if (cv.gold > 0) extra += " Your " + std::to_string(cv.gold) + " food in store becomes your first " + std::to_string(cv.gold) + " gold.";
        }
        if (t == ID.tLaw)
            extra = "\n\nYOUR BORDERS ARE NOW CLOSED. In peacetime, other civilisations' armies may no longer enter your lands unless you "
                    "open your borders to them in a deal. You can also impose embargoes from the Diplomacy screen.";
        if (t == ID.tCultivation)
            extra = "\n\nTHE END OF WANDERING. Your bands can now settle down and found cities (B). A band of N members founds a city of "
                    "size 1 + (N-1)/2. Choose the spot well - this will be the heart of your civilisation.";
        if (t == ID.tRafts) extra = "\n\nLand units can now embark onto coastal waters.";
        if (t == ID.tNavigation) extra = "\n\nEmbarked units can now cross the open ocean.";
        if (t == ID.tRadiology) extra = "\n\nGatherers can now decontaminate fallout.";
        for (int k = 0; k < RUIN_TIERS; k++)
            if (g_ruinTierTech[k] == t)
                extra = std::string("\n\nThe wreckage of humanity holds new secrets: Gatherers can now excavate ") +
                        RUIN_TIER_NAME[k] + " from human ruins.";
        for (auto& r : g_resources)
            if (r.revealTechId == t && !r.name.empty())
                extra += "\n\nYour people can now recognise deposits of " + r.name + (r.kind == RK_STRATEGIC ? " (strategic resource)" : "") + ". To use it, build this on it - " + r.hint + ".";
        if (g_techs[t].name == "Bronze Working")
            extra += "\n\nWith both Copper and Tin inside your borders you can train the Bronze Phalanx.";
        std::string body = g_techs[t].flavor;
        if (!unlocks.empty()) body += "\n\nUnlocks: " + unlocks;
        body += extra;
        std::string leads;
        for (size_t k = 0; k < g_techs.size(); k++)
            if (!cv.techs[k] && std::find(g_techs[k].prereqs.begin(), g_techs[k].prereqs.end(), t) != g_techs[k].prereqs.end())
                leads += (leads.empty() ? "" : ", ") + g_techs[k].name;
        if (!leads.empty()) body += "\n\nLeads to: " + leads;
        popup(c, POP_TECH, "Discovered: " + g_techs[t].name, body);
        notify(c, "Research complete: " + g_techs[t].name);
    }
    if (int now = era(c); now > eraBefore && isMajor(c) && turn > 0) {  // a new age
        if (announce && (c == player || human(c))) {
            std::string body = ERA_TEXT[now];
            int left = 0;
            std::string names;
            for (size_t k = 0; k < g_techs.size(); k++)
                if (g_techs[k].era == now - 1 && !cv.techs[k]) { left++; names += (names.empty() ? "" : ", ") + g_techs[k].name; }
            if (now + 1 < NUM_ERAS && left > 0)
                body += "\n\nBefore your people can go on to the " + std::string(ERA_NAMES[now + 1]) + " era they must finish what they began in the " + ERA_NAMES[now - 1] +
                        " era: " + names + ".";
            popup(c, POP_ERA, "The " + std::string(ERA_NAMES[now]) + " Era", body);
        }
        for (int v : viewers())
            if (v != c && civs[v].met[c]) notify(v, "The " + cv.name + " have entered the " + ERA_NAMES[now] + " era.");
    }
    if (cv.research < 0 && cv.goal >= 0) {
        int n = nextTowardGoal(c, cv.goal);
        if (n >= 0) setResearch(c, n);
    }
}

void Game::addScience(int c, int amount) {
    Civ& cv = civs[c];
    if (amount <= 0) return;
    if (c >= FIRST_PRIMATE_CIV && !hasTrait(c, TR_NEOCORTEX)) return;  // brains not yet able to learn
    if (cv.research < 0) {
        cv.scienceBank += amount;
        return;
    }
    int t = cv.research;
    cv.techProgress[t] += amount;
    if (cv.techProgress[t] >= techCost(t)) {
        grantTech(c, t);  // leftover goes to bank, next research picked from goal
        if (cv.research >= 0 && cv.scienceBank > 0) {
            int b = cv.scienceBank;
            cv.scienceBank = 0;
            addScience(c, b);
        }
    }
}

int Game::researchTurns(int c) const {
    const Civ& cv = civs[c];
    if (cv.research < 0) return 0;
    int left = techCost(cv.research) - cv.techProgress[cv.research];
    int s = std::max(1, cv.sciencePerTurn);
    return std::max(1, (left + s - 1) / s);
}

// ============================================================ evolution
std::vector<Pressure> Game::evolutionPressures(int c) const {
    std::vector<Pressure> out;
    const Civ& cv = civs[c];
    int nc = 0, pop = 0;
    for (auto& ci : cities) if (ci.alive && ci.owner == c) { nc++; pop += ci.pop; }
    // social
    int members = bandMembers(c), bands = numBands(c);
    if (nc == 0)
        out.push_back({"Band life", std::min(5, 1 + members / 4), PC_SOCIAL, "Living in close-knit bands rewards communication (+1, +1 per 4 band members, up to +5)."});
    else
        out.push_back({"Group living", std::min(8, 1 + nc), PC_SOCIAL, "Living in larger, settled groups rewards communication (+1, +1 per city, up to +8)."});
    if (pop / 3) out.push_back({"Crowding", std::min(8, pop / 3), PC_SOCIAL, "Dense populations compete for status and mates (+1 per 3 population, up to +8)."});
    int stories = std::min(6, cv.culturePerTurn / 3);
    if (stories) out.push_back({"Shared stories", stories, PC_SOCIAL, "Culture rewards those who speak and remember (+1 per 3 Culture per turn, up to +6)."});
    // ecological
    out.push_back({"Survival", 2, PC_ECOLOGY, "Every generation, the cleverest at finding food survive."});
    if (bands > 0 && nc == 0)
        out.push_back({"Roaming", 2, PC_ECOLOGY, "Always on the move: new lands, new food, new dangers."});
    int hungry = 0;
    for (auto& u : units)
        if (u.alive && u.owner == c && g_units[u.type].cls == UnitClass::Band && bandForage(u) < u.band) hungry++;
    if (hungry) out.push_back({"Hunger", std::min(3, 1 + hungry), PC_ECOLOGY, "Bands that cannot find enough food (+1, +1 per hungry band, up to +3)."});
    int land = 0, harsh = 0;
    for (int y = 0; y < H; y++)
        for (int x = 0; x < W; x++) {
            const Tile& t = at(x, y);
            if (t.owner != c || isWater(x, y)) continue;
            land++;
            if (t.terrain == T_TUNDRA || t.terrain == T_SNOW || t.terrain == T_DESERT || t.mountain) harsh++;
        }
    if (land / 12) out.push_back({"Wide ranging", std::min(5, land / 12), PC_ECOLOGY, "Mastering a large territory (+1 per 12 land tiles, up to +5)."});
    if (harsh / 4) out.push_back({"Harsh climate", std::min(3, harsh / 4), PC_ECOLOGY, "Cold, drought and mountains in your lands (+1 per 4 harsh tiles, up to +3)."});
    if (warHappened && turn <= PROLOGUE_TURNS + dur(30))
        out.push_back({"Nuclear winter", 3, PC_ECOLOGY, "The dark, cold years after the Fall cull the weak (lasts " + std::to_string(dur(30)) + " turns)."});
    // conflict
    bool war = false;
    for (int o = FIRST_PRIMATE_CIV; o < (int)civs.size(); o++) if (cv.war[o] && civs[o].alive) war = true;
    if (war) out.push_back({"War", 3, PC_CONFLICT, "Being at war with rival primates."});
    if (cv.battles) out.push_back({"Battles", std::min(4, cv.battles), PC_CONFLICT, "Each fight your people took part in this turn (up to +4)."});
    int beasts = 0;
    for (auto& u : units) {
        if (!u.alive || u.owner != CIV_FERAL) continue;
        bool near = false;
        for (auto& ci : cities) if (ci.alive && ci.owner == c && dist(ci.x, ci.y, u.x, u.y) <= 4) near = true;
        for (auto& b : units)
            if (b.alive && b.owner == c && g_units[b.type].cls == UnitClass::Band && dist(b.x, b.y, u.x, u.y) <= 3) near = true;
        if (near) beasts++;
    }
    if (beasts) out.push_back({"Predators", std::min(3, beasts), PC_CONFLICT, "Feral packs prowling near your settlements or bands (up to +3)."});
    // mutation
    int fall = 0;
    for (auto& t : tiles) if (t.owner == c && t.fallout) fall++;
    for (auto& u : units) if (u.alive && u.owner == c && at(u.x, u.y).fallout) fall += 2;
    if (fall) out.push_back({"Radiation", std::min(4, (fall + 1) / 2), PC_MUTATION, "Fallout in your lands and on your units drives mutation (up to +4)."});
    for (auto& tp : cv.tempPressures)
        out.push_back({tp.name + " (" + std::to_string(tp.turns) + ")", tp.value, tp.cat, "Lingering pressure from a disaster (" + std::to_string(tp.turns) + " more turns)."});
    if (warHappened && turn <= PROLOGUE_TURNS + dur(40))
        out.push_back({"Background radiation", 1, PC_MUTATION, "The whole planet is still mildly radioactive (lasts " + std::to_string(dur(40)) + " turns)."});
    return out;
}

std::vector<int> Game::evolutionRates(int c) const {
    std::vector<int> r(PC_COUNT, 0);
    for (auto& p : evolutionPressures(c)) r[p.cat] += p.value;
    if (const PrimateDef* pd = primate(c))
        for (auto& v : r) v = applyPct(v, pd->evoPct);
    return r;
}

int Game::traitCount(int c) const {
    int n = 0;
    for (auto t : civs[c].traits) n += t;
    return n;
}

bool Game::capstoneTaken(int c) const {
    for (size_t t = 0; t < g_traits.size(); t++) if (g_traits[t].capstone && hasTrait(c, (int)t)) return true;
    return false;
}

int Game::strandsStarted(int c) const {
    int n = 0;
    for (int st = ST_TOOL; st < ST_COUNT; st++) {
        for (size_t t = 0; t < g_traits.size(); t++)
            if (g_traits[t].strand == st && hasTrait(c, (int)t)) { n++; break; }
    }
    return n;
}

bool Game::strandStarted(int c, int st) const {
    for (size_t t = 0; t < g_traits.size(); t++)
        if (g_traits[t].strand == st && hasTrait(c, (int)t)) return true;
    return false;
}

bool Game::canEvolve(int c, int t) const {
    if (t < 0 || t >= (int)g_traits.size() || hasTrait(c, t)) return false;
    for (int p : g_traits[t].prereqs) if (!hasTrait(c, p)) return false;
    if (g_traits[t].capstone && capstoneTaken(c)) return false;
    int st = g_traits[t].strand;
    if (st != ST_TRUNK && !strandStarted(c, st) && strandsStarted(c) >= MAX_STRANDS) return false;
    return true;
}

bool Game::affordable(int c, int t) const {
    for (int k = 0; k < PC_COUNT; k++) if (civs[c].evoPool[k] < traitCost(t, k)) return false;
    return true;
}

int Game::evolveTurns(int c, int t) const {
    std::vector<int> r = civs[c].evoRate;
    if (r.empty() || turn == 1) r = evolutionRates(c);
    int turns = 0;
    for (int k = 0; k < PC_COUNT; k++) {
        int need = traitCost(t, k) - civs[c].evoPool[k];
        if (need <= 0) continue;
        if (r[k] <= 0) return -1;
        turns = std::max(turns, (need + r[k] - 1) / r[k]);
    }
    return turns;
}

std::string Game::traitBlocker(int c, int t) const {
    if (hasTrait(c, t)) return "Already evolved";
    for (int p : g_traits[t].prereqs) if (!hasTrait(c, p)) return "Requires " + g_traits[p].name;
    if (g_traits[t].capstone && capstoneTaken(c)) return "Your species has already specialised (only one final adaptation)";
    if (g_traits[t].strand != ST_TRUNK && !strandStarted(c, g_traits[t].strand) && strandsStarted(c) >= MAX_STRANDS)
        return "Your species has already committed to two strands";
    if (evolveTurns(c, t) < 0) {
        std::vector<int> r = evolutionRates(c);
        for (int k = 0; k < PC_COUNT; k++)
            if (traitCost(t, k) > civs[c].evoPool[k] && r[k] <= 0)
                return std::string("Your people face no ") + PRESSURE_NAMES[k] + " pressure";
    }
    return "";
}

void Game::refreshTraitFx(int c) {
    TraitFx f;
    for (size_t t = 0; t < g_traits.size(); t++) if (hasTrait(c, (int)t)) f += g_traits[t].fx;
    civs[c].fx = f;
}

void Game::setEvoGoal(int c, int t) {
    if (t >= 0 && !canEvolve(c, t)) return;
    civs[c].evoGoal = t;
}

void Game::gainTrait(int c, int t) {
    Civ& cv = civs[c];
    const TraitDef& tr = g_traits[t];
    for (int k = 0; k < PC_COUNT; k++) cv.evoPool[k] -= traitCost(t, k);
    cv.traits[t] = 1;
    refreshTraitFx(c);
    if (cv.evoGoal == t) cv.evoGoal = -1;
    notify(c, "Evolution: your people have developed " + tr.name + ".");
    std::string extra;
    if (tr.capstone) extra = "\n\nThis is your species' final adaptation. The other evolutionary paths are now closed.";
    popup(c, POP_EVOLUTION, "Evolution: " + tr.name, tr.flavor + "\n\n" + tr.effect + "." + extra);
    if (t == TR_SPEECH)
        for (int o = FIRST_PRIMATE_CIV; o < (int)civs.size(); o++)
            if (o != c && civs[o].alive && civs[o].met[c]) notify(o, "The " + cv.name + " have learned to speak.");
    if (cv.research < 0 && cv.goal >= 0) {
        int n = nextTowardGoal(c, cv.goal);
        if (n >= 0) setResearch(c, n);
    }
}

int Game::bestFitStrand(int c) const {
    // the unstarted strand whose final adaptation this species' pressures would reach soonest
    static const int MAIN[ST_COUNT] = {PC_SOCIAL, PC_ECOLOGY, PC_SOCIAL, PC_CONFLICT, PC_MUTATION};
    std::vector<int> r = evolutionRates(c);
    int best = -1;
    double bt = 1e9;
    for (int st = ST_TOOL; st < ST_COUNT; st++) {
        if (strandStarted(c, st)) continue;
        int cap = -1;
        for (size_t t = 0; t < g_traits.size(); t++) if (g_traits[t].strand == st && g_traits[t].capstone) cap = (int)t;
        int k = MAIN[st];
        int rate = r[k] - (k == PC_MUTATION && warHappened && turn <= PROLOGUE_TURNS + dur(40) ? 1 : 0);  // ignore fading background radiation
        if (rate <= 0 || cap < 0) continue;
        double turns = (double)std::max(0, traitCost(cap, k) - civs[c].evoPool[k]) / rate;
        if (turns < bt) { bt = turns; best = st; }
    }
    return best;
}

int Game::aiChooseTrait(int c) {
    // prefer the language trunk (it gates science), but grab other strands when this species' pressures favour them
    int best = -1;
    double bestS = 1e18;
    const PrimateDef* pd = primate(c);
    int aggr = pd ? pd->aggression : 5;
    for (size_t t = 0; t < g_traits.size(); t++) {
        if (!canEvolve(c, (int)t)) continue;
        int turns = evolveTurns(c, (int)t);
        if (turns < 0) continue;
        double s = turns + 1;
        const TraitDef& tr = g_traits[t];
        if (tr.strand == ST_TRUNK) s *= 0.55;
        if (tr.strand != ST_TRUNK && !strandStarted(c, tr.strand)) {
            // commit deliberately: first the species' natural leaning, later whatever its pressures support best
            bool ok = pd && tr.strand == pd->evoLean;
            if (!ok && turn >= dur(30)) {
                bool leanStalled = true;  // the natural leaning lacks the pressure it needs?
                if (pd && strandStarted(c, pd->evoLean)) leanStalled = false;
                if (pd && leanStalled)
                    for (size_t k = 0; k < g_traits.size(); k++)
                        if (g_traits[k].strand == pd->evoLean && g_traits[k].tier == 1) {
                            int lt = evolveTurns(c, (int)k);
                            leanStalled = lt < 0 || lt > 20;
                        }
                if (strandsStarted(c) >= 1 || leanStalled) ok = tr.strand == bestFitStrand(c);
            }
            if (!ok) continue;
        }
        if (tr.strand == ST_PREDATOR) s *= 1.3 - aggr * 0.05;
        if (pd && tr.strand == pd->evoLean) s *= 0.6;
        if (tr.capstone) s *= 0.8;
        s *= 0.9 + 0.2 * rng.unit();
        if (s < bestS) { bestS = s; best = (int)t; }
    }
    return best;
}

void Game::processEvolution(int c) {
    Civ& cv = civs[c];
    cv.evoRate = evolutionRates(c);
    for (int k = 0; k < PC_COUNT; k++) cv.evoPool[k] += cv.evoRate[k];
    cv.battles = 0;
    for (auto& tp : cv.tempPressures) tp.turns--;
    cv.tempPressures.erase(std::remove_if(cv.tempPressures.begin(), cv.tempPressures.end(), [](const TempPressure& t) { return t.turns <= 0; }),
                           cv.tempPressures.end());
    for (int guard = 0; guard < 4; guard++) {
        if (!cv.player && (cv.evoGoal < 0 || !canEvolve(c, cv.evoGoal))) cv.evoGoal = aiChooseTrait(c);
        if (cv.evoGoal >= 0 && !canEvolve(c, cv.evoGoal)) cv.evoGoal = -1;
        if (cv.evoGoal < 0 || !affordable(c, cv.evoGoal)) break;
        gainTrait(c, cv.evoGoal);
    }
}

// ============================================================ traditions
int Game::policyCost(int c) const {
    int n = civs[c].policiesAdopted;
    return researchCost(40 + 60 * n + 24 * n * n);
}
bool Game::canAdopt(int c, int p) const {
    return !civs[c].policies[p] && policyOpen(c, p) && civs[c].culture >= policyCost(c);
}
bool Game::policyOpen(int c, int p) const {
    const PolicyDef& d = g_policies[p];
    return hasTech(c, d.techId) && (d.prev < 0 || civs[c].policies[d.prev]);
}
void Game::adoptPolicy(int c, int p) {
    if (!canAdopt(c, p)) return;
    Civ& cv = civs[c];
    cv.culture -= policyCost(c);
    cv.policies[p] = 1;
    cv.policiesAdopted++;
    notify(c, "Tradition adopted: " + g_policies[p].name);
}

// ============================================================ tiles
bool Game::resourceVisible(int c, int x, int y) const {
    const Tile& t = at(x, y);
    if (t.res == R_NONE) return false;
    if (t.res == R_SCRAP && !warHappened) return false;
    return c < 0 ? true : hasTech(c, g_resources[t.res].revealTechId);
}

bool Game::resourceTapped(int x, int y) const {
    const Tile& t = at(x, y);
    if (t.res == R_NONE) return false;
    if (t.imp != IMP_NONE && t.imp == resourceImp(t.res)) return true;
    if (t.city >= 0 && t.city < (int)cities.size() && cities[t.city].alive && cities[t.city].x == x && cities[t.city].y == y) return true;
    return t.owner >= 0 && isMinor(t.owner);
}

int Game::neededImp(int c, int x, int y) const {
    return resourceVisible(c, x, y) && !resourceTapped(x, y) ? resourceImp(at(x, y).res) : (int)IMP_NONE;
}

Yields Game::tileYields(int c, int x, int y) const {
    Yields y0;
    const Tile& t = at(x, y);
    if (t.feature == F_WONDER && t.natural >= 0) {  // natural wonders yield the same whatever the land
        y0 = g_naturals[t.natural].y;
        if (t.fallout >= 2) y0 = Yields();
        if (c < 0 || !hasGold(c)) y0.gold = 0;
        return y0;
    }
    if (t.mountain) return y0;
    const TerrainDef& td = g_terrain[t.terrain];
    y0.food = td.food;
    y0.prod = td.prod;
    y0.gold = td.gold;
    if (t.veg == V_FOREST) { y0.food = 1; y0.prod = 1; }
    if (t.veg == V_JUNGLE) { y0.food = 2; y0.prod = 0; }
    if (t.hills) { y0.food = std::max(0, y0.food - 1); y0.prod += 2; }
    if (t.feature != F_NONE && t.feature != F_WONDER && t.feature != F_VOLCANO) {
        const FeatureDef& fd = g_features[t.feature];
        y0.food += fd.food; y0.prod = std::max(0, y0.prod + fd.prod); y0.gold += fd.gold;
    }
    if (hasRiver(x, y)) y0.gold += 1;  // river trade
    if (t.canal) { y0.gold += 1; y0.prod += 1; }  // tolls, and heavy goods moved by barge
    if (!isWater(x, y)) {  // volcanic ash
        Pt nb[6];
        int n = neighbors(x, y, nb);
        for (int k = 0; k < n; k++) if (at(nb[k].x, nb[k].y).feature == F_VOLCANO) { y0.food += 1; y0.prod += 1; break; }
    }
    const PrimateDef* pd = c >= 0 ? primate(c) : nullptr;
    if (pd && pd->snowMonkey && (t.terrain == T_TUNDRA || t.terrain == T_SNOW)) { y0.food++; y0.prod++; }
    if (resourceVisible(c, x, y) && (c < 0 || resourceTapped(x, y))) {  // a resource gives nothing until it is improved (c < 0: what the land could give)
        const ResourceDef& r = g_resources[t.res];
        y0.food += r.food; y0.prod += r.prod; y0.gold += r.gold;
    }
    if (t.imp != IMP_NONE) {
        const ImprovementDef& im = g_improvements[t.imp];
        y0.food += im.food; y0.prod += im.prod; y0.gold += im.gold;
        if (c >= 0 && t.imp == IMP_FARM && hasTech(c, ID.tChemistry)) y0.food++;
        if (t.imp == IMP_FARM && isCrop(t.res)) y0.food++;  // farmed wheat, rice and maize
        if (t.imp == IMP_FARM && t.feature == F_FLOODPLAIN) y0.food++;  // irrigated by the floods
        if (c >= 0 && (t.imp == IMP_MINE || t.imp == IMP_QUARRY) && hasTech(c, ID.tIndustrial)) y0.prod++;
    }
    if (t.ruin != RUIN_NONE && warHappened && c >= 0) {
        if (hasTech(c, ID.tSalvaging)) y0.prod += 1;
        if (hasTech(c, ID.tDeciphering)) y0.sci += 1;
        if (hasTech(c, ID.tComputing)) y0.sci += 2;
    }
    bool adapted = c >= FIRST_PRIMATE_CIV && civs[c].fx.falloutYields;
    if (adapted) {}
    else if (t.fallout >= 2) { y0 = Yields(); }
    else if (t.fallout == 1) { y0.food = std::max(0, y0.food - 1); y0.prod = std::max(0, y0.prod - 1); }
    if (c < 0 || !hasGold(c)) y0.gold = 0;
    return y0;
}

// ============================================================ cities
City* Game::cityAt(int x, int y) {
    for (auto& c : cities) if (c.alive && c.x == x && c.y == y) return &c;
    return nullptr;
}
const City* Game::cityAt(int x, int y) const {
    for (auto& c : cities) if (c.alive && c.x == x && c.y == y) return &c;
    return nullptr;
}

int Game::growthThreshold(int pop) const {
    return sc(12 + 6 * (pop - 1) + (int)std::pow((double)(pop - 1), 1.5));
}

int Game::ruinTilesInTerritory(const City& city) const {
    int n = 0;
    for (auto& p : ring(city.x, city.y, 3)) {
        const Tile& t = at(p.x, p.y);
        if (t.city == city.id && t.ruin != RUIN_NONE) n++;
    }
    return n;
}

void Game::computeCity(City& city) {
    int c = city.owner;
    const PrimateDef* pd = primate(c);
    Yields total;
    // centre tile
    Yields cy = tileYields(c, city.x, city.y);
    cy.food = std::max(cy.food, 2) + 1;
    if (hasTech(c, ID.tCooking)) cy.food += 1;
    if (freshWater(city.x, city.y)) cy.food += 1;  // a river, lake or oasis to drink from
    if (isMajor(c)) cy.food += civs[c].tribeFoodAll + (city.capital ? civs[c].tribeFoodCapital : 0);  // gifts from maritime tribes
    cy.prod = std::max(cy.prod, 1) + 1;
    if (hasGold(c)) cy.gold += 1;
    total += cy;
    // worked tiles: greedy by weighted score
    struct Cand { int i; Yields y; int s; };
    std::vector<Cand> cand;
    for (auto& p : ring(city.x, city.y, 3)) {
        if (p.x == city.x && p.y == city.y) continue;
        const Tile& t = at(p.x, p.y);
        if (t.city != city.id || (t.mountain && t.feature != F_WONDER)) continue;
        Yields y = tileYields(c, p.x, p.y);
        int s = y.food * 30 + y.prod * 22 + y.gold * 10 + y.sci * 18 + y.cult * 18;
        cand.push_back({idx(p.x, p.y), y, s});
    }
    std::sort(cand.begin(), cand.end(), [](const Cand& a, const Cand& b) { return a.s > b.s; });
    city.worked.clear();
    for (int k = 0; k < (int)cand.size() && k < city.pop; k++) {
        total += cand[k].y;
        city.worked.push_back(cand[k].i);
        if (tiles[cand[k].i].feature == F_WONDER) total.faith += 2;  // a natural wonder inspires awe
    }
    total += city.greatBonus;  // Great Primates who settled here
    // base yields from population
    total.sci += 1 + city.pop * 2 / 3;
    total.cult += 1;
    if (hasGold(c)) total.gold += city.pop / 3;
    total += cityTradeYields(city);  // caravans
    Yields pct;
    int ruins = -1;
    for (size_t b = 0; b < g_buildings.size(); b++) {
        if (!city.has[b]) continue;
        const BuildingDef& bd = g_buildings[b];
        total += bd.flat;
        pct += bd.pct;
        if (bd.special == BSpecial::RuinProd || bd.special == BSpecial::RuinScience) {
            if (ruins < 0) ruins = ruinTilesInTerritory(city);
            if (bd.special == BSpecial::RuinProd) total.prod += ruins;
            else total.sci += 2 * ruins;
        }
    }
    total.sci += policyPct(c, PolicyEffect::FlatSci);
    // religion: the beliefs of the faith this city follows, and its founders' rewards in their capital
    if (int r = city.religion; r >= 0 && r < (int)religions.size()) {
        if (hasBelief(r, BL_GROVES)) total.food += 2;
        static const int shrine = buildingIndex("Shrine"), temple = buildingIndex("Temple");
        if (hasBelief(r, BL_BUILDERS) && city.has[shrine]) total.prod += 2;
        if (hasBelief(r, BL_SONGS)) total.cult += 2;
        if (hasBelief(r, BL_SCRIBES) && city.has[temple]) total.sci += 2;
        if (hasBelief(r, BL_DEVOUT)) total.faith += 2;
        if (religions[r].holyCity == city.id) total.faith += 2;
    }
    if (c >= FIRST_PRIMATE_CIV && city.capital && civs[c].founded >= 0) {
        int f = civs[c].founded, n = religions[f].followers;
        if (hasBelief(f, BL_TITHES)) total.gold += n;
        if (hasBelief(f, BL_PILGRIMS)) total.faith += n;
        if (hasBelief(f, BL_WORLD_CHURCH)) total.cult += n;
        if (hasBelief(f, BL_NATURAL_PHIL)) total.sci += n;
    }
    // evolutionary traits
    if (c >= FIRST_PRIMATE_CIV) {
        const TraitFx& f = civs[c].fx;
        total.cult += f.flatCult;
        total.sci += f.flatSci;
        total.prod += f.flatProd;
        pct.food += f.food; pct.prod += f.prod; pct.sci += f.sci; pct.cult += f.cult;
    }
    total.cult += policyPct(c, PolicyEffect::FlatCult);
    if (pd) {
        pct.food += pd->foodPct; pct.prod += pd->prodPct; pct.sci += pd->sciPct;
        pct.cult += pd->cultPct; pct.gold += pd->goldPct;
    }
    pct.food += policyPct(c, PolicyEffect::Food);
    pct.prod += policyPct(c, PolicyEffect::Prod);
    pct.sci += policyPct(c, PolicyEffect::Sci) + diploSciPct(c);
    pct.cult += policyPct(c, PolicyEffect::Culture);
    pct.gold += policyPct(c, PolicyEffect::Gold);
    if (ownsWonderSpecial(c, BSpecial::GrowthBonus)) pct.food += 10;
    if (city.droughtTurns > 0) pct.food -= 33;
    if (council.formed && isMajor(c)) {  // the World Council
        if (resolutionActive(RS_ARCHIVES)) pct.sci += 10;
        if (council.chair == c) pct.cult += 10;  // the prestige of the chair
        if (sanctioned(c)) pct.gold -= 10;
        if (resolutionActive(RS_SECULAR)) total.faith = total.faith * 85 / 100;
    }
    int hb = civs[c].yieldBonusPct;
    pct.food += hb / 2; pct.prod += hb; pct.sci += hb;
    // the citizens' mood
    MoodParts mp = moodParts(city);
    city.happy = mp.happy();
    city.unhappy = mp.unhappy();
    int mood = isMajor(c) ? moodOf(city) : MOOD_CONTENT;
    if (mood == MOOD_CELEBRATING) { pct.food += 10; pct.gold += 10; }
    if (mood == MOOD_UNREST) { pct.prod -= 25; pct.sci -= 25; pct.cult -= 25; pct.gold -= 25; }
    if (city.rule == RULE_OCCUPIED) pct.prod -= 30;                                     // an occupied city works sullenly
    if (city.rule == RULE_ENSLAVED) { pct.prod += 20; pct.sci -= 25; pct.cult -= 25; }  // forced labour, and no thought for anything else
    {   // the Launch Site: a quarter more work on the Rebirth Project
        static const int launch = buildingIndex("Launch Site");
        if (city.has[launch] && city.buildKind == BK_BUILDING && city.buildId == ID.bRebirth) pct.prod += 25;
    }
    total.food = applyPct(total.food, pct.food);
    total.prod = applyPct(total.prod, pct.prod);
    // zeal: a devout people resists ideas that contradict the faith (see Religion.cpp)
    int zp = c >= FIRST_PRIMATE_CIV && c < (int)civs.size() ? civs[c].zealPenalty : 0;
    city.sciRaw = applyPct(total.sci, pct.sci);
    total.sci = applyPct(total.sci, pct.sci - zp);
    if (c >= FIRST_PRIMATE_CIV && !hasTrait(c, TR_NEOCORTEX)) total.sci = city.sciRaw = 0;  // no deliberate learning yet
    total.faith = std::max(0, total.faith);
    total.cult = applyPct(total.cult, pct.cult);
    total.gold = hasGold(c) ? applyPct(total.gold, pct.gold) : 0;
    if (city.buildKind == BK_PROJECT && isConversion(city.buildId) && city.buildId != PRJ_PROSPERITY) {  // a fifth of the work, turned to
        int q = std::max(0, total.prod) / 5;
        if (city.buildId == PRJ_SCHOLARSHIP && total.sci + q > 0 && (c < FIRST_PRIMATE_CIV || hasTrait(c, TR_NEOCORTEX))) { total.sci += q; city.sciRaw += q; }
        else if (city.buildId == PRJ_FESTIVITIES) total.cult += q;
        else if (city.buildId == PRJ_OFFERINGS) total.faith += q;
    }
    city.yields = total;
    city.foodSurplus = total.food - 2 * city.pop;
    if (city.happy <= city.unhappy && isMajor(c) && city.foodSurplus > 0) city.foodSurplus = 0;  // a new citizen needs happiness to spare
    if (isMinor(c) && city.pop >= 5 + era(c) && city.foodSurplus > 0) city.foodSurplus = 0;      // a tribe's home stays modest
}

int Game::cityStrength(const City& city) const {
    // x10 fixed point, like unitStrength
    int bestUnit = 0;
    for (int u : availableUnits(city.owner)) bestUnit = std::max(bestUnit, g_units[u].str);
    int def = 0;
    for (size_t b = 0; b < g_buildings.size(); b++)
        if (city.has[b]) def += isWall((int)b) && city.walls <= 0 ? g_buildings[b].defense / 2 : g_buildings[b].defense;  // breached walls guard less
    int s = 60 + city.pop * 8 + def * 10 + bestUnit * 4;
    return applyPct(s, policyPct(city.owner, PolicyEffect::CityDefense) + (human(city.owner) ? level().playerCombat : 0));
}

// A city strikes as hard as the best archers its people could field, with a little more for the height of
// its standing walls (as in Civilization VI, where a city fires with about its era's ranged strength).
int Game::cityStrikeStrength(const City& city) const {
    int best = 0;
    for (int u : availableUnits(city.owner))
        if (g_units[u].landMilitary() && g_units[u].cls == UnitClass::Ranged) best = std::max(best, g_units[u].rstr);
    if (best == 0) best = 6;
    int wall = 0;
    for (size_t b = 0; b < g_buildings.size(); b++)
        if (city.has[b] && isWall((int)b)) wall += g_buildings[b].defense;
    int s = best * 10 + (city.walls > 0 ? wall * 5 : 0);  // Palisade +2, Stone Walls +4, Bastion +7
    return applyPct(s, policyPct(city.owner, PolicyEffect::CityDefense) / 2);
}

int Game::cityMaxHP(const City& city) const {
    int hp = 200;
    for (size_t b = 0; b < g_buildings.size(); b++) if (city.has[b] && !isWall((int)b)) hp += g_buildings[b].hp;
    return hp;
}

// ------------------------------------------------------------ walls
// A walled city must have its walls broken before the city itself can be hurt: siege engines, warships and
// bombers break them; archers barely, foot and horse hardly at all - and they pay dearly for trying.
bool Game::isWall(int b) { return b >= 0 && b < (int)g_buildings.size() && g_buildings[b].defense >= 4 && !g_buildings[b].wonder; }

int Game::wallMax(const City& city) const {
    int w = 0;
    for (size_t b = 0; b < g_buildings.size(); b++) if (city.has[b] && isWall((int)b)) w += g_buildings[b].hp * 2;
    return w;
}

// Wall repair, balanced on Civilization VI's Repair Outer Defenses: it may begin only after 3 full turns without
// the city being hit, and mending walls from rubble costs three quarters of what the wall buildings cost to build.
// Unlike Civ VI the walls rise a little each turn, but masons can raise at most an eighth of them in a turn, so
// even a rich city needs 8 turns to rebuild fallen walls.
int Game::repairWait(const City& city) const {
    return std::max(0, city.lastHit + dur(3) + 1 - turn);
}

int Game::wallRebuildCost(const City& city) const {
    int cost = 0;
    for (size_t b = 0; b < g_buildings.size(); b++)
        if (city.has[b] && isWall((int)b)) cost += g_buildings[b].cost;
    return std::max(1, sc(cost * 3 / 4));
}

int Game::repairCap(const City& city) const {
    return std::max(1, wallMax(city) * 100 / (8 * std::max(1, speedPct)));  // an eighth a turn at normal speed
}

int Game::repairCost(const City& city) const {
    // production still needed to mend the walls fully: the lost share of the rebuild cost
    int wm = wallMax(city), missing = std::max(0, wm - city.walls);
    if (missing <= 0 || wm <= 0) return 0;
    return std::max(1, (int)(((long long)wallRebuildCost(city) * missing + wm - 1) / wm));
}

int Game::repairPerTurn(const City& city, int prod) const {
    int wm = wallMax(city), missing = std::max(0, wm - city.walls);
    if (missing <= 0) return 0;
    int full = wallRebuildCost(city);
    int pts = (int)((long long)std::max(0, prod) * wm / full);
    return std::clamp(pts, 1, std::min(missing, repairCap(city)));
}

std::string Game::buildName(int kind, int id) const {
    if (kind == BK_UNIT && id >= 0 && id < (int)g_units.size()) return g_units[id].name;
    if (kind == BK_BUILDING && id >= 0 && id < (int)g_buildings.size()) return g_buildings[id].name;
    if (kind == BK_PROJECT) return projectName(id);
    if (kind == BK_CANAL) return id >= 0 && id < (int)tiles.size() && tiles[id].hills ? "Canal Lock" : "Canal";
    return "";
}

const char* Game::projectDesc(int id) {
    if (id == PRJ_PROSPERITY)
        return "Put the city to work for the treasury: a fifth of its production becomes gold each turn - or, before Currency, food for the stores "
               "(once you have a Food Cache). It never finishes: choose something else when there is something worth building.";
    if (id == PRJ_SCHOLARSHIP) return "Put the city to work for learning: a fifth of its production becomes Science each turn. It never finishes.";
    if (id == PRJ_FESTIVITIES) return "Feasts, songs and stories: a fifth of the city's production becomes Culture each turn. It never finishes.";
    if (id == PRJ_OFFERINGS) return "Gifts for the shrines: a fifth of the city's production becomes Faith each turn. It never finishes.";
    return "Mend the city's broken walls. Each turn, the city's production goes straight into the walls (more production, faster repairs), "
           "so they grow stronger every turn until fully rebuilt. Walls are never mended on their own. The work cannot be started while "
           "the city is under attack, and pauses if the city is hit again, until it goes a few turns without being hit (3 at normal speed). Mending fallen walls costs three quarters of what they cost to build, and at most an eighth of the walls can be raised in a turn.";
}

double Game::wallDamageMult(const UnitDef& d) {
    if (d.cls == UnitClass::Siege) return 1.0;
    if (d.air()) return d.interceptor ? 0.4 : 1.0;
    if (d.naval() && d.ranged()) return 0.9;
    if (d.ranged()) return 0.3;
    return 0.15;  // melee, mounted, armour, melee ships
}

bool Game::canFoundAt(int c, int x, int y, std::string* why) const {
    auto fail = [&](const char* w) { if (why) *why = w; return false; };
    if (!inMap(x, y)) return fail("Off the map");
    const Tile& t = at(x, y);
    if (!canSettle(c)) return fail("Your people are still nomads: evolve Speech and discover Cultivation to settle down");
    if (isWater(x, y) || t.mountain) return fail("Cannot settle here");
    if (t.fallout > 0) return fail("The land is poisoned by fallout");
    if (t.site >= 0) return fail("Cannot settle on top of human structures");
    if (t.feature == F_WONDER) return fail("Cannot settle on a natural wonder");
    if (t.feature == F_OASIS) return fail("Cannot settle on the oasis itself: settle beside it");
    if (t.owner >= 0 && t.owner != c) return fail("Territory belongs to someone else");
    for (auto& ci : cities)
        if (ci.alive && dist(ci.x, ci.y, x, y) <= 3) return fail("Too close to another settlement");
    return true;
}

void Game::claimTile(City& city, int x, int y) {
    Tile& t = at(x, y);
    t.owner = (int8_t)city.owner;
    t.city = (int16_t)city.id;
    markResourcesDirty();
}

int Game::foundCity(int c, int x, int y) {
    Civ& cv = civs[c];
    City city;
    city.id = (int)cities.size();
    const PrimateDef* pd = primate(c);
    if (pd && cv.nameIdx < (int)pd->cityNames.size()) city.name = pd->cityNames[cv.nameIdx];
    else city.name = "New " + (pd ? pd->cityNames[cv.nameIdx % pd->cityNames.size()] : std::string("Camp"));
    cv.nameIdx++;
    city.owner = city.origOwner = c;
    city.x = x; city.y = y;
    city.has.assign(g_buildings.size(), 0);
    city.founded = turn;
    if (cv.capital < 0) {
        bool first = true;
        for (auto& ci : cities) if (ci.origOwner == c) first = false;
        city.capital = true;
        city.origCapital = first;
        city.has[ID.bPalace] = 1;
        cv.capital = city.id;
    }
    cities.push_back(city);
#ifdef REBIRTH_STRESS_REALLOC
    cities.shrink_to_fit();
#endif
    City& ref = cities.back();
    for (auto& p : ring(x, y, 1)) {
        Tile& t = at(p.x, p.y);
        if (t.owner < 0 || t.owner == c) claimTile(ref, p.x, p.y);
    }
    at(x, y).veg = at(x, y).veg == V_JUNGLE ? (uint8_t)V_NONE : at(x, y).veg;
    at(x, y).imp = IMP_NONE;
    ref.hp = cityMaxHP(ref);
    computeCity(ref);
    notify(c, ref.name + " has been founded.", x, y);
    return ref.id;
}

int Game::uniqueFor(int c, int base) const {
    int pr = civs[c].primate;
    for (size_t k = 0; k < g_units.size(); k++)
        if (g_units[k].primate == pr && pr >= 0 && g_units[k].replacesId == base) return (int)k;
    return base;
}

bool Game::unitBelongsTo(int c, int u) const {
    const UnitDef& d = g_units[u];
    if (d.primate == -2) return false;
    if (d.primate >= 0) return d.primate == civs[c].primate;
    return uniqueFor(c, u) == u;
}
static bool unitBelongs(const Game& g, int c, int u) { return g.unitBelongsTo(c, u); }

bool Game::unitObsolete(int c, int u) const {
    const UnitDef& d = g_units[u];
    if (d.civilian() || d.cls == UnitClass::Recon) return false;
    for (size_t v = 0; v < g_units.size(); v++) {
        const UnitDef& o = g_units[v];
        if ((int)v == u || o.cls != d.cls || o.interceptor != d.interceptor) continue;  // a bomber does not replace a fighter
        if (!unitBelongs(*this, c, (int)v) || !hasTech(c, o.techId) || !hasNeeds(c, o.needs)) continue;
        if (std::max(o.str, o.rstr) > std::max(d.str, d.rstr) && o.cost > d.cost) return true;
    }
    return false;
}

std::vector<int> Game::availableUnits(int c) const {
    std::vector<int> out;
    for (size_t u = 0; u < g_units.size(); u++) {
        if (!unitBelongs(*this, c, (int)u) || g_units[u].cls == UnitClass::Band) continue;
        if (!hasTech(c, g_units[u].techId) || !hasNeeds(c, g_units[u].needs)) continue;
        if (unitObsolete(c, (int)u)) continue;
        out.push_back((int)u);
    }
    return out;
}

std::vector<int> Game::availableBuildings(const City& city) const {
    std::vector<int> out;
    for (size_t b = 0; b < g_buildings.size(); b++)
        if (canBuild(city, BK_BUILDING, (int)b)) out.push_back((int)b);
    return out;
}

bool Game::canBuild(const City& city, int kind, int id) const {
    int c = city.owner;
    if (kind == BK_PROJECT) {
        if (isConversion(id)) return c >= FIRST_PRIMATE_CIV && !civs[c].minor && (projectTech(id) < 0 || hasTech(c, projectTech(id)));
        if (id != PRJ_REPAIR_WALLS || city.walls >= wallMax(city)) return false;  // nothing to mend
        bool started = city.buildKind == BK_PROJECT && city.buildId == id;  // work already begun only pauses under fire
        return started || repairWait(city) == 0;  // no masons on the walls while the city is under attack
    }
    if (kind == BK_UNIT) {
        if (id < 0 || id >= (int)g_units.size()) return false;
        if (!unitBelongs(*this, c, id) || !hasTech(c, g_units[id].techId) || g_units[id].cls == UnitClass::Band) return false;
        if (!hasNeeds(c, g_units[id].needs)) return false;
        if (g_units[id].cls == UnitClass::Settler && city.pop < 2) return false;
        if (g_units[id].cls == UnitClass::Nuke && resolutionActive(RS_NONPROLIF)) return false;  // the World Council's treaty
        if (g_units[id].naval() && !seaPort(city.x, city.y) && !(g_units[id].river && hasRiver(city.x, city.y))) return false;
        if (g_units[id].cls == UnitClass::Trader) {  // only as many caravans as trade routes allowed
            int busy = tradeUsed(c);
            for (auto& oc : cities)
                if (oc.alive && oc.owner == c && oc.id != city.id && oc.buildKind == BK_UNIT && oc.buildId >= 0 && g_units[oc.buildId].cls == UnitClass::Trader) busy++;
            if (busy >= tradeCapacity(c)) return false;
        }
        return true;
    }
    if (kind == BK_BUILDING) {
        if (id < 0 || id >= (int)g_buildings.size()) return false;
        const BuildingDef& b = g_buildings[id];
        if (b.special == BSpecial::Palace || city.has[id]) return false;
        if (b.special == BSpecial::Victory && !(settings.victories & VK_REBIRTH)) return false;  // that victory is off in this game
        if (!hasTech(c, b.techId)) return false;
        // the one below it in its line comes first (work already begun goes on, even if that is lost meanwhile)
        if (b.prev >= 0 && !city.has[b.prev] && !(city.buildKind == BK_BUILDING && city.buildId == id)) return false;
        if (b.wonder && wonderCity[id] >= 0) return false;
        if (!hasNeeds(c, b.needs)) return false;
        if (b.site == 1 && !seaPort(city.x, city.y)) return false;
        if (b.site == 2 && !seaPort(city.x, city.y) && !freshWater(city.x, city.y)) return false;
        return true;
    }
    if (kind == BK_CANAL) return canCanal(city, id);
    return false;
}

bool Game::canQueue(const City& city, int kind, int id) const {
    if (kind == BK_CANAL) return canCanal(city, id, true);
    if (canBuild(city, kind, id)) return true;
    if (kind != BK_BUILDING || id < 0 || id >= (int)g_buildings.size() || city.buildKind == BK_NONE) return false;
    City then = city;
    auto stands = [&](int k, int b) { if (k == BK_BUILDING && b >= 0 && b < (int)then.has.size() && b != id) then.has[b] = 1; };
    stands(city.buildKind, city.buildId);
    for (size_t q = 0; q + 1 < city.queue.size(); q += 2) stands(city.queue[q], city.queue[q + 1]);
    return canBuild(then, kind, id);
}

int Game::buildCost(int c, int kind, int id) const {
    if (kind == BK_UNIT) {
        const UnitDef& d = g_units[id];
        int pct = 0;
        if (d.military()) {
            const PrimateDef* pd = primate(c);
            if (pd) pct += pd->militaryCostPct;
            pct -= policyPct(c, PolicyEffect::UnitCost);
            if (c >= FIRST_PRIMATE_CIV) pct -= civs[c].fx.milCost;
        }
        if (d.cls == UnitClass::Settler) pct -= policyPct(c, PolicyEffect::SettlerCost);
        return std::max(5, sc(applyPct(d.cost, pct)));
    }
    if (kind == BK_CANAL) return canalCost(id);
    if (kind == BK_PROJECT) return sc(40);  // the general figure; a city's own repair costs repairCost(city)
    if (kind == BK_BUILDING)
        return g_buildings[id].special == BSpecial::Victory ? researchCost(g_buildings[id].cost) : sc(g_buildings[id].cost);
    return 0;
}

int Game::buyCost(const City& city) const {
    if (city.buildKind == BK_NONE) return 0;
    if (city.buildKind == BK_BUILDING && g_buildings[city.buildId].wonder) return 0;
    if (city.buildKind == BK_PROJECT) return 0;  // walls are mended by the city's own hands
    int remaining = std::max(0, cityBuildCost(city, city.buildKind, city.buildId) - city.prod);
    if (remaining == 0) return 0;
    return remaining * 3 + (city.buildKind == BK_BUILDING ? 30 : 15);
}

bool Game::buy(City& city) {
    int cost = buyCost(city);
    Civ& cv = civs[city.owner];
    if (cost <= 0 || !hasGold(city.owner) || cv.gold < cost) return false;
    cv.gold -= cost;
    city.prod = cityBuildCost(city, city.buildKind, city.buildId);
    return true;
}

void Game::setProduction(City& city, int kind, int id) {
    if (kind != BK_NONE && !canBuild(city, kind, id)) return;
    city.buildKind = kind;
    city.buildId = id;
}

bool Game::startNextInQueue(City& city) {
    while (city.queue.size() >= 2) {
        int kind = city.queue[0], id = city.queue[1];
        city.queue.erase(city.queue.begin(), city.queue.begin() + 2);
        if (canBuild(city, kind, id)) {
            city.buildKind = kind;
            city.buildId = id;
            return true;
        }
    }
    city.queue.clear();
    return false;
}

void Game::enqueue(City& city, int kind, int id) {
    if (city.buildKind == BK_NONE) { setProduction(city, kind, id); return; }
    if (city.queue.size() >= 16) return;  // eight items waiting is plenty
    city.queue.push_back(kind);
    city.queue.push_back(id);
}

int Game::turnsToBuild(const City& city) const {
    if (city.buildKind == BK_NONE) return 0;
    int p = std::max(1, city.yields.prod);
    if (city.buildKind == BK_PROJECT && isConversion(city.buildId)) return 0;  // never done
    if (city.buildKind == BK_PROJECT) {  // one turn's work at a time
        int missing = std::max(0, wallMax(city) - city.walls), per = std::max(1, repairPerTurn(city, p));
        return std::max(1, repairWait(city) + (missing + per - 1) / per);
    }
    int left = cityBuildCost(city, city.buildKind, city.buildId) - city.prod;
    return std::max(1, (left + p - 1) / p);
}

int Game::turnsToGrow(const City& city) const {
    if (city.foodSurplus <= 0) return -1;
    int left = growthThreshold(city.pop) - city.food;
    return std::max(1, (left + city.foodSurplus - 1) / city.foodSurplus);
}

void Game::captureCity(City& city, int newOwner) {
    int old = city.owner;
    markResourcesDirty();
    allyResTurn = -1;
    if (isMinor(old) && isMajor(newOwner))  // swallowing a tribe alarms the others
        for (int t = FIRST_PRIMATE_CIV; t < (int)civs.size(); t++)
            if (t != old && isMinor(t) && civs[t].alive && civs[t].met[newOwner]) addInfluence(newOwner, t, -30);
    // units of the old owner in the city are lost
    for (auto& u : units)
        if (u.alive && u.x == city.x && u.y == city.y && u.owner != newOwner) killUnit(u);
    if (city.pop <= 1 && !city.origCapital) {
        notify(old, city.name + " has been razed to the ground!", city.x, city.y);
        notify(newOwner, "You razed " + city.name + ".", city.x, city.y);
        histEvent(HK_RAZE, newOwner, old, city.x, city.y, "The " + civs[newOwner].name + " razed " + city.name + ".");
        statRazes++;
        if (isMajor(old) && isMajor(newOwner) && city.origOwner != newOwner) addConduct(newOwner, 8);
        civs[newOwner].citiesCaptured++;
        if (old >= 0) civs[old].citiesLost++;
        city.alive = false;
        for (auto& t : tiles) if (t.city == city.id) { t.city = -1; t.owner = -1; }
        for (size_t b = 0; b < g_buildings.size(); b++) if (wonderCity[b] == city.id) wonderCity[b] = -2;  // lost forever
    } else {
        statCaptures++;
        histEvent(HK_CAPTURE, newOwner, old, city.x, city.y, "The " + civs[newOwner].name + " took " + city.name + " from the " + civs[old].name + ".");
        civs[newOwner].citiesCaptured++;
        if (old >= 0) civs[old].citiesLost++;
        if (old >= FIRST_PRIMATE_CIV && newOwner >= FIRST_PRIMATE_CIV) civs[old].grievance[newOwner] += 20;
        int prePop = city.pop;
        city.owner = newOwner;
        city.pop = std::max(1, city.pop - (city.pop + 2) / 3);
        city.food = 0;
        city.prod = 0;
        city.buildKind = BK_NONE;
        city.buildId = -1;
        city.queue.clear();
        city.has[ID.bPalace] = 0;
        city.capital = false;
        city.hp = cityMaxHP(city) / 4;
        city.walls = 0;  // in ruins: the new owner must rebuild them
        for (auto& t : tiles) if (t.city == city.id) t.owner = (int8_t)newOwner;
        notify(old, city.name + " has been captured by the " + civs[newOwner].name + "!", city.x, city.y);
        if (civs[newOwner].capital < 0) {
            city.capital = true;
            city.has[ID.bPalace] = 1;
            civs[newOwner].capital = city.id;
        }
        // the fate of its people (Conquest.cpp)
        city.conqueredFrom = old;
        city.capturedPop = prePop;
        city.rule = RULE_FREE;
        city.ruleUntil = 0;
        city.fate = FATE_ASK;
        city.fateOpen = false;
        if (city.origOwner == newOwner) {  // taken back by the people who founded it
            city.pop = std::max(1, prePop - prePop / 6);
            if (isMajor(old)) addConduct(newOwner, -8);
            city.fate = FATE_OCCUPY;
            notify(newOwner, "You took back " + city.name + ". Its people welcome you home.", city.x, city.y);
        } else if (isMajor(newOwner)) {
            chooseCityFate(city, FATE_OCCUPY);  // the default
            if (human(newOwner)) {
                notify(newOwner, "You captured " + city.name + "!", city.x, city.y);
                city.fateOpen = true;
                Popup p;
                p.kind = POP_CAPTURE;
                p.city = city.id;
                p.x = city.x; p.y = city.y;
                p.title = city.name + " Has Fallen";
                p.body = "Your army holds " + city.name + " (size " + std::to_string(prePop) + " before the fighting). What will become of its people?\n"
                         "Occupy: rule them as they are - they resent it for a while and work less.\n"
                         "Enslave: keep most of them and work them hard - but they will hate you and may rise up.\n"
                         "Genocide: kill most of them - no one is left to resist, and no one will ever forget." +
                         std::string(canLiberate(city) ? "\nLiberate: give the city back to the people who founded it." : "");
                deliverPopup(newOwner, p);
            } else {
                int f = aiCityFate(city);
                if (f != FATE_OCCUPY) { city.fateOpen = true; chooseCityFate(city, f); }
                notify(newOwner, "You captured " + city.name + "!", city.x, city.y);
            }
        } else notify(newOwner, "You captured " + city.name + "!", city.x, city.y);
    }
    if (civs[old].capital == city.id) {
        civs[old].capital = -1;
        for (auto& ci : cities)
            if (ci.alive && ci.owner == old) {
                ci.capital = true;
                ci.has[ID.bPalace] = 1;
                civs[old].capital = ci.id;
                notify(old, "The Nest Hall has moved to " + ci.name + ".", ci.x, ci.y);
                break;
            }
    }
}

// ============================================================ units
int Game::spawnUnit(int c, int type, int x, int y) {
    Unit u;
    u.id = (int)units.size();
    u.type = type;
    u.owner = c;
    u.x = x; u.y = y;
    units.push_back(u);
#ifdef REBIRTH_STRESS_REALLOC
    units.shrink_to_fit();
#endif
    Unit& r = units.back();
    r.moves = maxMoves(r);
    return r.id;
}

void Game::killUnit(Unit& u) {
    u.alive = false;
    u.order = ORD_NONE;
    if (g_units[u.type].naval())  // everyone aboard goes down with the ship
        for (auto& o : units)
            if (o.alive && o.carrier == u.id) { o.alive = false; o.order = ORD_NONE; }
    u.carrier = -1;
}

Unit* Game::militaryAt(int x, int y) {
    // a tile can hold a land unit and a ship: at sea the ship defends, on land (a harbour city) the land unit
    Unit* any = nullptr;
    bool water = isWater(x, y);
    for (auto& u : units) {
        if (!u.alive || u.x != x || u.y != y || !g_units[u.type].military() || g_units[u.type].air()) continue;  // aircraft never defend
        if (g_units[u.type].naval() == water) return &u;
        if (!any) any = &u;
    }
    return any;
}

bool Game::isCoastal(int x, int y) const {
    Pt nb[6];
    int n = neighbors(x, y, nb);
    for (int k = 0; k < n; k++) if (isWater(nb[k].x, nb[k].y)) return true;
    return false;
}
Unit* Game::civilianAt(int x, int y) {
    for (auto& u : units) if (u.alive && u.x == x && u.y == y && g_units[u.type].civilian()) return &u;
    return nullptr;
}
std::vector<Unit*> Game::unitsAt(int x, int y) {
    std::vector<Unit*> v;
    for (auto& u : units) if (u.alive && u.x == x && u.y == y) v.push_back(&u);
    return v;
}

int Game::maxMoves(const Unit& u) const {
    if (inMap(u.x, u.y) && isWater(u.x, u.y) && !g_units[u.type].naval()) return (hasTech(u.owner, ID.tNavigation) ? 3 : 2) * MP;
    int m = g_units[u.type].moves;
    const PrimateDef* pd = primate(u.owner);
    if (g_units[u.type].air()) return MP;  // one mission a turn
    if (pd && g_units[u.type].military()) m += pd->extraMoves;
    if (hasPromo(u, PR_SWIFT)) m++;
    return m * MP;
}

bool Game::canEmbark(int c, int x, int y) const {
    if (c < FIRST_PRIMATE_CIV) return false;
    if (at(x, y).terrain == T_COAST) return hasTech(c, ID.tRafts);
    return hasTech(c, ID.tNavigation);
}

int Game::moveCost(const Unit& u, int fx, int fy, int tx, int ty) const {
    const Tile& t = at(tx, ty);
    const UnitDef& ud = g_units[u.type];
    if (ud.air()) return -1;  // aircraft fly missions and rebase; they do not walk
    if (ud.naval()) {  // ships: water, into one of our own ports, or along a river
        if (!isWater(tx, ty)) {
            const City* ci = cityAt(tx, ty);
            if (ci && ci->owner != u.owner) return -1;
        }
        if (!waterStep(fx, fy, tx, ty, ud.ocean, ud.river)) return -1;
        // whoever holds a canal decides whose warships use it in peacetime (one already inside can always go on)
        if (t.canal && !at(fx, fy).canal && t.owner >= FIRST_PRIMATE_CIV && !civs[t.owner].minor && t.owner != u.owner && u.owner >= FIRST_PRIMATE_CIV &&
            ud.military() && !civs[u.owner].war[t.owner] && !bordersOpenTo(t.owner, u.owner))
            return -1;
        if (!isWater(fx, fy) && downstream(fx, fy, tx, ty)) return MP * 2 / 3;  // riding the current
        return MP;
    }
    if (t.mountain) return -1;
    if (!warHappened && t.site >= 0) return -1;  // living human settlements are off limits
    // closed borders: at peace, military units stay out of other civilisations' lands
    if (t.owner >= FIRST_PRIMATE_CIV && !civs[t.owner].minor && t.owner != u.owner && u.owner >= FIRST_PRIMATE_CIV && ud.military() && ud.cls != UnitClass::Recon &&
        !civs[u.owner].war[t.owner] && !bordersOpenTo(t.owner, u.owner) && at(fx, fy).owner != t.owner)
        return -1;
    bool toWater = isWater(tx, ty), fromWater = isWater(fx, fy);
    if (toWater && ud.cls != UnitClass::Nuke && transportAt(u.owner, tx, ty, u.id)) return MP;  // going aboard one of our ships
    if (toWater && !canEmbark(u.owner, tx, ty)) return -1;
    if (toWater != fromWater) return 99;  // embark/disembark uses all movement
    if (toWater) return MP;
    int cost = 1;
    if (t.hills) cost++;
    if (t.veg != V_NONE) {
        const PrimateDef* pd = primate(u.owner);
        if (!(pd && pd->forestWalker)) cost++;
    }
    if (t.feature == F_MARSH) cost++;
    cost *= MP;
    if ((hasRiver(tx, ty) && !riverLink(fx, fy, tx, ty)) || (t.canal && !at(fx, fy).canal)) cost += MP / 2;  // fording the river (a road over it is a bridge)
    // a road joining both tiles speeds the way: a worn track halves rough going, real roads ignore the terrain
    int road = std::min(roadLevelAt(fx, fy), roadLevelAt(tx, ty));
    if (road == ROAD_TRACK) cost = std::max(g_roads[ROAD_TRACK].cost, cost * 2 / 3);
    else if (road > ROAD_TRACK) cost = std::min(cost, g_roads[road].cost);
    return cost;
}

Game::OccScope::OccScope(const Game& gm) : g(gm) {
    if (g.occDepth++ > 0) return;  // already built by an outer search
    g.occHead.assign(g.W * g.H, -1);
    g.occNext.assign(g.units.size(), -1);
    for (int i = (int)g.units.size() - 1; i >= 0; i--) {
        const Unit& o = g.units[i];
        if (!o.alive || !g.inMap(o.x, o.y)) continue;
        int t = g.idx(o.x, o.y);
        g.occNext[i] = g.occHead[t];
        g.occHead[t] = i;
    }
}

bool Game::canEnter(const Unit& u, int x, int y) const {
    if (const City* c = cityAt(x, y)) {
        if (c->owner != u.owner) return false;
    }
    // aircraft: only at one of their own cities with room, and they never get in anyone else's way
    if (g_units[u.type].air()) {
        const City* c = cityAt(x, y);
        return c && c->owner == u.owner && airUnitsAt(x, y, u.owner, u.id) < AIR_CAP;
    }
    // one civilian, one land military unit and one ship may share a tile; units aboard a ship don't count;
    // Great Primates go where they like among their own people
    auto layer = [](const UnitDef& d) { return d.cls == UnitClass::Great ? 3 : d.support() ? 4 : d.civilian() ? 0 : d.naval() ? 2 : 1; };
    int mine = layer(g_units[u.type]);
    bool boarding = !g_units[u.type].naval() && isWater(x, y) && transportAt(u.owner, x, y, u.id);
    bool ok = true;
    forUnitsAt(x, y, [&](const Unit& o) {
        if (!ok || o.id == u.id) return;
        if (g_units[o.type].air()) return;
        if (o.owner == u.owner && (o.carrier >= 0 || boarding)) return;
        if (o.owner != u.owner || (layer(g_units[o.type]) == mine && mine != 3)) ok = false;
    });
    return ok;
}

std::vector<Pt> Game::findPath(const Unit& u, int tx, int ty, bool ignoreUnits) const {
    std::vector<Pt> path;
    if (!inMap(tx, ty) || (tx == u.x && ty == u.y)) return path;
    OccScope occ(*this);
    int N = W * H;
    std::vector<int> g(N, 1 << 29), from(N, -1);
    std::vector<uint8_t> closed(N, 0);
    typedef std::pair<int, int> QE;
    std::priority_queue<QE, std::vector<QE>, std::greater<QE>> pq;
    int s = idx(u.x, u.y), goal = idx(tx, ty);
    int mm = std::max(1, g_units[u.type].moves) * MP;
    g[s] = 0;
    pq.push({dist(u.x, u.y, tx, ty) * (MP / 2), s});
    int expanded = 0;
    while (!pq.empty()) {
        int cur = pq.top().second;
        pq.pop();
        if (closed[cur]) continue;
        closed[cur] = 1;
        if (cur == goal) break;
        if (++expanded > 9000) break;
        int cx = cur % W, cy = cur / W;
        Pt nb[6];
        int n = neighbors(cx, cy, nb);
        for (int k = 0; k < n; k++) {
            int ni = idx(nb[k].x, nb[k].y);
            if (closed[ni]) continue;
            int mc = moveCost(u, cx, cy, nb[k].x, nb[k].y);
            if (mc < 0) continue;
            if (mc > mm) mc = mm;
            if (!ignoreUnits && !canEnter(u, nb[k].x, nb[k].y)) {
                // allow walking through own friendly units except final tile
                bool friendlyOnly = true;
                forUnitsAt(nb[k].x, nb[k].y, [&](const Unit& o) { if (o.owner != u.owner) friendlyOnly = false; });
                const City* cc = cityAt(nb[k].x, nb[k].y);
                if (cc && cc->owner != u.owner) friendlyOnly = false;
                if (!friendlyOnly || ni == goal) continue;
                mc += 1;  // slight penalty
            }
            int ng = g[cur] + mc;
            if (ng < g[ni]) {
                g[ni] = ng;
                from[ni] = cur;
                pq.push({ng + dist(nb[k].x, nb[k].y, tx, ty) * (MP / 2), ni});  // a road-aware guess of the cost still to go
            }
        }
    }
    if (from[goal] < 0) return path;
    for (int cur = goal; cur != s; cur = from[cur]) path.push_back({cur % W, cur / W});
    std::reverse(path.begin(), path.end());
    return path;
}

void revealAround(Game& g, int c, int x, int y, int r);

bool Game::stepUnit(Unit& u, int nx, int ny) {
    if (u.moves <= 0 || dist(u.x, u.y, nx, ny) != 1) return false;
    int mc = moveCost(u, u.x, u.y, nx, ny);
    if (mc < 0) return false;
    // capture lone enemy civilians (and spotters)
    if (g_units[u.type].military() && !militaryAt(nx, ny) && !cityAt(nx, ny)) {
        for (Unit* sp : unitsAt(nx, ny)) {
            if (!g_units[sp->type].support() || sp->owner == u.owner || !atWar(u.owner, sp->owner)) continue;
            if (u.owner == CIV_FERAL) {
                notify(sp->owner, "Your " + g_units[sp->type].name + " was destroyed!", nx, ny);
                killUnit(*sp);
                continue;
            }
            notify(sp->owner, "Your " + g_units[sp->type].name + " was captured!", nx, ny);
            sp->owner = u.owner;
            sp->order = ORD_NONE;
            sp->moves = 0;
            notify(u.owner, "You captured an enemy " + g_units[sp->type].name + ".", nx, ny);
        }
    }
    if (g_units[u.type].military()) {
        Unit* civ = civilianAt(nx, ny);
        if (civ && g_units[civ->type].support()) civ = nullptr;
        for (Unit* o : unitsAt(nx, ny)) if (!civ && g_units[o->type].civilian() && !g_units[o->type].support()) civ = o;
        if (civ && civ->owner != u.owner && atWar(u.owner, civ->owner) && !militaryAt(nx, ny) && !cityAt(nx, ny)) {
            if (g_units[civ->type].cls == UnitClass::Band) {
                hurtBand(*civ, civ->band >= 6 ? 2 : 1, "attacked by " + (u.owner == CIV_FERAL ? std::string("predators") : "the " + civs[u.owner].name));
                if (civ->alive) return false;  // the survivors stand their ground
            } else if (u.owner != CIV_FERAL && g_units[civ->type].cls == UnitClass::Worker) {
                notify(civ->owner, "Your " + g_units[civ->type].name + " was captured!", nx, ny);
                civ->owner = u.owner;
                civ->type = uniqueFor(u.owner, ID.uGatherer);
                civ->order = ORD_NONE;
                civ->moves = 0;
                notify(u.owner, "You captured an enemy Gatherer.", nx, ny);
            } else {
                notify(civ->owner, "Your " + g_units[civ->type].name + " was killed!", nx, ny);
                killUnit(*civ);
            }
        }
    }
    if (!canEnter(u, nx, ny)) return false;
    bool wasWater = isWater(u.x, u.y);
    if (!g_units[u.type].naval()) {  // board, change ships or step ashore
        const Unit* ship = isWater(nx, ny) ? transportAt(u.owner, nx, ny, u.id) : nullptr;
        int before = u.carrier;
        u.carrier = ship ? ship->id : -1;
        if (ship && before < 0) {
            civs[u.owner].unitsFerried += u.owner >= FIRST_PRIMATE_CIV ? 1 : 0;
            noteLongitude(u, nx);
            u.x = nx; u.y = ny;
            u.moves = 0;
            u.order = ORD_SLEEP;
            u.acted = true;
            u.fortTurns = 0;
            if (u.owner >= FIRST_PRIMATE_CIV) revealAround(*this, u.owner, nx, ny, sightRange(u));
            return true;
        }
    }
    if (g_units[u.type].naval() && u.owner >= FIRST_PRIMATE_CIV && hasRiver(nx, ny) && riverLink(u.x, u.y, nx, ny)) civs[u.owner].riverSailed++;
    noteLongitude(u, nx);
    u.x = nx; u.y = ny;
    if (g_units[u.type].naval())  // the cargo sails with the ship
        for (auto& o : units)
            if (o.alive && o.carrier == u.id) { o.x = nx; o.y = ny; }
    if (mc >= 99) u.moves = 0;
    else u.moves = std::max(0, u.moves - mc);
    if (wasWater != isWater(nx, ny) && !g_units[u.type].naval()) u.moves = 0;  // embarking/landing
    u.acted = true;
    if (u.order == ORD_FORTIFY || u.order == ORD_SLEEP) u.order = ORD_NONE;
    u.fortTurns = 0;
    if (u.owner >= FIRST_PRIMATE_CIV) {
        bool band = g_units[u.type].cls == UnitClass::Band;
        int before = 0;
        auto view = ring(nx, ny, sightRange(u));
        if (band) for (auto& p : view) before += civs[u.owner].explored[idx(p.x, p.y)];
        revealAround(*this, u.owner, nx, ny, sightRange(u));
        if (band) u.bandFood += ((int)view.size() - before) / 2;  // wanderers' luck: new land is unpicked land, and a band that explores eats well
    }
    return true;
}

void Game::continueGoto(Unit& u) {
    if (u.order != ORD_GOTO) return;
    int guard = 0;
    while (u.moves > 0 && guard++ < 40) {
        if (u.x == u.gx && u.y == u.gy) { u.order = ORD_NONE; return; }
        std::vector<Pt> p = findPath(u, u.gx, u.gy);
        if (p.empty()) { u.order = ORD_NONE; return; }
        // stop before stepping next to danger? keep simple
        if (!stepUnit(u, p[0].x, p[0].y)) return;  // blocked: try again next turn
    }
    if (u.x == u.gx && u.y == u.gy) u.order = ORD_NONE;
}

bool Game::isEnemyTarget(int c, int tx, int ty) const {
    if (const City* ci = cityAt(tx, ty)) if (atWar(c, ci->owner)) return true;
    for (auto& o : units)
        if (o.alive && o.x == tx && o.y == ty && atWar(c, o.owner)) return true;
    return false;
}

bool Game::canAttack(const Unit& u, int tx, int ty) const {
    const UnitDef& d = g_units[u.type];
    if (!d.military() || u.attacked || u.moves <= 0 || u.carrier >= 0) return false;
    if (!isEnemyTarget(u.owner, tx, ty)) return false;
    int dd = dist(u.x, u.y, tx, ty);
    if (!d.naval() && !d.air() && isWater(u.x, u.y)) return false;  // troops at sea can only be shot at
    if (d.ranged()) return dd <= attackRange(u, u.x, u.y, tx, ty) && dd >= 1;
    if (dd != 1) return false;
    if (d.naval()) return waterStep(u.x, u.y, tx, ty, true, d.river);  // rams boats at sea or on the river, or storms a port
    if (isWater(u.x, u.y) || isWater(tx, ty)) return false;
    return moveCost(u, u.x, u.y, tx, ty) >= 0 || cityAt(tx, ty) != nullptr;
}

bool Game::orderMoveOrAttack(Unit& u, int tx, int ty) {
    if (!inMap(tx, ty) || (tx == u.x && ty == u.y)) return false;
    const UnitDef& d = g_units[u.type];
    if (d.air()) {  // aircraft: strike a target in range, or rebase to one of our cities
        if (isEnemyTarget(u.owner, tx, ty)) {
            if (!canAttack(u, tx, ty)) return false;
            attack(u, tx, ty);
            return true;
        }
        return rebase(u, tx, ty);
    }
    if (isEnemyTarget(u.owner, tx, ty)) {
        if (!d.military()) return false;
        if (canAttack(u, tx, ty)) { attack(u, tx, ty); return true; }
        if (d.ranged()) return false;
        // walk next to the target, then attack if any movement remains
        std::vector<Pt> p = findPath(u, tx, ty, true);
        if (p.size() < 2) return false;
        Pt stand = p[p.size() - 2];
        u.order = ORD_GOTO; u.gx = stand.x; u.gy = stand.y;
        continueGoto(u);
        if (u.x == stand.x && u.y == stand.y && canAttack(u, tx, ty)) attack(u, tx, ty);
        return true;
    }
    u.order = ORD_GOTO; u.gx = tx; u.gy = ty;
    continueGoto(u);
    return true;
}

int Game::unitStrength(const Unit& u, bool attacking, bool rangedAtk, int x, int y) const {
    const UnitDef& d = g_units[u.type];
    int base = rangedAtk ? d.rstr : d.str;
    if (base <= 0) base = 1;
    bool water = isWater(x, y);
    if (water && !attacking && u.owner >= FIRST_PRIMATE_CIV && !d.naval())  // embarked: soldiers on rafts are helpless against real ships
        return std::max(1, (int)(std::min(base, EMBARKED_STR + era(u.owner)) * 10.0 * (50.0 + u.hp / 2.0) / 100.0));
    int pct = 0;
    if (const PrimateDef* pd = primate(u.owner)) pct += pd->combatPct;
    if (u.owner >= FIRST_PRIMATE_CIV) {
        pct += policyPct(u.owner, PolicyEffect::Combat);
        if (human(u.owner)) pct += level().playerCombat;
        pct += civs[u.owner].fx.combat;
        if (ownsWonderSpecial(u.owner, BSpecial::CombatBonus)) pct += 10;
        if (founderHas(u.owner, BL_HOLY_WARRIORS) && nearFaithful(u.owner, x, y)) pct += 10;
        if (u.rallyUntil >= turn) pct += 20;  // rallied by a Great Warleader
    }
    pct += promoStrengthPct(u, attacking, x, y);
    if (!attacking && !water) {
        const Tile& t = at(x, y);
        if (t.hills) pct += 25;
        if (t.veg != V_NONE) pct += 25;
        if (u.order == ORD_FORTIFY && u.fortTurns >= 1) pct += 25;
    }
    double s = base * 10.0 * (100 + pct) / 100.0;
    s *= (50.0 + u.hp / 2.0) / 100.0;
    return std::max(1, (int)s);
}

int Game::combatDamage(double a, double d) {
    if (d < 1) d = 1;
    double r = a / d;
    double dmg = 30.0 * std::pow(r, 1.25) * (0.8 + 0.4 * rng.unit());
    return std::clamp((int)dmg, 1, 100);
}

CombatResult Game::attack(Unit& u, int tx, int ty) {
    CombatFx fx;
    fx.attacker = u.id;
    fx.atkType = u.type;
    fx.atkOwner = u.owner;
    fx.ax = u.x; fx.ay = u.y; fx.tx = tx; fx.ty = ty;
    fx.ranged = g_units[u.type].ranged();
    fx.city = cityAt(tx, ty) != nullptr;
    CombatResult res = attackImpl(u, tx, ty);  // may reallocate units: do not touch u afterwards
    if (res.happened) {
        fx.seq = ++combatSeq;
        fx.dmgDef = res.dmgToDef;
        fx.dmgAtt = res.dmgToAtt;
        fx.defDied = res.defenderDied || res.cityCaptured;
        fx.attDied = res.attackerDied;
        if (combatFx.size() >= 64) combatFx.erase(combatFx.begin());
        combatFx.push_back(fx);
    }
    return res;
}

CombatResult Game::attackImpl(Unit& u, int tx, int ty) {
    CombatResult res;
    if (!canAttack(u, tx, ty)) return res;
    const UnitDef& d = g_units[u.type];
    bool ranged = d.ranged();
    if (d.air() && airIntercept(u, tx, ty, res)) return res;  // shot down on the way
    res.happened = true;
    civs[u.owner].battles++;
    if (const City* tc = cityAt(tx, ty)) civs[tc->owner].battles++;
    for (auto& o : units) if (o.alive && o.x == tx && o.y == ty && o.owner != u.owner) { civs[o.owner].battles++; break; }
    // messages are worded for whoever reads them ("Your" to the owner, the species' name to everyone else)
    auto unitFor = [&](int owner, int type, int viewer, bool cap) {
        return (owner == viewer ? std::string(cap ? "Your " : "your ") : owner == CIV_FERAL ? std::string(cap ? "Wild " : "wild ") : civs[owner].adjective + " ") +
               g_units[type].name;
    };
    int uType = u.type;
    City* city = cityAt(tx, ty);
    if (city && atWar(u.owner, city->owner)) {
        meet(u.owner, city->owner);
        noteClash(u.owner, city->owner);
        double A = unitStrength(u, true, ranged, u.x, u.y);
        A *= d.cls == UnitClass::Siege ? 3.0 : d.air() ? (d.interceptor ? 1.0 : 2.4) : 1.5;  // cities are built to be besieged
        A *= cityAttackMult(u);
        double D = cityStrength(*city);
        city->lastHit = turn;
        bool walled = city->walls > 0;
        res.dmgToDef = walled ? std::max(1, (int)(combatDamage(A, D) * wallDamageMult(d))) : combatDamage(A, D);
        if (walled) {
            city->walls = std::max(0, city->walls - res.dmgToDef);
            res.hitWalls = true;
        } else city->hp -= res.dmgToDef;
        if (!ranged) {
            res.dmgToAtt = combatDamage(D, A);
            if (walled) res.dmgToAtt = std::min(100, res.dmgToAtt * 5 / 2);  // storming standing walls is murderous
            u.hp -= res.dmgToAtt;
        } else if (d.air()) {  // flak
            double F = flakStrength(u.owner, tx, ty);
            if (F > 0) {
                res.dmgToAtt = combatDamage(F, unitStrength(u, false, false, u.x, u.y));
                u.hp -= res.dmgToAtt;
            }
        }
        if (u.hp <= 0) {
            if (city->hp <= 0) { u.hp = 1; }
            else { res.attackerDied = true; }
        }
        if (!res.attackerDied) gainXP(u, ranged ? 3 : 4, false);
        int cityOwner = city->owner;
        std::string tail = res.hitWalls ? " attacked the walls of " + city->name + " (-" + std::to_string(res.dmgToDef) + (city->walls <= 0 ? ", breached!)" : ")")
                                        : " attacked " + city->name + " (-" + std::to_string(res.dmgToDef) + " HP)";
        if (res.attackerDied) tail += " and was destroyed";
        if (city->hp <= 0) {
            if (!ranged && !res.attackerDied && u.owner != CIV_FERAL) {
                res.cityCaptured = true;
                addWeariness(city->owner, 12);
                captureCity(*city, u.owner);
                if (city->alive) { u.x = tx; u.y = ty; }
            } else {
                city->hp = 1;
            }
        }
        notify(u.owner, unitFor(u.owner, uType, u.owner, true) + tail, tx, ty);
        if (cityOwner != u.owner) notify(cityOwner, unitFor(u.owner, uType, cityOwner, true) + tail, tx, ty);
        if (res.attackerDied) killUnit(u);
    } else {
        Unit* def = militaryAt(tx, ty);
        if (!def) def = civilianAt(tx, ty);
        if (!def) return res;
        meet(u.owner, def->owner);
        noteClash(u.owner, def->owner);
        double A = unitStrength(u, true, ranged, u.x, u.y);
        double D = unitStrength(*def, false, false, tx, ty);
        res.dmgToDef = combatDamage(A, D);
        if (g_units[def->type].civilian()) res.dmgToDef = 100;
        if (g_units[def->type].cls == UnitClass::Band) {
            // bands scatter rather than die: they lose members until none are left
            int loss = def->band >= 6 ? 2 : def->band >= 3 && rng.chance(0.4) ? 0 : 1;
            res.dmgToDef = 0;
            res.dmgToAtt = ranged ? 0 : std::min(45, 10 + 5 * def->band);  // the band fights back
            std::string by = u.owner == CIV_FERAL ? std::string("attacked by predators") : "attacked by the " + civs[u.owner].name;
            res.defenderDied = hurtBand(*def, loss, by);
            if (!res.defenderDied) {
                u.hp = std::max(1, u.hp - res.dmgToAtt);
                notify(u.owner, "Your " + d.name + " attacked a " + civs[def->owner].adjective + " band.", tx, ty);
                u.attacked = true; u.acted = true; u.moves = 0; u.order = ORD_NONE; u.fortTurns = 0;
                return res;
            }
        }
        if (!ranged && g_units[def->type].military()) res.dmgToAtt = combatDamage(D, A);
        if (d.air()) {  // flak
            double F = flakStrength(u.owner, tx, ty);
            if (F > 0) res.dmgToAtt = combatDamage(F, unitStrength(u, false, false, u.x, u.y));
        }
        def->hp -= res.dmgToDef;
        u.hp -= res.dmgToAtt;
        if (def->hp <= 0) res.defenderDied = true;
        if (u.hp <= 0) {
            if (res.defenderDied) u.hp = 1;
            else res.attackerDied = true;
        }
        std::string tail = ": dealt " + std::to_string(res.dmgToDef) + ", took " + std::to_string(res.dmgToAtt);
        if (res.defenderDied) tail += ". The " + g_units[def->type].name + " was destroyed";
        if (res.attackerDied) tail += ". The attacker was destroyed";
        for (int v : {u.owner, def->owner})
            notify(v, unitFor(u.owner, uType, v, true) + " attacked " + unitFor(def->owner, def->type, v, false) + tail, tx, ty);
        int dx = tx, dy = ty;
        if (g_units[def->type].military()) {  // experience: the attacker learns more, a win teaches most
            if (!res.attackerDied) gainXP(u, (ranged ? 3 : 5) + (res.defenderDied ? 2 : 0), def->owner == CIV_FERAL);
            if (!res.defenderDied) gainXP(*def, (ranged ? 2 : 4) + (res.attackerDied ? 2 : 0), u.owner == CIV_FERAL);
        }
        if (res.defenderDied && g_units[def->type].naval() && u.owner >= FIRST_PRIMATE_CIV) civs[u.owner].shipsSunk++;
        if (res.defenderDied && def->owner == CIV_FERAL) feralKilled(u.owner, *def);  // the tribes are grateful
        if (res.defenderDied) addGreatPoints(u.owner, GK_WARLEADER, def->owner == CIV_FERAL ? 2 : 6);  // victories make Great Warleaders
        if (res.attackerDied) addGreatPoints(def->owner, GK_WARLEADER, u.owner == CIV_FERAL ? 2 : 6);
        if (u.owner >= FIRST_PRIMATE_CIV && def->owner >= FIRST_PRIMATE_CIV) {  // losses wear a people down
            if (res.defenderDied) addWeariness(def->owner, 3);
            if (res.attackerDied) addWeariness(u.owner, 3);
        }
        if (res.defenderDied) killUnit(*def);
        if (res.attackerDied) killUnit(u);
        else if (res.defenderDied && !ranged) {
            // advance into the tile (capturing any civilian)
            u.attacked = true;
            int keep = u.moves;
            u.moves = MP;
            Unit tmp = u;
            if (moveCost(tmp, u.x, u.y, dx, dy) >= 0) stepUnit(u, dx, dy);
            u.moves = keep;
        }
    }
    u.attacked = true;
    u.acted = true;
    u.moves = 0;
    u.order = ORD_NONE;
    u.fortTurns = 0;
    return res;
}

// Range of a ranged attack from (fx,fy): a spotter on the tile or next to it adds 1 for archers and siege
// engines (as Civilization VI's Observation Balloon), and so does firing down from hills onto lower ground.
bool Game::spotterNear(int c, int x, int y) const {
    for (auto& s : units)
        if (s.alive && s.owner == c && g_units[s.type].support() && s.carrier < 0 && dist(s.x, s.y, x, y) <= 1) return true;
    return false;
}

bool Game::hillShot(int fx, int fy, int tx, int ty) const {
    if (!inMap(fx, fy) || !inMap(tx, ty) || isWater(fx, fy)) return false;
    const Tile& to = at(tx, ty);
    return at(fx, fy).hills && !to.hills && !to.mountain;
}

int Game::attackRange(const Unit& u, int fx, int fy, int tx, int ty) const {
    const UnitDef& d = g_units[u.type];
    int r = d.range;
    if (d.spotted() && !(inMap(fx, fy) && isWater(fx, fy))) {
        if (spotterNear(u.owner, fx, fy)) r++;
        if (tx >= 0 && hillShot(fx, fy, tx, ty)) r++;
    }
    return r;
}

int Game::maxAttackRange(const Unit& u, int fx, int fy) const {
    const UnitDef& d = g_units[u.type];
    int r = attackRange(u, fx, fy, -1, -1);
    if (d.spotted() && inMap(fx, fy) && at(fx, fy).hills && !isWater(fx, fy)) r++;
    return r;
}

int Game::sightRange(const Unit& u) const {
    int r = 2;
    if (g_units[u.type].cls == UnitClass::Recon) r++;
    if (g_units[u.type].support()) r += g_units[u.type].moves >= 3 || g_units[u.type].str >= 8 ? 2 : 1;  // the balloon and drone see further
    if (hasPromo(u, PR_SIGHT)) r++;
    if (inMap(u.x, u.y) && at(u.x, u.y).hills) r++;
    return r;
}

std::vector<int> Game::buildOptions(const Unit& u) const {
    std::vector<int> out;
    if (g_units[u.type].cls != UnitClass::Worker) return out;
    const Tile& t = at(u.x, u.y);
    if (t.mountain || t.site >= 0 || t.owner != u.owner || cityAt(u.x, u.y)) return out;
    if (t.fallout >= 2 || t.feature == F_WONDER || t.feature == F_OASIS) return out;
    // a known resource takes the one improvement that suits it, whatever grows there
    int want = resourceVisible(u.owner, u.x, u.y) ? resourceImp(t.res) : (int)IMP_NONE;
    if (want != IMP_NONE && hasTech(u.owner, g_improvements[want].techId)) {
        if (t.imp != want) out.push_back(want);
        return out;
    }
    if (isWater(u.x, u.y)) return out;
    for (int im = 1; im < IMP_COUNT; im++) {
        if (t.imp == im || !hasTech(u.owner, g_improvements[im].techId)) continue;
        bool ok = false;
        bool vis = resourceVisible(u.owner, u.x, u.y);
        int r = vis ? (int)t.res : (int)R_NONE;
        switch (im) {
            case IMP_FARM: ok = t.veg == V_NONE && t.terrain != T_SNOW && !isMineral(r) && r != R_HORSES; break;
            case IMP_MINE: ok = (t.hills || isMineral(r)) && t.feature != F_MARSH; break;
            case IMP_LUMBER: ok = t.veg == V_FOREST && !isMineral(r); break;
            case IMP_TRADEPOST: ok = t.veg != V_FOREST && !t.hills && !isMineral(r) && !isCrop(r) && r != R_HORSES && t.feature != F_MARSH; break;
            case IMP_PASTURE: ok = r == R_HORSES; break;
        }
        if (ok) out.push_back(im);
    }
    return out;
}

int Game::excavateTierFor(int c, int x, int y) const {
    if (!warHappened || c < FIRST_PRIMATE_CIV) return -1;
    const Tile& t = at(x, y);
    if (t.ruin == RUIN_NONE) return -1;
    int mask = g_ruins[t.ruin].tierMask;
    for (int k = 0; k < RUIN_TIERS; k++) {
        if (!(mask & (1 << k)) || (t.ruinDone & (1 << k))) continue;
        return hasTech(c, g_ruinTierTech[k]) ? k : -1;
    }
    return -1;
}

int Game::excavateTier(const Unit& u) const {
    if (g_units[u.type].cls != UnitClass::Worker) return -1;
    return excavateTierFor(u.owner, u.x, u.y);
}

bool Game::canDecon(const Unit& u) const {
    return g_units[u.type].cls == UnitClass::Worker && at(u.x, u.y).fallout > 0 && hasTech(u.owner, ID.tRadiology);
}

int Game::workTurns(const Unit& u, int base) const {
    int t = base;
    if (u.type == ID.uTinkerer) t -= 2;
    if (u.owner >= FIRST_PRIMATE_CIV) t -= civs[u.owner].fx.workFaster;
    return std::max(1, t);
}

void Game::startBuild(Unit& u, int imp) {
    u.order = ORD_BUILD;
    u.buildImp = imp;
    if (imp == IMP_ROAD) {
        int next = roadOption(u);
        u.work = workTurns(u, g_roads[std::max(1, next)].turns);
    } else {
        u.work = workTurns(u, g_improvements[imp].turns);
    }
    u.moves = 0;
}
void Game::startExcavate(Unit& u) {
    if (excavateTier(u) < 0) return;
    u.order = ORD_EXCAVATE;
    int base = 4;
    if (const PrimateDef* pd = primate(u.owner)) base -= pd->excavateFaster;
    u.work = workTurns(u, base);
    u.moves = 0;
}
void Game::startDecon(Unit& u) {
    if (!canDecon(u)) return;
    u.order = ORD_DECON;
    u.work = workTurns(u, resolutionActive(RS_RECLAIM) ? 2 : 4);
    u.moves = 0;
}

bool Game::unitNeedsOrders(const Unit& u) const {
    return u.alive && u.moves > 0 && u.order == ORD_NONE && !u.autoMode;
}

void Game::excavateReward(int c, int x, int y, int tier) {
    Tile& t = at(x, y);
    t.ruinDone |= (uint8_t)(1 << tier);
    Civ& cv = civs[c];
    cv.ruinsExcavated++;
    int mult = 100 + policyPct(c, PolicyEffect::RuinBonus);
    if (const PrimateDef* pd = primate(c)) mult += pd->ruinPct;
    if (ownsWonderSpecial(c, BSpecial::RuinBonus)) mult += 100;
    if (cv.preservation) mult += 50;  // the Last Human's memories
    // diminishing returns: the richest finds come first, later digs mostly confirm what is already known
    mult = mult * 12 / (12 + cv.ruinsExcavated);
    std::string site = t.site >= 0 ? sites[t.site].name : g_ruins[t.ruin].ruinName;
    if (t.site >= 0 && t.ruin == RUIN_CITY) site = "the ruins of " + site;
    else site = "a " + g_ruins[t.ruin].ruinName;
    int curCost = cv.research >= 0 ? techCost(cv.research) : 60 + 40 * era(c);
    std::string body;
    switch (tier) {
        case 0: {
            int sci = (15 + 10 * era(c)) * mult / 100;
            int prod = 25 * mult / 100;
            City* best = nullptr;
            for (auto& ci : cities)
                if (ci.alive && ci.owner == c && (!best || dist(ci.x, ci.y, x, y) < dist(best->x, best->y, x, y))) best = &ci;
            if (best) best->prod += prod;
            addScience(c, sci);
            body = "Your Gatherers picked through " + site + " and recovered useful scrap.\n\n+" + std::to_string(sci) + " Science" +
                   (best ? ", +" + std::to_string(prod) + " Production in " + best->name : std::string());
            break;
        }
        case 1: {
            int sci = std::max(30, curCost * 3 / 10) * mult / 100;
            addScience(c, sci);
            body = "Among the ashes of " + site + " your scholars found human books that can finally be read.\n\n+" + std::to_string(sci) + " Science";
            break;
        }
        case 2: {
            if (t.ruin == RUIN_CITY) {
                int sci = curCost / 2 * mult / 100;
                addScience(c, sci);
                body = "Your engineers took apart the machines of " + site + " and learned many of their secrets.\n\n+" + std::to_string(sci) + " Science";
            } else {
                int sci = curCost * 2 / 5 * mult / 100;
                addScience(c, sci);
                body = "Machines recovered from " + site + " were reverse-engineered.\n\n+" + std::to_string(sci) + " Science";
                if (t.ruin == RUIN_MILITARY) {
                    int best = -1, ship = -1;
                    for (int ut : availableUnits(c)) {
                        const UnitDef& ud = g_units[ut];
                        if (ud.landMilitary() && (best < 0 || ud.str > g_units[best].str)) best = ut;
                        if (ud.naval() && (ship < 0 || std::max(ud.str, ud.rstr) > std::max(g_units[ship].str, g_units[ship].rstr))) ship = ut;
                    }
                    Pt dock = {-1, -1};  // a naval base: raise a warship from the harbour instead
                    if (ship >= 0 && isCoastal(x, y) && rng.chance(0.5))
                        for (auto& p : ring(x, y, 1))
                            if (isWater(p.x, p.y) && unitsAt(p.x, p.y).empty() && (at(p.x, p.y).terrain == T_COAST || g_units[ship].ocean)) { dock = p; break; }
                    if (dock.x >= 0) {
                        spawnUnit(c, ship, dock.x, dock.y);
                        body += "\n\nA warship was raised from the naval base's harbour: you gain a " + g_units[ship].name + ".";
                    } else if (best >= 0 && !militaryAt(x, y)) {
                        spawnUnit(c, best, x, y);
                        body += "\n\nAn armoury was restored: you gain a " + g_units[best].name + ".";
                    }
                }
            }
            break;
        }
        case 3: {
            body = "Human data archives in " + site + " were brought back online!";
            int sci = curCost * (t.ruin == RUIN_CITY ? 3 : 2) / 5 * mult / 100;
            addScience(c, sci);
            body += "\n+" + std::to_string(sci) + " Science";
            break;
        }
    }
    notify(c, std::string("Excavated ") + RUIN_TIER_NAME[tier] + " at " + site + ".", x, y);
    popup(c, POP_RUIN, std::string("Ruins Excavated: ") + RUIN_TIER_NAME[tier], body, x, y);
}

// ============================================================ messages
// Sorts a message by what it is about, from the words in it.
NoteCat classifyNote(const std::string& text) {
    auto has = [&](const char* w) { return text.find(w) != std::string::npos; };
    for (const char* w : {"trade route", "Trade route", "caravan", "Caravan", "Trade Mission", "embargo"})
        if (has(w)) return NC_TRADE;
    for (const char* w : {"attacked", "bombarded", " struck ", "dealt ", "rallied", "radiation"})
        if (has(w)) return NC_COMBAT;
    for (const char* w : {"declared war", "Peace", "peace", "You have met", "allies", "allied", "influence", "signed", "Deal ", "deal with", "pact",
                          "agreement", "open-borders", "Open borders", "has ended", "You gave", "friendship", "denounce",
                          "ask for help", "tribe", "are no more", "wiped out", "joined their allies"})
        if (has(w)) return NC_DIPLO;
    for (const char* w : {"attack", "killed", "destroyed", "dealt", "captured", "sank", "defeated", "was lost", "plunder", "Plunder", "razed", "fell",
                          "eruption", "rallied", "dies", "died"})
        if (has(w)) return NC_COMBAT;
    for (const char* w : {"completed", "has grown", "grew", "starving", "unhappy", "unrest", "celebrating", "content again", "Order has returned",
                          "settled", "founded", "has trained", "is building", "has nothing", "Great", "born"})
        if (has(w)) return NC_CITY;
    return NC_WORLD;
}

void Game::notify(int c, const std::string& text, int x, int y) {
    if (c != player && !human(c)) return;
    Notification n;
    n.turn = turn;
    n.text = text;
    n.cat = classifyNote(text);
    n.x = x; n.y = y;
    if (heldLog.size() < civs.size()) heldLog.resize(civs.size());
    std::vector<Notification>& to = c == player ? log : heldLog[c];  // another human's turn: kept for them
    to.push_back(n);
    if (to.size() > 300) to.erase(to.begin(), to.begin() + 50);
}

int Game::numHumans() const {
    int n = 0;
    for (int c = FIRST_PRIMATE_CIV; c < (int)civs.size(); c++) if (civs[c].alive && civs[c].player) n++;
    return n;
}

std::vector<int> Game::viewers() const {
    std::vector<int> v;
    for (int c = FIRST_PRIMATE_CIV; c < (int)civs.size(); c++) if (civs[c].alive && civs[c].player) v.push_back(c);
    if (v.empty() && player >= 0) v.push_back(player);
    return v;
}

int Game::nextHuman(int after) const {
    for (int c = after + 1; c < (int)civs.size(); c++) if (civs[c].alive && civs[c].player) return c;
    return -1;
}

void Game::switchPlayer(int c) {
    if (c == player || c < 0) return;
    if (heldLog.size() < civs.size()) heldLog.resize(civs.size());
    if (heldPopups.size() < civs.size()) heldPopups.resize(civs.size());
    if (player >= 0) {
        heldLog[player] = std::move(log);
        heldPopups[player] = std::move(popups);
    }
    log = std::move(heldLog[c]);
    popups = std::move(heldPopups[c]);
    heldLog[c].clear();
    heldPopups[c].clear();
    player = c;
    updateVisibility(c);
}

void Game::popup(int c, int kind, const std::string& title, const std::string& body, int x, int y) {
    if (!human(c)) return;
    Popup p;
    p.kind = kind; p.title = title; p.body = body; p.x = x; p.y = y;
    deliverPopup(c, p);
}

void Game::deliverPopup(int c, const Popup& p) {
    if (c != player) {
        if (heldPopups.size() < civs.size()) heldPopups.resize(civs.size());
        heldPopups[c].push_back(p);
        return;
    }
    popups.push_back(p);
}
