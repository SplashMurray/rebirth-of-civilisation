// Headless simulation test: plays whole games with AI in every seat and checks invariants.
// Build: see CMakeLists.txt (target rebirth_sim). Usage: rebirth_sim [games] [mapSize]
// SPDX-License-Identifier: MIT
#include "../src/core/Game.h"
#include <cstdio>
#include <cstdlib>
#include <chrono>
#include <filesystem>

static int fails = 0;
static long riverShips = 0;  // ship-turns spent on rivers
#define CHECK(cond, ...) do { if (!(cond)) { fails++; std::printf("CHECK FAILED %s:%d: ", __FILE__, __LINE__); std::printf(__VA_ARGS__); std::printf("\n"); } } while (0)

static void invariants(Game& g) {
    for (auto& u : g.units) {
        if (!u.alive) continue;
        CHECK(g.inMap(u.x, u.y), "unit off map");
        CHECK(u.hp > 0 && u.hp <= 100, "bad hp %d", u.hp);
        CHECK(!g.at(u.x, u.y).mountain, "unit on mountain");
        if (g_units[u.type].naval()) {
            CHECK(g.shipCanStand(u, u.x, u.y), "ship on land type=%s", g_units[u.type].name.c_str());
            if (!g.isWater(u.x, u.y) && !g.cityAt(u.x, u.y)) riverShips++;
            CHECK(g_units[u.type].ocean || g.at(u.x, u.y).terrain != T_OCEAN, "coastal ship on ocean type=%s", g_units[u.type].name.c_str());
        } else if (u.carrier >= 0) {
            CHECK(u.carrier < (int)g.units.size() && g.units[u.carrier].alive && g_units[g.units[u.carrier].type].naval() &&
                      g.units[u.carrier].x == u.x && g.units[u.carrier].y == u.y && g.units[u.carrier].owner == u.owner,
                  "cargo not with its ship type=%s", g_units[u.type].name.c_str());
        } else if (g.isWater(u.x, u.y)) CHECK(g.canEmbark(u.owner, u.x, u.y) || u.owner < FIRST_PRIMATE_CIV, "unit in water without tech type=%s", g_units[u.type].name.c_str());
    }
    // stacking
    for (size_t i = 0; i < g.units.size(); i++) {
        auto& a = g.units[i];
        if (!a.alive) continue;
        for (size_t j = i + 1; j < g.units.size(); j++) {
            auto& b = g.units[j];
            if (!b.alive || a.x != b.x || a.y != b.y) continue;
            if (a.owner == b.owner && (a.carrier >= 0 || b.carrier >= 0)) continue;  // aboard a ship
            if (g_units[a.type].air() || g_units[b.type].air()) continue;  // aircraft: checked below
            CHECK(a.owner == b.owner, "enemy units stacked %d %d at %d,%d", a.owner, b.owner, a.x, a.y);
            auto layer = [](const UnitDef& d) { return d.cls == UnitClass::Great ? 3 : d.support() ? 4 : d.civilian() ? 0 : d.naval() ? 2 : 1; };
            CHECK(layer(g_units[a.type]) != layer(g_units[b.type]) || layer(g_units[a.type]) == 3, "illegal stack %s + %s", g_units[a.type].name.c_str(),
                  g_units[b.type].name.c_str());
        }
    }
    for (auto& u : g.units)
        if (u.alive && g_units[u.type].naval()) CHECK(g.cargoCount(u) <= g_units[u.type].cargo, "ship overloaded %s", g_units[u.type].name.c_str());
    for (auto& u : g.units)
        if (u.alive) CHECK(u.lonMin <= u.lon && u.lon <= u.lonMax && u.lonMax - u.lonMin < g.W, "a unit has lost count of its longitude");
    for (auto& ci : g.cities)  // nothing is begun before the step below it stands
        if (ci.alive && ci.buildKind == BK_BUILDING && g_buildings[ci.buildId].prev >= 0 && ci.prod == 0)
            CHECK(ci.has[g_buildings[ci.buildId].prev] || g.canBuild(ci, ci.buildKind, ci.buildId), "a building begun out of order");
    for (auto& cv : g.civs)
        for (size_t p = 0; p < cv.policies.size(); p++)
            if (cv.policies[p] && g_policies[p].prev >= 0) CHECK(cv.policies[g_policies[p].prev], "a tradition adopted out of order");
    // aircraft: only in their own cities, never more than a city can base
    for (auto& u : g.units)
        if (u.alive && g_units[u.type].air()) {
            const City* ci = g.cityAt(u.x, u.y);
            CHECK(ci && ci->owner == u.owner, "aircraft away from its own city type=%s", g_units[u.type].name.c_str());
            CHECK(g.airUnitsAt(u.x, u.y, u.owner) <= Game::AIR_CAP, "too many aircraft in one city");
        }
    for (auto& c : g.cities) {
        if (!c.alive) continue;
        CHECK(c.pop >= 1, "pop < 1");
        CHECK(g.at(c.x, c.y).city == c.id, "city tile not owned");
        if (!g.hasGold(c.owner)) CHECK(c.yields.gold == 0, "gold before currency");
        CHECK(c.religion >= -1 && c.religion < (int)g.religions.size(), "city follows a religion that does not exist");
    }
    CHECK((int)g.religions.size() <= g.maxReligions(), "too many religions");
    for (auto& u : g.units)
        if (u.alive && u.type == ID.uMissionary) CHECK(u.religion >= 0 && u.religion < (int)g.religions.size(), "missionary without a faith");
    for (int c = FIRST_PRIMATE_CIV; c < (int)g.civs.size(); c++) {
        CHECK(g.civs[c].faith >= 0, "negative faith");
        CHECK(g.civs[c].zealPenalty >= 0 && g.civs[c].zealPenalty <= 50, "zeal penalty out of range");
    }
    for (int c = FIRST_PRIMATE_CIV; c < (int)g.civs.size(); c++) {
        CHECK(g.civs[c].gold >= 0, "negative treasury");  // upkeep that cannot be paid disbands units instead
        if (g.civs[c].minor && !g.hasGold(c)) CHECK(g.civs[c].gold == 0, "a tribe keeps food stores");
    }
}

int unitIndex(const std::string& n);

// Land in deals: only along the shared border, not at a city's gates, in war only with peace; the resource goes along.
static void landTests() {
    Game g;
    GameSettings s;
    s.seed = 5;
    s.mapSize = 1;
    s.allAI = true;
    g.newGame(s);
    std::vector<int> m;
    for (int c = FIRST_PRIMATE_CIV; c < (int)g.civs.size(); c++) if (g.isMajor(c)) m.push_back(c);
    int a = m[0], b = m[1];
    g.units.clear();  // nobody in the way
    // two cities six tiles apart on open grassland, their lands meeting in the middle
    int y = g.H / 2, x = g.W / 2;
    for (auto& p : g.ring(x, y, 8)) { Tile& t = g.at(p.x, p.y); t = Tile(); t.terrain = T_GRASS; }
    int ca = g.foundCity(a, x - 3, y), cb = g.foundCity(b, x + 3, y);
    for (auto& p : g.ring(x, y, 5))
        if (g.at(p.x, p.y).owner < 0) g.claimTile(g.cities[p.x < x ? ca : cb], p.x, p.y);
    int mine = g.idx(x - 1, y), gate = g.idx(x - 2, y), far = g.idx(x - 4, y);
    g.at(x - 1, y).res = R_COPPER;
    g.at(x - 1, y).imp = IMP_MINE;
    for (int c : {a, b}) g.civs[c].techs[g_resources[R_COPPER].revealTechId < 0 ? 0 : g_resources[R_COPPER].revealTechId] = 1;
    g.markResourcesDirty();
    std::string why;
    CHECK(g.tileCedable(a, b, mine, &why), "border land can be ceded");
    CHECK(!g.tileCedable(b, a, mine), "only its owner can cede it");
    CHECK(!g.tileCedable(a, b, gate), "not the land at a city's gates");
    CHECK(!g.tileCedable(a, b, far), "not land behind the border");
    int plain = -1;
    for (int i : g.borderTiles(a, b)) if (g.tiles[i].res == R_NONE) plain = i;
    CHECK(plain >= 0 && g.tileWorth(b, mine) > g.tileWorth(b, plain) + 50, "a strategic resource makes land worth far more");
    int had = g.resourceCount(b, R_COPPER), hadA = g.resourceCount(a, R_COPPER);
    Deal d;
    d.a = a; d.b = b;
    d.items = {{DI_TILE, a, mine}};
    g.civs[a].war[b] = g.civs[b].war[a] = 1;
    CHECK(!g.executeDeal(d), "in war, land goes only with peace");
    d.items.insert(d.items.begin(), {DI_PEACE, -1, 0});
    CHECK(g.executeDeal(d), "land in a peace treaty");
    CHECK(g.tiles[mine].owner == b && g.tiles[mine].city == cb && !g.civs[a].war[b], "the land changed hands, and there is peace");
    CHECK(g.resourceCount(b, R_COPPER) == had + 1 && g.resourceCount(a, R_COPPER) == hadA - 1, "the resource goes with the land");
    d.items = {{DI_TILE, b, mine}, {DI_TILE, b, mine}};
    CHECK(!g.executeDeal(d), "the same tile cannot be given twice");
    d.items = {{DI_TILE, b, mine}};
    CHECK(g.executeDeal(d) && g.tiles[mine].owner == a && g.tiles[mine].city == ca, "and back again in an ordinary trade");
}

// Food stores, the small larder, per-turn deals, and defensive pacts that do not set the whole world alight.
static void storesTests() {
    Game g;
    GameSettings s;
    s.seed = 5;
    s.mapSize = 1;
    s.allAI = true;
    g.newGame(s);
    std::vector<int> m;
    for (int c = FIRST_PRIMATE_CIV; c < (int)g.civs.size(); c++) if (g.isMajor(c)) m.push_back(c);
    int scouts = 0;
    for (int c : m) scouts += g.scoutCount(c);
    CHECK(scouts == (int)m.size(), "every people starts with a scout");
    int a = m[0], b = m[1];
    CHECK(!g.hasTreasury(a) && g.unitUpkeep(a) == 0, "wanderers pay no upkeep");
    int ca = -1;
    for (int c : {a, b})
        for (auto& u : g.units)
            if (u.alive && u.owner == c && g_units[u.type].cls == UnitClass::Band) { int id = g.foundCity(c, u.x, u.y); if (c == a) ca = id; break; }
    CHECK(g.storesCap(a) == 20, "a larder of 15 and 5 a city");
    for (int k = 0; k < 6; k++) g.spawnUnit(a, ID.uWarband, g.cities[ca].x, g.cities[ca].y);
    CHECK(g.unitUpkeep(a) > 0, "a settled people pays for its army, Food Cache or not");
    g.civs[a].gold = 15; g.civs[a].goldPerTurn = 8;
    g.bankIncome(a);
    CHECK(g.civs[a].gold == 20, "the larder fills to its cap");
    g.civs[a].gold = 60;
    g.bankIncome(a);
    CHECK(g.civs[a].gold < 60 && g.civs[a].gold > 20, "food beyond the cap spoils");
    int small = g.storesIncome(g.cities[ca]);
    g.cities[ca].pop = 6;
    g.cities[ca].has[buildingIndex("Food Cache")] = 1;
    CHECK(g.storesCap(a) > 1000 && g.storesIncome(g.cities[ca]) == small + 2, "a Food Cache lifts the cap and raises the harvest");
    // food per turn, before Currency - and never the same food twice
    Deal d;
    d.a = a; d.b = b;
    d.items = {{DI_GPT, a, 5}};
    CHECK(!g.hasGold(a) && g.executeDeal(d), "food per turn can be traded before Currency");
    CHECK(g.perTurnToGive(a) == 3 && g.tributeNet(b) == 5, "what is promised is no longer there to give");
    CHECK(!g.executeDeal(d), "the same income cannot be promised twice");
    // a attacks b: b's partner joins, but a's partner does not; a partner of both stays out
    g.agreements.clear();
    int until = g.turn + 50;
    g.agreements.push_back({AG_DEFENSIVE, b, m[2], until, 0});
    g.agreements.push_back({AG_DEFENSIVE, a, m[3], until, 0});
    g.agreements.push_back({AG_DEFENSIVE, a, m[4], until, 0});
    g.agreements.push_back({AG_DEFENSIVE, b, m[4], until, 0});
    g.declareWar(a, b);
    CHECK(g.civs[m[2]].war[a] && !g.civs[m[3]].war[m[2]] && !g.civs[m[4]].war[a], "pacts defend, they do not spread the war");
}

// The World Council: an abusive chair cannot be re-elected; sanctions stop trade; the treaty stops warheads.
static void councilTests() {
    Game g;
    GameSettings s;
    s.seed = 5;
    s.mapSize = 1;
    s.allAI = true;
    g.newGame(s);
    std::vector<int> majors;
    for (int c = FIRST_PRIMATE_CIV; c < (int)g.civs.size(); c++) if (g.isMajor(c)) majors.push_back(c);
    for (int a : majors) for (int b : majors) g.civs[a].met[b] = 1;
    g.civs[majors[0]].techs[techIndex("Philosophy")] = 1;
    g.civs[majors[0]].met[majors[2]] = g.civs[majors[2]].met[majors[0]] = 0;
    g.civs[majors[3]].techs[techIndex("Philosophy")] = 1;
    g.civs[majors[3]].met[majors[4]] = g.civs[majors[4]].met[majors[3]] = 0;
    g.councilTurn();
    CHECK(!g.council.formed, "no council while no people with Philosophy has met all the others");
    g.civs[majors[5]].techs[techIndex("Mass Media")] = 1;
    g.councilTurn();
    CHECK(g.council.formed && g.council.founder == majors[5], "Mass Media should call the council");
    g.council = Council();
    g.civs[majors[5]].techs[techIndex("Mass Media")] = 0;
    g.civs[majors[0]].met[majors[2]] = g.civs[majors[2]].met[majors[0]] = 1;  // now a Philosopher has met everyone
    g.councilTurn();
    CHECK(g.council.formed && g.council.founder == majors[0], "council should form with Philosophy");
    int chair = majors[1];
    g.council.chair = chair;
    CHECK(g.canStand(chair), "a fair chair may stand");
    for (int c : majors) g.civs[c].gold = 500;
    CHECK(g.usePower(chair, CP_LEVY, -1, -1), "the chair may levy");
    CHECK(g.civs[chair].gold > 500, "the levy should pay the chair");
    CHECK(!g.canUsePower(chair, CP_LEVY, -1, -1), "each power once a term");
    CHECK(g.council.abuse[chair] >= ABUSE_BAR && !g.canStand(chair), "a levying chair is barred from standing");
    // everyone (even the chair) would vote for the chair: still not re-elected
    g.council.electionNext = true;
    g.council.nextSession = g.turn;
    g.holdSession();
    CHECK(g.council.chair != chair, "an abusive chair must lose the election");
    // a fair mediation between two others costs nothing
    int ch = g.council.chair;
    std::vector<int> others;
    for (int c : majors) if (c != ch) others.push_back(c);
    g.civs[others[0]].war[others[1]] = g.civs[others[1]].war[others[0]] = 1;
    int before = g.council.abuse[ch];
    CHECK(g.powerAbuse(CP_MEDIATE, others[0], others[1]) <= 0, "neutral mediation is not abuse");
    CHECK(g.usePower(ch, CP_MEDIATE, others[0], others[1]), "the chair may mediate");
    CHECK(!g.civs[others[0]].war[others[1]] && g.council.abuse[ch] <= before, "mediation makes peace without abuse");
    // resolutions take effect
    ActiveResolution r;
    r.kind = RS_SANCTIONS; r.t1 = others[2]; r.until = g.turn + 10;
    g.council.active.push_back(r);
    CHECK(g.embargoed(others[2], others[3]), "sanctions stop trade");
    r.kind = RS_NONPROLIF; r.t1 = -1;
    g.council.active.push_back(r);
    for (auto& ci : g.cities) if (ci.alive) CHECK(!g.canBuild(ci, BK_UNIT, ID.uNuke), "no warheads under the treaty");
    // faith buys units only for a zealous people, cheaper the more zealous
    for (auto& ci : g.cities) {
        if (!ci.alive || !g.isMajor(ci.owner)) continue;
        ci.buildKind = BK_UNIT;
        ci.buildId = ID.uWarband;
        ci.prod = 0;
        g.civs[ci.owner].zeal = ZEAL_UNITS - 1;
        CHECK(g.faithBuyCost(ci) == 0, "no units for faith below zeal 40");
        g.civs[ci.owner].zeal = ZEAL_UNITS;
        int c40 = g.faithBuyCost(ci);
        g.civs[ci.owner].zeal = 80;
        int c80 = g.faithBuyCost(ci);
        CHECK(c40 > 0 && c80 > 0 && c80 < c40, "faith buys units at zeal 40+, cheaper with more zeal");
        g.civs[ci.owner].faith = c80;
        CHECK(g.buyWithFaith(ci) && ci.prod >= g.buildCost(ci.owner, BK_UNIT, ID.uWarband) && g.civs[ci.owner].faith == 0, "buying a unit with faith");
        break;
    }
    std::printf("council tests passed\n");
}

// Rivers are navigable: river boats sail along them (faster downstream), big ships cannot, land units ford them.
static void riverTests() {
    Game g;
    GameSettings s;
    s.seed = 31;
    s.mapSize = 1;
    s.allAI = true;
    g.newGame(s);
    g.units.clear();
    int c = FIRST_PRIMATE_CIV;
    int galley = unitIndex("War Galley"), caravel = unitIndex("Caravel"), warband = unitIndex("Warband");
    int tested = 0;
    for (int i = 0; i < g.W * g.H && tested < 5; i++) {
        int ax = i % g.W, ay = i / g.W;
        const Tile& t = g.tiles[i];
        if (!g.hasRiver(ax, ay) || t.riverOut < 0 || g.isFalls(ax, ay) || t.site >= 0 || g.cityAt(ax, ay)) continue;
        Pt b;
        if (!g.neighborDir(ax, ay, t.riverOut, b) || g.isFalls(b.x, b.y) || g.cityAt(b.x, b.y)) continue;
        g.units.clear();
        g.spawnUnit(c, galley, ax, ay);
        Unit boat = g.units.back();
        CHECK(g.moveCost(boat, ax, ay, b.x, b.y) == MP * 2 / 3, "downstream should cost 2/3 of a move");
        CHECK(g.moveCost(boat, b.x, b.y, ax, ay) == (g.isWater(b.x, b.y) && g.at(b.x, b.y).terrain == T_OCEAN ? -1 : MP) ||
                  g.isWater(b.x, b.y), "upstream should cost a move");
        g.spawnUnit(c, caravel, ax, ay);
        CHECK(g.moveCost(g.units.back(), b.x, b.y, ax, ay) < 0 || g.isWater(b.x, b.y), "ocean ship sailed up a river");
        // off the river's course onto plain land: no boat may go there
        for (int d = 0; d < 6; d++) {
            Pt n;
            if (!g.neighborDir(ax, ay, d, n) || g.isWater(n.x, n.y) || g.riverLink(ax, ay, n.x, n.y) || g.cityAt(n.x, n.y)) continue;
            CHECK(g.moveCost(boat, ax, ay, n.x, n.y) < 0, "boat left the river onto land");
            // a land unit fording into the river from the side pays extra, unless a road bridges it
            const Tile& nt = g.at(n.x, n.y);
            const Tile& at = g.at(ax, ay);
            if (!nt.mountain && !at.hills && at.veg == V_NONE && at.feature == F_NONE && at.road == 0 && nt.road == 0 && nt.site < 0 && at.owner < 0 && nt.owner < 0) {
                g.spawnUnit(c, warband, n.x, n.y);
                CHECK(g.moveCost(g.units.back(), n.x, n.y, ax, ay) == MP + MP / 2, "fording should cost half a move more (got %d)",
                      g.moveCost(g.units.back(), n.x, n.y, ax, ay));
            }
            break;
        }
        // a boat can find its way from the sea up to here
        int cur = i, guard = 0;
        while (guard++ < 400 && !g.isWater(cur % g.W, cur / g.W)) {
            Pt p;
            if (!g.neighborDir(cur % g.W, cur / g.W, g.tiles[cur].riverOut, p)) break;
            cur = g.idx(p.x, p.y);
        }
        bool fallsOnWay = false;
        for (int k = i, gd = 0; gd < 400 && k != cur; gd++) {
            if (g.isFalls(k % g.W, k / g.W)) fallsOnWay = true;
            Pt p;
            if (!g.neighborDir(k % g.W, k / g.W, g.tiles[k].riverOut, p)) break;
            k = g.idx(p.x, p.y);
        }
        if (g.isWater(cur % g.W, cur / g.W) && g.at(cur % g.W, cur / g.W).terrain == T_COAST && !fallsOnWay) {
            g.units.clear();
            g.spawnUnit(c, galley, cur % g.W, cur / g.W);
            auto path = g.findPath(g.units.back(), ax, ay);
            CHECK(!path.empty(), "no river path from the mouth at %d,%d up to %d,%d", cur % g.W, cur / g.W, ax, ay);
            tested++;
        }
    }
    CHECK(tested > 0, "no navigable river found to test");
    // waterfalls block boats
    for (auto& n : g.naturals)
        if (g_naturals[n.type].site == WS_FALLS)
            for (int d = 0; d < 6; d++) {
                Pt p;
                if (g.neighborDir(n.x, n.y, d, p)) CHECK(!g.waterStep(p.x, p.y, n.x, n.y, true, true), "boat sailed over a waterfall");
            }
    std::printf("river tests: %d river courses sailed\n", tested);
}

// Resources give nothing until a Gatherer builds the one improvement that suits them.
static void resourceTests() {
    Game g;
    GameSettings s;
    s.seed = 31;
    s.mapSize = 1;
    s.allAI = true;
    g.newGame(s);
    g.units.clear();
    g.warHappened = true;  // scrap metal is what the humans left
    const int c = FIRST_PRIMATE_CIV, X = 30, Y = g.H / 2;
    for (int y = Y - 4; y <= Y + 4; y++) for (int x = X - 4; x <= X + 4; x++) { g.at(x, y) = Tile(); g.at(x, y).terrain = T_GRASS; }
    int id = g.foundCity(c, X, Y);
    for (auto& p : g.ring(X, Y, 3)) g.claimTile(g.cities[id], p.x, p.y);
    for (auto& t : g.civs[c].techs) t = 1;
    int x = X + 2, y = Y;
    for (int r = 1; r < R_COUNT; r++) {
        const ResourceDef& rd = g_resources[r];
        int im = resourceImp(r);
        CHECK(im != IMP_NONE && !rd.hint.empty(), "%s has no improvement", rd.name.c_str());
        Tile& t = g.at(x, y);
        t = Tile();
        bool sea = im == IMP_BOATS;
        t.terrain = sea ? T_COAST : T_GRASS;
        if (r == R_FURS || r == R_COAL) t.veg = V_FOREST;  // the improvement goes there whatever grows on it
        if (r == R_CACAO) t.veg = V_JUNGLE;
        g.claimTile(g.cities[id], x, y);
        g.markResourcesDirty();
        int had = g.resourceCount(c, r);
        Yields bare = g.tileYields(c, x, y);
        t.res = (uint8_t)r;
        g.markResourcesDirty();
        Yields idle = g.tileYields(c, x, y);
        CHECK(g.resourceCount(c, r) == had, "%s counts before it is improved", rd.name.c_str());
        CHECK(idle.food == bare.food && idle.prod == bare.prod && idle.gold == bare.gold, "%s yields before it is improved", rd.name.c_str());
        CHECK(g.neededImp(c, x, y) == im, "%s needs the wrong thing", rd.name.c_str());
        g.units.clear();
        g.spawnUnit(c, ID.uGatherer, x, y);
        std::vector<int> o = g.buildOptions(g.units.back());
        CHECK(o.size() == 1 && o[0] == im, "a Gatherer on %s should build only a %s", rd.name.c_str(), g_improvements[im].name.c_str());
        t.imp = (uint8_t)im;
        g.markResourcesDirty();
        CHECK(g.resourceCount(c, r) == had + 1 && g.hasResource(c, r), "%s is improved but not in use", rd.name.c_str());
        Yields used = g.tileYields(c, x, y);
        CHECK(used.food + used.prod + used.gold > idle.food + idle.prod + idle.gold, "%s adds nothing", rd.name.c_str());
        CHECK(g.buildOptions(g.units.back()).empty(), "nothing more to build on %s", rd.name.c_str());
        t.imp = im == IMP_MINE ? IMP_FARM : IMP_MINE;  // the wrong one will not do
        g.markResourcesDirty();
        CHECK(g.resourceCount(c, r) == had, "%s in use with the wrong improvement", rd.name.c_str());
    }
    // the work itself, on the water; and a city uses what it stands on
    Tile& f = g.at(x, y);
    f = Tile();
    f.terrain = T_COAST;
    f.res = R_PEARLS;
    g.claimTile(g.cities[id], x, y);
    g.units.clear();
    g.spawnUnit(c, ID.uGatherer, x, y);
    int before = g.resourceCount(c, R_PEARLS);
    g.startBuild(g.units.back(), IMP_BOATS);
    for (int k = 0; k < 8 && g.units[0].order == ORD_BUILD; k++) g.processUnitsEndOfTurn(c);
    CHECK(f.imp == IMP_BOATS && g.resourceCount(c, R_PEARLS) == before + 1, "fishing boats were not built");
    before = g.resourceCount(c, R_IRON);
    g.at(X, Y).res = R_IRON;
    g.markResourcesDirty();
    CHECK(g.resourceCount(c, R_IRON) == before + 1, "a city should use the resource under it");
    std::printf("resource tests: %d resources\n", R_COUNT - 1);
}

// A city digs across an isthmus, one tile at a time, and ocean ships sail through.
static void canalTests() {
    Game g;
    GameSettings s;
    s.seed = 31;
    s.mapSize = 1;
    s.allAI = true;
    g.newGame(s);
    g.units.clear();
    const int c = FIRST_PRIMATE_CIV, o = c + 1, y = g.H / 2;
    for (int yy = y - 8; yy <= y + 8; yy++)  // a wall of land three tiles thick between two seas
        for (int x = 0; x < g.W; x++) {
            Tile t;
            t.terrain = x >= 20 && x <= 22 ? T_GRASS : T_COAST;
            g.at(x, yy) = t;
        }
    for (int yy : {y - 9, y + 9}) for (int x = 0; x < g.W; x++) { g.at(x, yy) = Tile(); g.at(x, yy).terrain = T_GRASS; g.at(x, yy).mountain = true; }
    for (auto& cv : g.civs) { cv.war.assign(cv.war.size(), 0); cv.met.assign(cv.met.size(), 1); }
    int id = g.foundCity(c, 21, y + 2);
    for (auto& p : g.ring(21, y + 2, 3)) if (!g.isWater(p.x, p.y)) g.claimTile(g.cities[id], p.x, p.y);
    City& ci = g.cities[id];
    auto at = [&](int x) { return g.idx(x, y); };
    auto& techs = g.civs[c].techs;
    techs[ID.tCanals] = techs[ID.tSteam] = 0;
    CHECK(g.canalSites(ci).empty() && !g.canBuild(ci, BK_CANAL, at(20)), "a canal before Mechanics");
    techs[ID.tCanals] = 1;
    CHECK(g.canBuild(ci, BK_CANAL, at(20)) && !g.canBuild(ci, BK_CANAL, at(21)), "a canal starts at the water");
    CHECK(!g.canBuild(ci, BK_CANAL, g.idx(20, y - 5)), "a canal out of reach");
    g.at(20, y).hills = true;
    CHECK(!g.canBuild(ci, BK_CANAL, at(20)), "through hills without Steam Power");
    techs[ID.tSteam] = 1;
    CHECK(g.canBuild(ci, BK_CANAL, at(20)) && g.canalCost(at(20)) > g.canalCost(at(21)), "a lock on hills with Steam Power, at more cost");
    CHECK(g.buildName(BK_CANAL, at(20)) == "Canal Lock" && g.buildName(BK_CANAL, at(21)) == "Canal", "a lock by name");
    techs[ID.tSteam] = 0;
    g.at(20, y).hills = false;
    techs[ID.tCurrency] = 1;
    Yields before = g.tileYields(c, 20, y);
    g.at(20, y).canal = 1;
    Yields after = g.tileYields(c, 20, y);
    g.at(20, y).canal = 0;
    CHECK(after.prod == before.prod + 1 && after.gold == before.gold + 1 && after.food == before.food, "a canal gives +1 production and +1 gold");
    g.at(21, y).veg = V_FOREST;
    int caravel = unitIndex("Caravel"), warband = unitIndex("Warband");
    g.spawnUnit(c, caravel, 19, y);
    Unit ship = g.units.back();
    CHECK(g.moveCost(ship, 19, y, 20, y) < 0, "a ship sailed over land");
    ci.queue.clear();
    ci.buildKind = BK_NONE;
    g.enqueue(ci, BK_CANAL, at(20));
    CHECK(g.canQueue(ci, BK_CANAL, at(21)) && !g.canQueue(ci, BK_CANAL, at(20)), "queueing the next tile of a canal");
    g.enqueue(ci, BK_CANAL, at(21));
    g.enqueue(ci, BK_CANAL, at(22));
    int turns = 0;
    for (; turns < 60 && !g.hasCanal(22, y); turns++) {
        ci.prod += 40;
        g.processCity(ci);
        if (!g.hasCanal(20, y)) CHECK(!g.hasCanal(21, y), "dug out of order");
    }
    CHECK(g.hasCanal(20, y) && g.hasCanal(21, y) && g.hasCanal(22, y), "the canal was not finished");
    CHECK(turns >= 5, "a canal in %d turns is too quick", turns);
    CHECK(g.at(21, y).veg == V_NONE && ci.buildKind == BK_NONE && ci.queue.empty(), "after the canal");
    g.units[ship.id].moves = 99;
    auto path = g.findPath(g.units[ship.id], 23, y);
    CHECK(path.size() == 4, "an ocean ship should go straight through (%d steps)", (int)path.size());
    for (auto& p : path) CHECK(g.stepUnit(g.units[ship.id], p.x, p.y), "stuck in the canal");
    CHECK(g.units[ship.id].x == 23, "the ship did not come out at the other end");
    g.spawnUnit(o, caravel, 19, y);
    g.civs[c].techs[ID.tLaw] = 1;
    CHECK(g.moveCost(g.units.back(), 19, y, 20, y) < 0, "a foreign warship in our canal in peacetime");
    g.civs[c].war[o] = g.civs[o].war[c] = 1;
    CHECK(g.moveCost(g.units.back(), 19, y, 20, y) > 0, "war opens the canal");
    g.civs[c].war[o] = g.civs[o].war[c] = 0;
    CHECK(g.moveCost(g.units[ship.id], 20, y, 20, y - 1) < 0, "a ship left the canal onto land");
    g.spawnUnit(c, warband, 21, y - 1);
    int dx = g.dirTo(21, y - 1, 21, y) >= 0 ? 21 : 20;
    CHECK(g.moveCost(g.units.back(), 21, y - 1, dx, y) == MP + MP / 2, "crossing a canal on foot");
    // an inland place becomes a port
    CHECK(!g.isCoastal(21, y + 2) && !g.seaPort(21, y + 2) && !g.canBuild(ci, BK_UNIT, caravel), "an inland city is no port");
    for (auto& p : g.ring(21, y + 2, 1)) if (g.isCoastal(p.x, p.y) && !(p.x == 21 && p.y == y + 2)) { g.at(p.x, p.y).canal = 1; break; }
    CHECK(g.seaPort(21, y + 2), "a canal should make the city a port");
    techs[g_units[caravel].techId] = 1;
    CHECK(g.canBuild(ci, BK_UNIT, caravel), "the port cannot build ships");
    // the computer sees the short cut (the seas are otherwise a world apart)
    for (int x = 20; x <= 22; x++) g.at(x, y).canal = 0;
    for (auto& p : g.ring(21, y + 2, 3)) g.at(p.x, p.y).canal = 0;
    CHECK(!g.aiCanalPlan(ci).empty() && g.aiCanalPlan(ci).size() <= 3, "the computer missed the isthmus");
    g.at(20, y).canal = 1;
    std::string f = "canal_test.roc";
    CHECK(g.save(f), "saving");
    Game h;
    CHECK(h.load(f) && h.hasCanal(20, y) && !h.hasCanal(21, y), "canals lost in the save");
    std::remove(f.c_str());
    std::printf("canal tests: dug in %d turns\n", turns);
}

// The levels of difficulty: each no easier than the one before, and rivals never get anything for free.
static void levelTests() {
    for (int l = 0; l < LEVEL_COUNT; l++) {
        const LevelDef& d = g_levels[l];
        CHECK(d.rivalPct <= 0 && d.playerPct >= 0, "%s gives rivals something for free", d.name);
        if (l) {
            const LevelDef& b = g_levels[l - 1];
            CHECK(d.rivalPct >= b.rivalPct && d.playerPct <= b.playerPct && d.playerCombat <= b.playerCombat && d.playerHappy <= b.playerHappy && d.warPct >= b.warPct &&
                      d.skillLo + d.skillHi >= b.skillLo + b.skillHi, "%s is easier than %s", d.name, b.name);
        }
        Game g;
        GameSettings s;
        s.seed = 5;
        s.mapSize = 0;
        s.difficulty = l;
        g.newGame(s);
        int lo = 0, hi = 0;
        for (int c = FIRST_PRIMATE_CIV; c < (int)g.civs.size(); c++) {
            if (!g.isMajor(c)) continue;
            CHECK(g.civs[c].yieldBonusPct == (g.human(c) ? d.playerPct : d.rivalPct), "yields on %s", d.name);
            if (!g.human(c)) (g.civs[c].aiSkill == d.skillLo ? lo : hi)++;
        }
        CHECK(d.skillLo == d.skillHi ? hi == 0 : lo > 0 && hi > 0, "how rivals play on %s", d.name);
    }
    CHECK(g_levels[levelFromOld(0)].skillHi == 0 && g_levels[levelFromOld(1)].skillLo == 1 && g_levels[LEVEL_COUNT - 1].skillLo == 2 && levelFromOld(2) == LEVEL_COUNT - 1, "old levels");
}

int main(int argc, char** argv) {
    int games = argc > 1 ? std::atoi(argv[1]) : 3;
    int size = argc > 2 ? std::atoi(argv[2]) : 1;
    int speed = argc > 3 ? std::atoi(argv[3]) : 1;
    std::setvbuf(stdout, nullptr, _IONBF, 0);  // keep output if anything crashes
    initData();
    riverTests();
    canalTests();
    resourceTests();
    levelTests();
    councilTests();
    landTests();
    storesTests();
    for (int gi = 0; gi < games; gi++) {
        auto t0 = std::chrono::steady_clock::now();
        Game g;
        GameSettings s;
        s.seed = 1000 + gi * 77;
        s.mapSize = size;
        s.primate = gi % (int)g_primates.size();
        s.allAI = true;
        s.speed = speed;
        g.newGame(s);
        {
            int riv = 0, lake = 0, feat[F_COUNT] = {}, linked = 0;
            for (int i = 0; i < g.W * g.H; i++) {
                const Tile& t = g.tiles[i];
                if (g.hasRiver(i % g.W, i / g.W)) riv++;
                if (t.feature == F_LAKE) lake++;
                feat[t.feature]++;
                // river links are always mutual, and never run into a mountain
                for (int d = 0; d < 6; d++) {
                    if (!(t.river & (1 << d))) continue;
                    Pt p;
                    CHECK(g.neighborDir(i % g.W, i / g.W, d, p), "river runs off the map");
                    CHECK(g.at(p.x, p.y).river & (1 << ((d + 3) % 6)), "one-way river link");
                    CHECK(!g.at(p.x, p.y).mountain, "river into a mountain");
                    linked++;
                }
            }
            // every river reaches water
            for (int i = 0; i < g.W * g.H; i++) {
                if (!g.hasRiver(i % g.W, i / g.W)) continue;
                int cur = i, guard = 0;
                while (guard++ < 400 && !g.isWater(cur % g.W, cur / g.W)) {
                    int d = g.tiles[cur].riverOut;
                    Pt p;
                    if (d < 0 || !g.neighborDir(cur % g.W, cur / g.W, d, p)) break;
                    cur = g.idx(p.x, p.y);
                }
                CHECK(g.isWater(cur % g.W, cur / g.W), "river at %d,%d never reaches water", i % g.W, i / g.W);
            }
            std::printf("map: river tiles %d, lake tiles %d, floodplain %d marsh %d oasis %d volcano %d reef %d wonders %d\n", riv, lake, feat[F_FLOODPLAIN],
                        feat[F_MARSH], feat[F_OASIS], feat[F_VOLCANO], feat[F_REEF], (int)g.naturals.size());
        }
        int firstCity = -1, currencyTurn = -1, deciphTurn = -1, neoTurn = -1, speechTurn = -1, advTurn = -1;
        while (!g.gameOver && g.turn <= g.maxTurns + 1) {
            g.endTurn();
            invariants(g);
            if (firstCity < 0 && g.numCities(g.player) > 0) firstCity = g.turn;
            if (currencyTurn < 0 && g.hasGold(g.player)) currencyTurn = g.turn;
            if (neoTurn < 0 && g.hasTrait(g.player, TR_NEOCORTEX)) neoTurn = g.turn;
            if (speechTurn < 0 && g.hasTrait(g.player, TR_SPEECH)) speechTurn = g.turn;
            if (advTurn < 0 && g.hasTrait(g.player, TR_ADV_SPEECH)) advTurn = g.turn;
            if (deciphTurn < 0 && g.hasTech(g.player, ID.tDeciphering)) deciphTurn = g.turn;
            if (g.turn == PROLOGUE_TURNS + 1) CHECK(g.warHappened && !g.civs[CIV_HUMANS].alive, "war did not happen");
            if (g.turn % 50 == 0 || g.gameOver) {
                std::printf("game %d turn %3d %-28s |", gi, g.turn, g.dateString(g.turn).c_str());
                for (int c = FIRST_PRIMATE_CIV; c < (int)g.civs.size(); c++) {
                    auto& cv = g.civs[c];
                    int techs = 0, pop = 0, units = 0;
                    for (auto t : cv.techs) techs += t;
                    for (auto& ci : g.cities) if (ci.alive && ci.owner == c) pop += ci.pop;
                    for (auto& u : g.units) if (u.alive && u.owner == c) units++;
                    std::printf(" %.4s:%s c%d p%d t%d u%d r%d", cv.adjective.c_str(), cv.alive ? "" : "X", g.numCities(c), pop, techs, units, cv.ruinsExcavated);
                }
                int ferals = 0;
                for (auto& u : g.units) if (u.alive && u.owner == CIV_FERAL) ferals++;
                std::printf(" | ferals %d\n", ferals);
            }
            if (g.turn == 120 && gi == 0) {
                std::string path = (std::filesystem::temp_directory_path() / "roc_sim_test.roc").string();
                CHECK(g.save(path), "save failed: %s", path.c_str());
                Game h;
                bool loaded = h.load(path);
                CHECK(loaded, "load failed: %s", path.c_str());
                if (loaded) {
                    CHECK(h.turn == g.turn && h.units.size() == g.units.size() && h.cities.size() == g.cities.size(), "roundtrip mismatch");
                    CHECK(h.civs.size() == g.civs.size() && h.civs[3].techs == g.civs[3].techs && h.tiles.size() == g.tiles.size(), "roundtrip mismatch 2");
                    CHECK(h.rng.s == g.rng.s, "rng mismatch");
                    CHECK(h.civs[3].traits == g.civs[3].traits && h.civs[3].evoPool == g.civs[3].evoPool, "evolution not saved");
                }
                std::fflush(stdout);
            }
        }
        {
            int moods[4] = {}, lux = 0, nciv = 0, pop = 0, ncity = 0, wear = 0;
            for (int c = FIRST_PRIMATE_CIV; c < (int)g.civs.size(); c++) {
                if (!g.civs[c].alive || g.civs[c].minor) continue;
                nciv++;
                lux += g.luxuryCount(c);
                wear += g.civs[c].weariness;
            }
            for (auto& ci : g.cities)
                if (ci.alive && g.isMajor(ci.owner)) {
                    moods[g.moodOf(ci) + 2]++;
                    pop += ci.pop;
                    ncity++;
                    CHECK(ci.happy >= 0 && ci.unhappy >= 0, "negative mood parts");
                }
            std::printf("mood: unrest %d unhappy %d content %d celebrating %d; avg luxuries %.1f, avg city size %.1f, avg weariness %.0f\n", moods[0], moods[1],
                        moods[2], moods[3], nciv ? (double)lux / nciv : 0, ncity ? (double)pop / ncity : 0, nciv ? (double)wear / nciv : 0);
        }
        {
            int alive = 0, total = 0, allied = 0, friends = 0, quests = 0;
            for (int t = FIRST_PRIMATE_CIV; t < (int)g.civs.size(); t++) {
                if (g.isMajor(t)) { quests += g.civs[t].questsCompleted; continue; }
                total++;
                if (!g.civs[t].alive) continue;
                alive++;
                const Civ& tv = g.civs[t];
                CHECK(g.numCities(t) <= 1, "tribe with %d cities", g.numCities(t));
                if (tv.ally >= 0) {
                    allied++;
                    CHECK(g.isMajor(tv.ally) && tv.influence[tv.ally] >= TRIBE_ALLY - 1 && !tv.war[tv.ally], "bad tribe ally");
                }
                for (int m = FIRST_PRIMATE_CIV; m < (int)g.civs.size(); m++) if (g.isMajor(m) && g.tribeStatus(m, t) == TS_FRIEND) friends++;
            }
            std::printf("tribes: %d of %d alive, %d allied, %d friendships, %d quests completed\n", alive, total, allied, friends, quests);
        }
        {
            int born[GK_COUNT] = {}, settled = 0;
            for (int c = FIRST_PRIMATE_CIV; c < (int)g.civs.size(); c++)
                if (g.isMajor(c)) for (int k = 0; k < GK_COUNT; k++) born[k] += g.civs[c].greatBorn[k];
            for (auto& ci : g.cities) if (ci.alive) settled += ci.greatBonus.sci + ci.greatBonus.prod + ci.greatBonus.gold + ci.greatBonus.cult;
            std::printf("great: thinkers %d artisans %d merchants %d storytellers %d warleaders %d; settled yields %d; blue box at turn %d\n", born[0], born[1],
                        born[2], born[3], born[4], settled, g.cassandraTurn);
        }
        {
            int following = 0, cities = 0, maxPen = 0, miss = 0;
            for (auto& ci : g.cities) if (ci.alive) { cities++; if (ci.religion >= 0) following++; }
            for (int c = FIRST_PRIMATE_CIV; c < (int)g.civs.size(); c++)
                if (g.isMajor(c)) { maxPen = std::max(maxPen, g.civs[c].zealPenalty); miss += g.civs[c].missionariesBought; }
            std::printf("religion: %zu founded, %d of %d cities follow one, %d missionaries, highest zeal cost %d%%\n", g.religions.size(), following, cities, miss, maxPen);
        }
        int sailed = 0;
        for (auto& cv : g.civs) sailed += cv.riverSailed;
        std::printf("river: ship-turns on rivers %ld, river tiles sailed %d\n", riverShips, sailed);
        riverShips = 0;
        double secs = std::chrono::duration<double>(std::chrono::steady_clock::now() - t0).count();
        std::printf("== game %d over at turn %d: winner %s (%s). first city t%d (neocortex t%d, speech t%d, adv speech t%d), currency t%d, deciphering t%d. wars %d captures %d razes %d. %.1fs\n", gi, g.turn,
                    g.winner >= 0 ? g.civs[g.winner].name.c_str() : "-", g.victoryType.c_str(), firstCity, neoTurn, speechTurn, advTurn, currencyTurn, deciphTurn, g.statWars, g.statCaptures, g.statRazes, secs);
    }
    std::printf("%s (%d failures)\n", fails ? "FAILED" : "OK", fails);
    return fails ? 1 : 0;
}
