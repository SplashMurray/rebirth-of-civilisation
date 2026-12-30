// Rebirth of Civilisation - save games (simple versioned text format)
// SPDX-License-Identifier: MIT
// SAVE COMPATIBILITY - saves must keep loading in later versions. The rules:
//  1. Never remove, reorder or change the meaning of anything ioGame() reads or writes.
//  2. A new field goes at the end of its group, read only from saves new enough to have it:
//         if (a.since(41)) a.io(c.newThing);      // older saves keep the default
//     and SAVE_VERSION goes up by one. MIN_SAVE_VERSION stays where it is.
//  3. The data tables (units, buildings, techs, traditions, resources, improvements, traits, terrain...) are
//     append-only: new entries go at the END, so the indices stored in saves keep their meaning.
//     tests/savecompat.cpp checks this against tests/data/tables.txt, and loads every save in tests/data.
//  4. Per-table arrays are grown to the current table sizes after loading (fixupAfterLoad, which can also patch up
//     what an older save could not know - see the v41 grace stockpile there).
#include "Game.h"
#include <ctime>
#include <fstream>
#include <sstream>

namespace {
const int SAVE_VERSION = 48;  // 41: Civ.slavesBought, slavesSold; 42: Civ.homeX, homeY; 43: Civ.warPrep*, lastClash, Unit.routeX, routeY; 44: Unit.lon*, Civ.circledTurn, firstCircled; 45: Radiology moved to the Industrial era; 46: Tile.canal; 47: resources need their improvement (five new ones); 48: settings.difficulty counts the eight new levels
const int MIN_SAVE_VERSION = 40;  // the oldest saves this version can load (see the rules above)

struct Archive {
    bool writing;
    std::string buf;
    size_t pos = 0;
    bool ok = true;

    explicit Archive(bool w) : writing(w) {}

    long long readNum() {
        while (pos < buf.size() && (buf[pos] == ' ' || buf[pos] == '\n')) pos++;
        size_t start = pos;
        if (pos < buf.size() && buf[pos] == '-') pos++;
        while (pos < buf.size() && buf[pos] >= '0' && buf[pos] <= '9') pos++;
        if (start == pos) { ok = false; return 0; }
        return std::stoll(buf.substr(start, pos - start));
    }
    int version = 0;  // the save's version: when reading, an older save may lack newer fields
    bool since(int v) const { return writing || version >= v; }
    void num(long long& v) {
        if (writing) { buf += std::to_string(v); buf += ' '; }
        else v = readNum();
    }
    template <class T> void io(T& v) {
        long long x = (long long)v;
        num(x);
        if (!writing) v = (T)x;
    }
    void io(bool& v) {
        long long x = v ? 1 : 0;
        num(x);
        if (!writing) v = x != 0;
    }
    void io(uint64_t& v) {
        // store as two 32-bit halves to avoid sign issues
        long long hi = (long long)(v >> 32), lo = (long long)(v & 0xffffffffull);
        num(hi); num(lo);
        if (!writing) v = ((uint64_t)hi << 32) | (uint64_t)lo;
    }
    void io(std::string& s) {
        long long n = (long long)s.size();
        num(n);
        if (writing) { buf += s; buf += '\n'; }
        else {
            pos++;  // the single space written after the length
            if (n < 0 || pos + (size_t)n > buf.size()) { ok = false; return; }
            s = buf.substr(pos, (size_t)n);
            pos += (size_t)n;
        }
    }
    void io(Color& c) { io(c.r); io(c.g); io(c.b); }
    void io(TempPressure& t) { io(t.name); io(t.cat); io(t.value); io(t.turns); }
    void io(Agreement& ag) { io(ag.kind); io(ag.a); io(ag.b); io(ag.until); io(ag.value); }
    void io(HistEvent& e) { io(e.turn); io(e.kind); io(e.civ); io(e.other); io(e.x); io(e.y); io(e.text); }
    void io(HistCity& c) { io(c.id); io(c.owner); io(c.x); io(c.y); }
    void io(HistTurn& h) { io(h.turn); io(h.date); io(h.stats); io(h.tiles); io(h.cities); }
    template <class T> void io(std::vector<T>& v) {
        long long n = (long long)v.size();
        num(n);
        if (!writing) {
            if (n < 0 || n > 10000000) { ok = false; return; }
            v.resize((size_t)n);
        }
        for (auto& e : v) io(e);
    }
    void io(std::vector<uint8_t>& v) {
        // compact run-length encoding for big flag arrays
        long long n = (long long)v.size();
        num(n);
        if (writing) {
            size_t i = 0;
            while (i < v.size()) {
                size_t j = i;
                while (j < v.size() && v[j] == v[i] && j - i < 1000000) j++;
                long long val = v[i], run = (long long)(j - i);
                num(val); num(run);
                i = j;
            }
        } else {
            if (n < 0 || n > 10000000) { ok = false; return; }
            v.assign((size_t)n, 0);
            size_t i = 0;
            while (i < v.size() && ok) {
                long long val = readNum(), run = readNum();
                if (run <= 0) { ok = false; break; }
                for (long long k = 0; k < run && i < v.size(); k++) v[i++] = (uint8_t)val;
            }
        }
    }
};

void ioYields(Archive& a, Yields& y) { a.io(y.food); a.io(y.prod); a.io(y.sci); a.io(y.cult); a.io(y.gold); a.io(y.faith); }

void ioGame(Archive& a, Game& g) {
    a.io(g.W); a.io(g.H); a.io(g.turn); a.io(g.player);
    a.io(g.rng.s);
    a.io(g.settings.primate); a.io(g.settings.mapSize); a.io(g.settings.difficulty); a.io(g.settings.seed); a.io(g.settings.allAI); a.io(g.settings.speed); a.io(g.settings.tutorial); a.io(g.settings.mapType); a.io(g.settings.seaLevel); a.io(g.settings.hotseat); a.io(g.settings.turnTimer); a.io(g.settings.rivals); a.io(g.settings.tribes); a.io(g.settings.victories);
    { long long nn = (long long)g.settings.playerNames.size(); a.num(nn); if (!a.writing) g.settings.playerNames.assign((size_t)std::max(0LL, nn), std::string()); for (auto& s : g.settings.playerNames) a.io(s); } a.io(g.tutorialStep); a.io(g.cassandraTurn); a.io(g.cassandraPlan); a.io(g.cassandraX); a.io(g.cassandraY);
    a.io(g.speedPct); a.io(g.costPct); a.io(g.maxTurns); a.io(g.yearAF);
    a.io(g.warHappened); a.io(g.gameOver); a.io(g.winner); a.io(g.victoryType);
    // tiles
    long long nt = (long long)g.tiles.size();
    a.num(nt);
    if (!a.writing) g.tiles.assign((size_t)std::max(0LL, nt), Tile());
    for (auto& t : g.tiles) {
        a.io(t.terrain); a.io(t.veg); a.io(t.hills); a.io(t.mountain); a.io(t.res); a.io(t.imp);
        a.io(t.owner); a.io(t.city); a.io(t.ruin); a.io(t.ruinDone); a.io(t.site); a.io(t.fallout); a.io(t.foraged); a.io(t.road);
        a.io(t.river); a.io(t.riverOut); a.io(t.riverSize); a.io(t.feature); a.io(t.natural);
        if (a.since(46)) a.io(t.canal);
    }
    long long ns = (long long)g.sites.size();
    a.num(ns);
    if (!a.writing) g.sites.assign((size_t)std::max(0LL, ns), HumanSite());
    for (auto& s : g.sites) { a.io(s.name); a.io(s.x); a.io(s.y); a.io(s.type); a.io(s.population); }
    a.io(g.wonderCity);
    long long nn = (long long)g.naturals.size();
    a.num(nn);
    if (!a.writing) g.naturals.assign((size_t)std::max(0LL, nn), NaturalSite());
    for (auto& n : g.naturals) { a.io(n.type); a.io(n.x); a.io(n.y); a.io(n.found); }
    long long nc = (long long)g.civs.size();
    a.num(nc);
    if (!a.writing) g.civs.assign((size_t)std::max(0LL, nc), Civ());
    for (auto& c : g.civs) {
        a.io(c.id); a.io(c.primate); a.io(c.player); a.io(c.alive); a.io(c.humans); a.io(c.feral);
        a.io(c.name); a.io(c.leader); a.io(c.adjective); a.io(c.color);
        a.io(c.techs); a.io(c.techProgress); a.io(c.research); a.io(c.goal); a.io(c.scienceBank);
        a.io(c.sciencePerTurn); a.io(c.culturePerTurn); a.io(c.goldPerTurn);
        a.io(c.culture); a.io(c.cultureTotal); a.io(c.gold);
        a.io(c.policies); a.io(c.policiesAdopted);
        a.io(c.explored); a.io(c.visible); a.io(c.war); a.io(c.met); a.io(c.warSince);
        a.io(c.capital); a.io(c.ruinsExcavated); a.io(c.nameIdx); a.io(c.yieldBonusPct);
        a.io(c.traits); a.io(c.evoGoal); a.io(c.evoPool); a.io(c.evoRate); a.io(c.battles);
        a.io(c.tempPressures); a.io(c.lastDisaster); a.io(c.aiSkill);
        a.io(c.grievance); a.io(c.goodwill); a.io(c.peaceUntil); a.io(c.denouncedUntil); a.io(c.lastOffer); a.io(c.embargo); a.io(c.dealsMade); a.io(c.backstabs); a.io(c.conduct); a.io(c.genocides); a.io(c.lastGenocide); a.io(c.lessons);
        a.io(c.palace); a.io(c.palaceFavours); a.io(c.palaceEra); a.io(c.palacePopStep); a.io(c.palaceWonders); a.io(c.palaceCaps); a.io(c.palaceBuilt);
        a.io(c.warheads); a.io(c.nukesLaunched); a.io(c.timesNuked); a.io(c.citiesCaptured); a.io(c.citiesLost); a.io(c.bandSplits);
        a.io(c.disastersSuffered); a.io(c.warsDeclared); a.io(c.falloutCleaned); a.io(c.maxBand); a.io(c.shipsSunk); a.io(c.unitsUpgraded); a.io(c.unitsFerried); a.io(c.promotions);
        a.io(c.routesMade); a.io(c.routesPlundered); a.io(c.bestRoad); a.io(c.naturalsFound); a.io(c.riverSailed); a.io(c.weariness); a.io(c.mostCelebrating); a.io(c.mostLuxuries);
        a.io(c.minor); a.io(c.tribe); a.io(c.influence); a.io(c.ally); a.io(c.allySince); a.io(c.questKind); a.io(c.questTarget); a.io(c.questUntil);
        a.io(c.questDone); a.io(c.lastUnitGift); a.io(c.firstMet); a.io(c.tribeFoodCapital); a.io(c.tribeFoodAll); a.io(c.questsCompleted); a.io(c.mostAllies);
        for (int k = 0; k < GK_COUNT; k++) { a.io(c.greatPts[k]); a.io(c.greatBorn[k]); }
        a.io(c.festivalUntil); a.io(c.preservation); a.io(c.metCassandra); a.io(c.greatEarned); a.io(c.patronBought[0]); a.io(c.patronBought[1]);
        a.io(c.faith); a.io(c.faithPerTurn); a.io(c.faithTotal); a.io(c.sciRawPerTurn); a.io(c.zeal); a.io(c.zealPenalty); a.io(c.founded);
        a.io(c.missionariesBought); a.io(c.festivalsHeld); a.io(c.lastAggression); a.io(c.termsAsChair); a.io(c.playerName);
        if (a.since(41)) { a.io(c.slavesBought); a.io(c.slavesSold); }
        if (a.since(42)) { a.io(c.homeX); a.io(c.homeY); }
        if (a.since(43)) { a.io(c.warPrep); a.io(c.warPrepCity); a.io(c.warPrepSince); a.io(c.warPrepX); a.io(c.warPrepY); a.io(c.warPrepSeen); a.io(c.lastClash); }
        if (a.since(44)) a.io(c.circledTurn);
    }
    if (!a.writing) g.allyResTurn = -1;
    long long nu = (long long)g.units.size();
    a.num(nu);
    if (!a.writing) g.units.assign((size_t)std::max(0LL, nu), Unit());
    for (auto& u : g.units) {
        a.io(u.id); a.io(u.type); a.io(u.owner); a.io(u.x); a.io(u.y); a.io(u.hp); a.io(u.moves);
        a.io(u.order); a.io(u.gx); a.io(u.gy); a.io(u.work); a.io(u.buildImp); a.io(u.fortTurns); a.io(u.autoMode);
        a.io(u.acted); a.io(u.attacked); a.io(u.alive); a.io(u.band); a.io(u.bandFood); a.io(u.name); a.io(u.rallyUntil); a.io(u.xp); a.io(u.promos); a.io(u.carrier); a.io(u.ferryX); a.io(u.ferryY); a.io(u.religion); a.io(u.interceptTurn);
        if (a.since(43)) { a.io(u.routeX); a.io(u.routeY); }
        if (a.since(44)) { a.io(u.lon); a.io(u.lonMin); a.io(u.lonMax); }
    }
    long long ncity = (long long)g.cities.size();
    a.num(ncity);
    if (!a.writing) g.cities.assign((size_t)std::max(0LL, ncity), City());
    for (auto& c : g.cities) {
        a.io(c.id); a.io(c.name); a.io(c.owner); a.io(c.origOwner); a.io(c.capital); a.io(c.origCapital);
        a.io(c.x); a.io(c.y); a.io(c.pop); a.io(c.food); a.io(c.prod); a.io(c.buildKind); a.io(c.buildId);
        a.io(c.has); a.io(c.borderCulture); a.io(c.claims); a.io(c.hp); a.io(c.alive); a.io(c.founded);
        ioYields(a, c.yields); a.io(c.foodSurplus); a.io(c.worked); a.io(c.droughtTurns); a.io(c.happy); a.io(c.unhappy); a.io(c.moodWas); ioYields(a, c.greatBonus);
        a.io(c.religion); a.io(c.pressure);
        a.io(c.rule); a.io(c.ruleUntil); a.io(c.conqueredFrom); a.io(c.capturedPop); a.io(c.fate); a.io(c.fateOpen); a.io(c.walls); a.io(c.lastHit); a.io(c.strikeTurn); a.io(c.queue);
    }
    long long nrel = (long long)g.religions.size();
    a.num(nrel);
    if (!a.writing) g.religions.assign((size_t)std::max(0LL, nrel), Religion());
    for (auto& r : g.religions) { a.io(r.name); a.io(r.founder); a.io(r.holyCity); a.io(r.founded); a.io(r.nameIdx); a.io(r.enhanced); a.io(r.beliefs); a.io(r.followers); }
    long long nl = (long long)g.log.size();
    a.num(nl);
    if (!a.writing) g.log.assign((size_t)std::max(0LL, nl), Notification());
    for (auto& n : g.log) { a.io(n.turn); a.io(n.text); a.io(n.x); a.io(n.y); if (!a.writing) n.cat = classifyNote(n.text); }
    a.io(g.agreements);
    a.io(g.history); a.io(g.histEvents); a.io(g.histOwner); a.io(g.histCityOwner);
    long long nr = (long long)g.routes.size();
    a.num(nr);
    if (!a.writing) g.routes.assign((size_t)std::max(0LL, nr), TradeRoute());
    for (auto& r : g.routes) { a.io(r.owner); a.io(r.from); a.io(r.to); a.io(r.start); a.io(r.until); a.io(r.sea); a.io(r.path); }
    // the World Council
    Council& k = g.council;
    a.io(k.formed); a.io(k.founded); a.io(k.founder); a.io(k.chair); a.io(k.termStart); a.io(k.nextSession); a.io(k.electionNext); a.io(k.sessions);
    a.io(k.ballot); a.io(k.abuse); a.io(k.powersUsed); a.io(k.lastElection);
    long long na = (long long)k.agenda.size();
    a.num(na);
    if (!a.writing) k.agenda.assign((size_t)std::max(0LL, na), Proposal());
    for (auto& p : k.agenda) { a.io(p.kind); a.io(p.t1); a.io(p.t2); a.io(p.proposer); a.io(p.votes); }
    long long nact = (long long)k.active.size();
    a.num(nact);
    if (!a.writing) k.active.assign((size_t)std::max(0LL, nact), ActiveResolution());
    for (auto& r : k.active) { a.io(r.kind); a.io(r.t1); a.io(r.t2); a.io(r.until); }
    long long nres = (long long)k.lastResults.size();
    a.num(nres);
    if (!a.writing) k.lastResults.assign((size_t)std::max(0LL, nres), std::string());
    for (auto& s : k.lastResults) a.io(s);
    // pop-ups, proposals and each hotseat player's messages waiting for their turn
    auto ioPopups = [&](std::vector<Popup>& v) {
        long long n = (long long)v.size();
        a.num(n);
        if (!a.writing) v.assign((size_t)std::max(0LL, n), Popup());
        for (auto& p : v) { a.io(p.kind); a.io(p.title); a.io(p.body); a.io(p.x); a.io(p.y); a.io(p.deal); }
    };
    auto ioLog = [&](std::vector<Notification>& v) {
        long long n = (long long)v.size();
        a.num(n);
        if (!a.writing) v.assign((size_t)std::max(0LL, n), Notification());
        for (auto& x : v) { a.io(x.turn); a.io(x.text); a.io(x.x); a.io(x.y); if (!a.writing) x.cat = classifyNote(x.text); }
    };
    ioPopups(g.popups);
    if (a.writing) {
        size_t m = std::max(g.heldLog.size(), g.heldPopups.size());
        g.heldLog.resize(m);
        g.heldPopups.resize(m);
    }
    long long nh = (long long)g.heldLog.size();
    a.num(nh);
    if (!a.writing) { g.heldLog.assign((size_t)std::max(0LL, nh), {}); g.heldPopups.assign((size_t)std::max(0LL, nh), {}); }
    for (long long i = 0; i < nh; i++) {
        ioLog(g.heldLog[(size_t)i]);
        ioPopups(g.heldPopups[(size_t)i]);
    }
    long long no = (long long)g.offers.size();
    a.num(no);
    if (!a.writing) g.offers.assign((size_t)std::max(0LL, no), Deal());
    for (auto& d : g.offers) {
        a.io(d.a); a.io(d.b); a.io(d.demand);
        long long ni = (long long)d.items.size();
        a.num(ni);
        if (!a.writing) d.items.assign((size_t)std::max(0LL, ni), DealItem());
        for (auto& it : d.items) { a.io(it.kind); a.io(it.from); a.io(it.value); }
    }
    if (a.since(44)) a.io(g.firstCircled);
}
}  // namespace

bool Game::save(const std::string& path) const {
    Archive a(true);
    a.buf = "REBIRTH-OF-CIVILISATION ";
    a.version = SAVE_VERSION;
    long long v = SAVE_VERSION;
    a.num(v);
    std::string sum = saveSummary();  // read by the load screen without loading the game
    a.io(sum);
    ioGame(a, const_cast<Game&>(*this));
    std::ofstream f(path, std::ios::binary);
    if (!f) return false;
    f << a.buf;
    return (bool)f;
}

bool Game::load(const std::string& path) {
    std::ifstream f(path, std::ios::binary);
    if (!f) return false;
    std::stringstream ss;
    ss << f.rdbuf();
    Archive a(false);
    a.buf = ss.str();
    const std::string magic = "REBIRTH-OF-CIVILISATION ";
    if (a.buf.compare(0, magic.size(), magic) != 0) return false;
    a.pos = magic.size();
    long long v = 0;
    a.num(v);
    if (v < MIN_SAVE_VERSION || v > SAVE_VERSION) return false;
    a.version = (int)v;
    std::string sum;
    a.io(sum);
    initData();
    Game tmp;
    ioGame(a, tmp);
    if (!a.ok || tmp.W <= 0 || (int)tmp.tiles.size() != tmp.W * tmp.H) return false;
    *this = tmp;
    fixupAfterLoad(a.version);
    resDirty = true;
    for (size_t c = 0; c < civs.size(); c++) refreshTraitFx((int)c);
    nukeAnimPending = false;
    for (auto& c : cities) if (c.alive) computeCity(c);
    return true;
}

// One line about the game, kept at the front of each save for the load screen:
// time saved | leader | species | turn | date | difficulty | map size | humans
std::string Game::saveSummary() const {
    const Civ& me = civs[player];
    return std::to_string((long long)std::time(nullptr)) + "|" + me.leader + "|" + me.name + "|" + std::to_string(turn) + "|" + shortDate() + "|" +
           std::to_string(settings.difficulty) + "|" + std::to_string(settings.mapSize) + "|" + std::to_string(1 + (int)settings.hotseat.size());
}

bool Game::peekSave(const std::string& path, int& version, std::string& summary) {
    version = -1;
    summary.clear();
    std::ifstream f(path, std::ios::binary);
    if (!f) return false;
    std::string head(4096, '\0');
    f.read(&head[0], (std::streamsize)head.size());
    head.resize((size_t)f.gcount());
    const std::string magic = "REBIRTH-OF-CIVILISATION ";
    if (head.compare(0, magic.size(), magic) != 0) return false;
    Archive a(false);
    a.buf = head;
    a.pos = magic.size();
    long long v = 0;
    a.num(v);
    version = (int)v;
    if (v >= 40) a.io(summary);  // older saves had no summary
    return true;
}

int Game::saveVersion() { return SAVE_VERSION; }

// A save from before a building, technology, tradition or trait was added has shorter per-table arrays:
// grow them to today's tables (rule 4 above).
void Game::fixupAfterLoad(int version) {
    wonderCity.resize(g_buildings.size(), -1);
    for (auto& c : cities) c.has.resize(g_buildings.size(), 0);
    for (auto& cv : civs) {
        cv.techs.resize(g_techs.size(), 0);
        cv.techProgress.resize(g_techs.size(), 0);
        cv.policies.resize(g_policies.size(), 0);
        cv.traits.resize(g_traits.size(), 0);
        if (cv.palace.size() != PAL_COUNT) cv.palace.resize(PAL_COUNT, 0);
    }
    if (version < 48) settings.difficulty = levelFromOld(settings.difficulty);
    if (version < 47) {  // resources used to need nothing: give everyone the improvements they would have built
        for (int i = 0; i < (int)tiles.size(); i++) {
            Tile& t = tiles[i];
            if (t.owner < FIRST_PRIMATE_CIV || t.owner >= (int)civs.size() || t.city < 0 || t.fallout >= 2 || t.mountain || t.site >= 0) continue;
            int want = neededImp(t.owner, i % W, i / W);
            if (want == IMP_NONE || !hasTech(t.owner, g_improvements[want].techId)) continue;
            t.imp = (uint8_t)want;
            if (want == IMP_FARM) t.veg = V_NONE;
            if ((want == IMP_FARM || want == IMP_MINE) && t.feature == F_MARSH) t.feature = F_NONE;
        }
        for (auto& u : units) {  // work begun on something else there stops
            if (!u.alive || u.order != ORD_BUILD || u.buildImp == IMP_ROAD) continue;
            std::vector<int> o = buildOptions(u);
            if (std::find(o.begin(), o.end(), u.buildImp) == o.end()) u.order = ORD_NONE;
        }
        markResourcesDirty();
    }
    if (version < 45) {  // Radiology moved from Reclamation to the end of the Industrial era: those who knew it early get another discovery for it
        int elec = techIndex("Electricity");
        for (int c = 0; c < (int)civs.size(); c++) {
            Civ& cv = civs[c];
            if (cv.techs[ID.tRadiology] && !cv.techs[elec]) {
                cv.techs[ID.tRadiology] = 0;
                for (const char* n : {"Sanitation", "Banking", "Gunpowder", "Scientific Method", "Steam Power", "Astronomy", "Fortification", "Printing", "Oaths of Fealty", "Guilds"}) {
                    int t = techIndex(n);
                    if (!canResearch(c, t)) continue;
                    cv.techs[t] = 1;
                    break;
                }
            }
            if (cv.research >= 0 && !canResearch(c, cv.research)) cv.research = -1;
        }
    }
    if (version < 43) {  // techs added in 0.57: a people already past their era is taken to know them
        for (int c = 0; c < (int)civs.size(); c++) {
            int e = era(c);
            for (bool more = true; more;) {
                more = false;
                for (size_t t = 51; t < g_techs.size(); t++) {
                    if (civs[c].techs[t] || g_techs[t].era >= e) continue;
                    bool ok = true;
                    for (int p : g_techs[t].prereqs) if (!civs[c].techs[p]) ok = false;
                    if (ok) { civs[c].techs[t] = 1; more = true; }
                }
            }
        }
    }
    if (version < 41)  // armies were free before 0.42: a stockpile of 20 turns' upkeep, so nobody is disbanded on the first turn
        for (int c = FIRST_PRIMATE_CIV; c < (int)civs.size(); c++)
            if (civs[c].alive && !civs[c].minor) civs[c].gold += 20 * unitUpkeep(c);
    if (version == 41)  // before 0.46, a people without a Food Cache paid no upkeep: the same grace
        for (int c = FIRST_PRIMATE_CIV; c < (int)civs.size(); c++)
            if (civs[c].alive && !civs[c].minor && !hasGold(c) && !hasCache(c)) civs[c].gold += 20 * unitUpkeep(c);
}
bool Game::canLoadVersion(int v) { return v >= MIN_SAVE_VERSION && v <= SAVE_VERSION; }
