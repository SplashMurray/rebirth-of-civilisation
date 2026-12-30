// Rebirth of Civilisation - computer opponents
// SPDX-License-Identifier: MIT
#include "Game.h"

namespace {
bool isTierTech(int t) {
    for (int k = 0; k < RUIN_TIERS; k++) if (g_ruinTierTech[k] == t) return true;
    return false;
}
}  // namespace

int Game::aiSiteScore(int c, int x, int y) const {
    if (!canFoundAt(c, x, y)) return -1;
    if (!warHappened)
        for (auto& s : sites) if (dist(s.x, s.y, x, y) <= 4) return -1;
    int s = 0;
    // keep out of other species' way: don't settle on top of a rival band or crowd a rival city
    for (auto& u : units) {
        if (!u.alive || u.owner == c || u.owner < FIRST_PRIMATE_CIV || g_units[u.type].cls != UnitClass::Band) continue;
        int d = dist(u.x, u.y, x, y);
        if (d <= 2) return -1;
        if (d <= 5) s -= 8 * (6 - d);
    }
    for (auto& ci : cities)
        if (ci.alive && ci.owner != c) {
            int d = dist(ci.x, ci.y, x, y);
            if (d <= 5) s -= 6 * (6 - d);
        }
    bool coast = false;
    for (auto& p : ring(x, y, 2)) {
        const Tile& t = at(p.x, p.y);
        if (t.owner >= 0 && t.owner != c) continue;
        Yields y0 = tileYields(c, p.x, p.y);
        int w = (dist(x, y, p.x, p.y) <= 1) ? 3 : 2;
        s += (y0.food * 3 + y0.prod * 2 + y0.gold + y0.sci * 2) * w / 2;
        if (t.res) s += 4;
        if (t.res && g_resources[t.res].kind == RK_LUXURY && resourceVisible(c, p.x, p.y) && !hasResource(c, t.res)) s += 8;  // a new luxury
        if (t.fallout) s -= 2;
        if (t.ruin && warHappened) s += 3;
        if (t.terrain == T_COAST && dist(x, y, p.x, p.y) == 1) coast = true;
    }
    if (coast) s += 4;
    if (freshWater(x, y)) s += 6;  // +1 food in the centre, and river cities are ports
    if (at(x, y).hills) s += 3;
    return s;
}

// Hard and Expert: judge each technology by what it does for this civilisation right now.
double Game::aiTechValue(int c, int t) const {
    const Civ& cv = civs[c];
    int nc = numCities(c);
    bool war = false;
    for (int o = FIRST_PRIMATE_CIV; o < (int)civs.size(); o++) if (cv.war[o] && civs[o].alive) war = true;
    double v = 6;
    for (auto& b : g_buildings) {
        if (b.techId != t || b.special == BSpecial::Victory) continue;
        double bv = b.flat.food * 3 + b.flat.prod * 3 + b.flat.sci * 4 + b.flat.cult * 2 + b.flat.gold * 1.5 +
                    (b.pct.food + b.pct.prod + b.pct.sci * 1.4 + b.pct.cult * 0.7 + b.pct.gold * 0.5) / 4.0 + b.defense * (war ? 0.6 : 0.15);
        v += b.wonder ? bv * 0.6 : bv * std::max(1, nc) * 0.6;
    }
    int bestStr = 0;
    for (int u : availableUnits(c)) bestStr = std::max(bestStr, std::max(g_units[u].str, g_units[u].rstr));
    for (auto& u : g_units)
        if (u.techId == t && u.military() && (u.primate == -1 || u.primate == cv.primate) && std::max(u.str, u.rstr) > bestStr)
            v += (std::max(u.str, u.rstr) - bestStr) * (war ? 2.0 : 0.6);
    for (auto& im : g_improvements) if (im.techId == t && !im.name.empty()) v += 4 + nc;
    for (auto& r : g_resources) if (r.revealTechId == t && !r.name.empty()) v += r.kind == RK_STRATEGIC ? 4 : 2;
    for (auto& p : g_policies) if (p.techId == t) v += 6;
    for (int k = 0; k < RUIN_TIERS; k++) {
        if (g_ruinTierTech[k] != t || !warHappened) continue;
        int ruins = 0;
        for (auto& s : sites) {
            const Tile& tl = at(s.x, s.y);
            if ((g_ruins[tl.ruin].tierMask & (1 << k)) && !(tl.ruinDone & (1 << k)) && (tl.owner == c || tl.owner < 0)) {
                for (auto& ci : cities) if (ci.alive && ci.owner == c && dist(ci.x, ci.y, s.x, s.y) <= 8) { ruins++; break; }
            }
        }
        v += ruins * 6;
    }
    if (t == ID.tCultivation && nc == 0) v += 200;                 // the end of wandering
    if ((t == ID.tForaging || t == ID.tCooking) && nc == 0) v += 25;  // feeds the bands
    if (t == ID.tCurrency) v += 20;
    if (t == ID.tLaw) v += 15;
    v += aiSeafaringValue(c, t);
    {  // the first warplanes: a new way to fight
        bool unlocksAir = false, haveAir = false;
        for (auto& u : g_units) if (u.techId == t && u.air() && hasNeeds(c, u.needs)) unlocksAir = true;
        for (int u : availableUnits(c)) if (g_units[u].air()) haveAir = true;
        if (unlocksAir && !haveAir) v += war ? 40 : 22;
    }
    // in the later eras, everything on the road to Rebirth matters most
    if (era(c) >= 6 && aiOnRebirthPath(t)) v *= skillOf(c) >= 3 ? 1.4 : 1.2;
    if (t == ID.tRebirth) v *= 4;
    return v;
}

bool Game::aiOnRebirthPath(int t) const {
    static std::vector<int> path;
    if (path.empty()) {
        path.assign(g_techs.size(), 0);
        std::vector<int> stack = {ID.tRebirth};
        for (size_t k = 0; k < g_techs.size(); k++) if (g_techs[k].era <= g_techs[ID.tRebirth].era - 2) stack.push_back((int)k);  // the gate of eras
        while (!stack.empty()) {
            int x = stack.back();
            stack.pop_back();
            if (x < 0 || path[x]) continue;
            path[x] = 1;
            for (int p : g_techs[x].prereqs) stack.push_back(p);
        }
    }
    return t >= 0 && t < (int)path.size() && path[t];
}

void Game::aiResearch(int c) {
    Civ& cv = civs[c];
    if (cv.research >= 0) return;
    int sk = skillOf(c);
    if (sk == 0) {  // Easy: no plan at all
        std::vector<int> ok;
        for (size_t t = 0; t < g_techs.size(); t++) if (canResearch(c, (int)t)) ok.push_back((int)t);
        if (!ok.empty()) setResearch(c, ok[rng.range((int)ok.size())]);
        return;
    }
    if (sk >= 2) {
        int best = -1;
        double bestV = -1;
        for (size_t t = 0; t < g_techs.size(); t++) {
            if (!canResearch(c, (int)t)) continue;
            double v = aiTechValue(c, (int)t) * 1000.0 / techCost((int)t);
            // also count what this opens up next
            for (size_t n = 0; n < g_techs.size(); n++)
                for (int p : g_techs[n].prereqs)
                    if (p == (int)t && !civs[c].techs[n]) v += aiTechValue(c, (int)n) * 150.0 / techCost((int)n);
            if (g_techs[t].era < era(c)) v *= 1.0 + 0.35 * (era(c) - g_techs[t].era);  // the next era waits for these
            v *= sk >= 3 ? 1.0 + 0.04 * rng.unit() : 0.9 + 0.2 * rng.unit();
            if (v > bestV) { bestV = v; best = (int)t; }
        }
        if (best >= 0) setResearch(c, best);
        return;
    }
    bool war = false;
    for (int o = FIRST_PRIMATE_CIV; o < (int)civs.size(); o++) if (cv.war[o]) war = true;
    int best = -1;
    double bestS = 1e18;
    for (size_t t = 0; t < g_techs.size(); t++) {
        if (!canResearch(c, (int)t)) continue;
        double s = techCost(t) * (0.75 + 0.5 * rng.unit());
        if (isTierTech((int)t)) s *= 0.6;
        if ((int)t == ID.tCurrency) s *= 0.7;
        if ((int)t == ID.tRebirth) s *= 0.3;
        if ((int)t == ID.tCultivation && numCities(c) == 0) s *= 0.2;  // the road to settling down
        if ((int)t == ID.tForaging && numCities(c) == 0) s *= 0.6;
        if (aiSeafaringValue(c, (int)t) > 0) s *= 0.65;  // boats to see what lies across the water
        bool mil = false;
        for (auto& u : g_units) if (u.techId == (int)t && u.military() && u.primate != -2) mil = true;
        if (mil && war) s *= 0.7;
        if (s < bestS) { bestS = s; best = (int)t; }
    }
    if (best >= 0) setResearch(c, best);
}

void Game::aiDiplomacy(int c) {
    Civ& cv = civs[c];
    const PrimateDef* pd = primate(c);
    int aggr = pd ? pd->aggression : 5;
    int myPow = militaryPower(c) + 1;
    int wars = 0;
    for (int o = FIRST_PRIMATE_CIV; o < (int)civs.size(); o++) if (cv.war[o] && civs[o].alive) wars++;
    aiPrepTurn(c);
    for (int o = FIRST_PRIMATE_CIV; o < (int)civs.size(); o++) {
        if (o == c || !civs[o].alive || !cv.met[o]) continue;
        int theirPow = militaryPower(o) + 1;
        int sk = skillOf(c);
        if (cv.war[o]) {
            int len = turn - cv.warSince[o];
            if (human(o) || o == player) continue;
            if (idleWar(c, o) > dur(12)) { if (proposePeace(c, o)) continue; }  // a war nobody is fighting
            if (sk == 0 && len > dur(8) && (myPow < theirPow * 1.2 || rng.chance(0.15))) proposePeace(c, o);
            else if (sk == 1 && len > dur(12) && (myPow < theirPow || rng.chance(0.08))) aiPeaceTalks(c, o);
            else if (sk >= 2) {
                bool planned = c < (int)aiPlans.size() && aiPlans[c].target >= 0 && cities[aiPlans[c].target].owner == o;
                if ((len > dur(6) && myPow * 10 < theirPow * 9) || (len > dur(15) && !planned) || (len > dur(30) && rng.chance(0.1)))
                    aiPeaceTalks(c, o);
            }
            continue;
        }
        if (civs[o].minor) continue;  // tribes are handled in aiTribes
        if (turn < dur(25) || wars > 0 || cv.warPrep >= 0 || turn - cv.warPrepSince < dur(45)) continue;
        if (turn - cv.warSince[o] < dur(30)) continue;  // recent peace
        bool weary = false;  // a war with anyone, begun or ended lately
        for (int x = FIRST_PRIMATE_CIV; x < (int)civs.size(); x++) if (x != c && isMajor(x) && cv.warSince[x] > 0 && turn - cv.warSince[x] < dur(20)) weary = true;
        if (weary) continue;
        int since = turn;  // a people only just settled is left to find its feet
        for (auto& b : cities) if (b.origOwner == o) since = std::min(since, b.founded);
        if (turn - since < dur(35)) continue;
        if (!canDeclareWar(c, o)) continue;              // peace treaty
        // proximity
        int closest = 99;
        for (auto& a : cities) {
            if (!a.alive || a.owner != c) continue;
            for (auto& b : cities) if (b.alive && b.owner == o) closest = std::min(closest, dist(a.x, a.y, b.x, b.y));
        }
        if (closest > 12) continue;
        double chance = 0;
        int mil = 0;
        for (auto& u : units) if (u.alive && u.owner == c && g_units[u.type].landMilitary() && g_units[u.type].cls != UnitClass::Recon) mil++;
        bool busy = false, freshWar = false;  // the target is already fighting someone else; that war has only just begun
        for (int q = FIRST_PRIMATE_CIV; q < (int)civs.size(); q++)
            if (q != c && isMajor(q) && civs[o].war[q] && civs[q].alive) { busy = true; if (turn - civs[o].warSince[q] < dur(15)) freshWar = true; }
        if (sk == 0) {
            chance = myPow > theirPow * 1.3 ? aggr * 0.002 : 0;
        } else if (sk >= 2) {
            // only start wars that can be won: clearly stronger, an army to hand, and the enemy nearby
            double need = sk >= 3 ? 1.35 : 1.5;
            if (busy) need -= 0.2;
            if (casusBelli(c, o) != CB_NONE || opinion(c, o) <= -20) need -= 0.1;  // an old score to settle
            if (closest > 12 || mil < 3 + numCities(c) || myPow < theirPow * need) chance = 0;
            else chance = aggr * (sk >= 3 ? 0.010 : 0.007);
        } else if (myPow > theirPow * 1.15 && mil >= 2 + numCities(c) / 2)  // normal: stronger, and with an army to send
            chance = aggr * (myPow > theirPow * 1.5 ? 0.005 : 0.003);
        // opinion: friends are (almost) never attacked, the hated much more readily
        int op = opinion(c, o);
        bool sworn = hasAgreement(AG_FRIENDSHIP, c, o) || hasAgreement(AG_DEFENSIVE, c, o);
        if (sworn) chance *= (pd && pd->loyalty <= 2) ? 0.05 : 0.0;
        else chance *= op <= -30 ? 2.0 : op < -8 ? 1.3 : op < 12 ? 1.0 : op < 30 ? 0.3 : 0.08;
        // a just cause makes a war likelier - above all to take back our own cities; the peaceable want one
        int cb = casusBelli(c, o);
        if (cb == CB_RECLAIM) chance *= 2.5;
        else if (cb != CB_NONE) chance *= 1.5;
        else {
            if (aggr <= 4) chance *= 0.4;
            if (sk >= 2 && cv.conduct > 40) chance *= 0.6;  // already feared: think twice
        }
        // never pick a fight that would bring a defensive pact down on us from a stronger partner
        if (sk >= 1) {
            int theirs = 0;  // all of their partners together
            for (auto& ag : agreements)
                if (ag.kind == AG_DEFENSIVE && ag.until > turn && (ag.a == o || ag.b == o)) {
                    int x = ag.a == o ? ag.b : ag.a;
                    if (x != c && civs[x].alive && !hasAgreement(AG_DEFENSIVE, c, x)) theirs += militaryPower(x);
                }
            if (theirs > 0 && theirs + theirPow > myPow) chance *= theirs + theirPow > myPow * 3 / 2 ? 0.03 : 0.2;
        }
        if (busy && cb != CB_RECLAIM) chance *= sk >= 2 ? 0.4 : 0.1;  // no piling on: one war at a time is trouble enough for anyone
        if (freshWar && cb != CB_RECLAIM) chance = 0;
        if (cv.goldPerTurn < 0) chance *= 0.3;  // an army the treasury cannot feed is in no state to march
        if (human(o)) chance *= level().warPct / 100.0;  // the easier levels
        if (rng.chance(chance) && aiPrepareWar(c, o)) return;  // the army marches first (WarPrep.cpp)
    }
}

int Game::aiChoosePolicy(int c) {
    std::vector<int> ok;
    for (size_t p = 0; p < g_policies.size(); p++) if (canAdopt(c, (int)p)) ok.push_back((int)p);
    if (ok.empty()) return -1;
    if (skillOf(c) < 2) return ok[rng.range((int)ok.size())];
    const Civ& cv = civs[c];
    int nc = std::max(1, numCities(c));
    bool war = false, threatened = false;
    for (int o = FIRST_PRIMATE_CIV; o < (int)civs.size(); o++) {
        if (!civs[o].alive || o == c) continue;
        if (cv.war[o]) war = true;
        if (cv.met[o] && militaryPower(o) > militaryPower(c) * 3 / 2) threatened = true;
    }
    const PrimateDef* pd = primate(c);
    int aggr = pd ? pd->aggression : 5;
    int ruins = 0;
    for (auto& s : sites) if (at(s.x, s.y).owner == c) ruins++;
    int best = -1;
    double bestV = -1;
    auto worth = [&](int p) {
        const PolicyDef& pol = g_policies[p];
        double w = 0;
        switch (pol.eff) {
            case PolicyEffect::Sci: w = 11; break;
            case PolicyEffect::Prod: w = 10; break;
            case PolicyEffect::Food: w = turn < dur(250) ? 9 : 5; break;
            case PolicyEffect::Culture: w = 6; break;
            case PolicyEffect::Gold: w = hasGold(c) ? 5 : 0; break;
            case PolicyEffect::Combat: w = war ? 10 : aggr >= 7 ? 6 : 2; break;
            case PolicyEffect::RuinBonus: w = warHappened ? 2 + ruins * 1.5 : 1; break;
            case PolicyEffect::SettlerCost: w = turn < dur(200) && nc < 6 ? 8 : 0.5; break;
            case PolicyEffect::UnitCost: w = war || aggr >= 7 ? 6 : 2; break;
            case PolicyEffect::CityDefense: w = threatened || war ? 8 : 2; break;
            case PolicyEffect::Borders: w = 3; break;
            case PolicyEffect::Heal: w = war ? 6 : 1; break;
            case PolicyEffect::FlatSci: w = 1.6 * nc; break;
            case PolicyEffect::FlatCult: w = 1.0 * nc; break;
            case PolicyEffect::Happy: w = 0; break;
            case PolicyEffect::Weariness: w = 0; break;
        }
        w *= pol.value / 15.0 + 0.3;
        if (pol.eff == PolicyEffect::Happy || pol.eff == PolicyEffect::Weariness) {  // what mood is each city in?
            int sad = 0, tight = 0;
            for (auto& ci : cities)
                if (ci.alive && ci.owner == c) {
                    if (ci.happy - ci.unhappy < 0) sad++;
                    else if (ci.happy - ci.unhappy <= 1) tight++;
                }
            if (pol.eff == PolicyEffect::Happy) w = (2 + 3.0 * sad + 1.5 * tight) * (0.7 + 0.3 * pol.value);
            else w = civs[c].weariness >= 25 ? 4 + civs[c].weariness / 10.0 : war ? 3 : 0.5;
        }
        return w;
    };
    for (int p : ok) {
        double w = worth(p);
        for (size_t q = 0; q < g_policies.size(); q++)  // and what it opens the way to
            if (g_policies[q].prev == p && !cv.policies[q] && hasTech(c, g_policies[q].techId)) w += 0.4 * worth((int)q);
        if (w > bestV) { bestV = w; best = p; }
    }
    return best;
}

void Game::aiTurn(int c) {
    Civ& cv = civs[c];
    aiResearch(c);
    for (int guard = 0; guard < 3; guard++) {
        int p = aiChoosePolicy(c);
        if (p < 0) break;
        adoptPolicy(c, p);
    }
    if (skillOf(c) >= 2) {
        aiPlanWar(c);
        aiNukes(c);
    }
    aiUpgrades(c);
    aiPromote(c);
    aiDiplomacy(c);
    aiTribes(c);
    aiGreat(c);
    aiReligion(c);
    aiChairPowers(c);
    aiPacts(c);
    aiOffers(c);
    aiAssessSieges(c);
    for (size_t i = 0; i < cities.size(); i++)
        if (cities[i].alive && cities[i].owner == c) aiCity(cities[i]);
    aiSpend(c);
    aiPatronage(c);
    // units: iterate by index since vectors may grow
    size_t n = units.size();
    for (size_t i = 0; i < n; i++) {
        if (!units[i].alive || units[i].owner != c) continue;
        Unit copy = units[i];
        (void)copy;
        aiUnit(units[i]);
    }
    (void)cv;
}

void Game::aiCity(City& city) {
    int c = city.owner;
    Civ& cv = civs[c];
    // threat assessment
    int threat = 0;
    for (auto& u : units)
        if (u.alive && atWar(c, u.owner) && g_units[u.type].military() && dist(u.x, u.y, city.x, city.y) <= 4) threat++;
    bool garrison = false;
    for (auto& u : units)
        if (u.alive && u.owner == c && u.x == city.x && u.y == city.y && g_units[u.type].landMilitary()) garrison = true;

    auto bestMilitary = [&](bool wantRanged) {
        int best = -1, bs = -1;
        for (int u : availableUnits(c)) {
            const UnitDef& d = g_units[u];
            if (!d.landMilitary() || d.cls == UnitClass::Recon) continue;
            if (wantRanged != d.ranged()) continue;
            int s = std::max(d.str, d.rstr) * 100 / std::max(1, d.cost) + std::max(d.str, d.rstr) * 3;
            if (s > bs) { bs = s; best = u; }
        }
        if (best < 0 && wantRanged) {
            for (int u : availableUnits(c))
                if (g_units[u].landMilitary() && g_units[u].cls != UnitClass::Recon && (best < 0 || g_units[u].str > g_units[best].str)) best = u;
        }
        return best;
    };

    bool keep = city.buildKind != BK_NONE && canBuild(city, city.buildKind, city.buildId) &&
                !(city.buildKind == BK_PROJECT && isConversion(city.buildId));  // Prosperity only fills time: look again every turn
    // a finished unit that had no room to step out of the city: build something else meanwhile
    bool blocked = keep && city.buildKind == BK_UNIT && g_units[city.buildId].cls != UnitClass::Nuke &&
                   city.prod >= buildCost(c, BK_UNIT, city.buildId);
    if (blocked) keep = false;
    if (keep && threat > 0 && !garrison && !(city.buildKind == BK_UNIT && g_units[city.buildId].landMilitary())) keep = false;
    int sk = skillOf(c);
    // under siege: raise defenders - archers on standing walls, swords once they fall - and pay to have them now
    if (const SiegeInfo* si = aiSiegeOf(city); si && sk >= 1 && si->enemy * 10 > si->own * 8) {
        bool onMil = city.buildKind == BK_UNIT && g_units[city.buildId].landMilitary() && g_units[city.buildId].cls != UnitClass::Siege;
        if (!onMil) {
            int u = bestMilitary(city.walls > 0 || garrison);
            if (u >= 0) setProduction(city, BK_UNIT, u);
        }
        if (city.buildKind == BK_UNIT && g_units[city.buildId].landMilitary()) {
            // only worth buying if the recruit can get out of the gate
            Unit probe;
            probe.type = city.buildId;
            probe.owner = c;
            probe.id = -1;
            bool room = canEnter(probe, city.x, city.y);
            Pt nb[6];
            int n = neighbors(city.x, city.y, nb);
            for (int k = 0; k < n && !room; k++)
                room = !isWater(nb[k].x, nb[k].y) && !at(nb[k].x, nb[k].y).mountain && canEnter(probe, nb[k].x, nb[k].y) && !isEnemyTarget(c, nb[k].x, nb[k].y);
            if (room && city.prod < buildCost(c, BK_UNIT, city.buildId)) {
                if (hasGold(c) && buyCost(city) > 0 && cv.gold >= buyCost(city)) buy(city);
                else if (faithBuyCost(city) > 0 && cv.faith >= faithBuyCost(city)) buyWithFaith(city);
            }
            return;
        }
    }
    // an unhappy city (or a big one that cannot grow) turns to contentment, unless it is building a wonder
    bool sad = moodOf(city) < MOOD_CONTENT || (city.happy <= city.unhappy && city.pop >= 8 && sk >= 1);
    bool onWonder = city.buildKind == BK_BUILDING && (g_buildings[city.buildId].wonder || g_buildings[city.buildId].special == BSpecial::Victory);
    bool onHappy = city.buildKind == BK_BUILDING && g_buildings[city.buildId].happy > 0;
    if (sad && !onWonder && !onHappy && threat == 0) {
        int best = -1;
        double bv = 0;
        for (int b : availableBuildings(city)) {
            const BuildingDef& bd = g_buildings[b];
            if (bd.happy <= 0 || bd.wonder || !canBuild(city, BK_BUILDING, b)) continue;
            double v = bd.happy * 100.0 / std::max(1, buildCost(c, BK_BUILDING, b));
            if (v > bv) { bv = v; best = b; }
        }
        if (best >= 0) {
            city.buildKind = BK_BUILDING;
            city.buildId = best;
            return;
        }
    }
    // broken walls: mend them once the attacks stop (sooner in wartime), unless the city must first raise a defender
    {
        int wm = wallMax(city);
        bool warNow = false;
        for (int o = FIRST_PRIMATE_CIV; o < (int)civs.size(); o++) if (cv.war[o] && civs[o].alive) warNow = true;
        if (wm > 0 && city.walls < wm && city.buildKind != BK_PROJECT && !onWonder && repairWait(city) == 0 && (garrison || threat == 0) &&
            !(keep && city.buildKind == BK_UNIT && threat > 0) &&
            (city.walls * 10 < wm * 7 || ((warNow || threat > 0) && city.walls * 10 < wm * 9 + 1))) {
            city.buildKind = BK_PROJECT;
            city.buildId = PRJ_REPAIR_WALLS;
            return;
        }
    }
    if (keep) {
        if (sk > 0 && threat > 0 && hasGold(c) && buyCost(city) > 0 && cv.gold >= buyCost(city)) buy(city);
        else if (sk >= 2 && hasGold(c) && buyCost(city) > 0 && cv.gold >= buyCost(city) * 13 / 10 &&
                 !(city.buildKind == BK_BUILDING && g_buildings[city.buildId].wonder))
            buy(city);
        else if (sk >= 1 && hasGold(c) && buyCost(city) > 0 && cv.gold - buyCost(city) >= sc(300) + 120 * era(c) &&
                 !(city.buildKind == BK_BUILDING && g_buildings[city.buildId].wonder))
            buy(city);  // a full treasury pays to get things done
        return;
    }

    int myCities = numCities(c), mil = 0, workers = 0, settlers = 0, ships = 0, scouts = 0, planes = 0, fighters = 0, siege = 0, shooters = 0, spotters = 0;
    for (auto& u : units) {
        if (!u.alive || u.owner != c) continue;
        const UnitDef& d = g_units[u.type];
        if (d.cls == UnitClass::Worker) workers++;
        else if (d.cls == UnitClass::Settler) settlers++;
        else if (d.naval()) ships++;
        else if (d.air()) { planes++; if (d.interceptor) fighters++; }
        else if (d.cls == UnitClass::Recon) scouts++;
        else if (d.landMilitary()) { mil++; if (d.cls == UnitClass::Siege) siege++; if (d.spotted()) shooters++; }
        else if (d.support()) spotters++;
    }
    for (auto& oc : cities)
        if (oc.alive && oc.owner == c && oc.id != city.id && oc.buildKind == BK_UNIT) {
            const UnitDef& d = g_units[oc.buildId];
            if (d.cls == UnitClass::Settler) settlers++;
            else if (d.cls == UnitClass::Worker) workers++;
            else if (d.naval()) ships++;
            else if (d.air()) { planes++; if (d.interceptor) fighters++; }
            else if (d.cls == UnitClass::Recon) scouts++;
            else if (d.landMilitary()) { mil++; if (d.cls == UnitClass::Siege) siege++; if (d.spotted()) shooters++; }
            else if (d.support()) spotters++;
        }
    bool atWarAny = false;
    for (int o = FIRST_PRIMATE_CIV; o < (int)civs.size(); o++) if (cv.war[o] && civs[o].alive) atWarAny = true;
    int targetCities = 4 + settings.mapSize * 2 + (sk - 1);
    const PrimateDef* pd = primate(c);
    if (pd && pd->aggression >= 7) targetCities++;
    bool neighbourThreat = false;
    if (sk >= 2)
        for (int o = FIRST_PRIMATE_CIV; o < (int)civs.size(); o++)
            if (o != c && civs[o].alive && cv.met[o] && militaryPower(o) > militaryPower(c) * 3 / 2) neighbourThreat = true;
    int milWant = 1 + myCities + (sk >= 2 && neighbourThreat ? (myCities + 1) / 2 : 0);
    int warlike = pd && pd->aggression > 4 ? myCities * (pd->aggression - 4) / 2 : 0;  // as far as the treasury allows
    int workWant = sk >= 2 ? std::max(1, myCities) : std::max(1, (myCities + 1) * 2 / 3);
    int settlerSlots = sk >= 3 && myCities >= 2 ? 2 : 1;
    bool wantWalls = sk >= 2 && (threat > 0 || neighbourThreat);
    // can the treasury feed one more soldier? (upkeep beyond the free ones; a full treasury can run a deficit a while)
    auto afford = [&](int u) {
        if (u < 0) return false;
        int net = cv.goldPerTurn - extraUpkeep(c, u);
        return net >= 0 || cv.gold + net * dur(20) > 0;
    };

    int kind = BK_NONE, id = -1;
    if (canBuild(city, BK_BUILDING, ID.bRebirth)) { kind = BK_BUILDING; id = ID.bRebirth; }
    else if (blocked) {}  // straight to the buildings below
    else if (threat > 0 && !garrison) { kind = BK_UNIT; id = bestMilitary(false); }
    else if (atWarAny && siege < std::min(sk >= 2 ? 4 : 2, 1 + mil / (sk >= 2 ? 6 : 10)) && aiBestSiege(c) >= 0 && mil >= 3 && afford(aiBestSiege(c))) {
        kind = BK_UNIT;  // siege engines to break walls
        id = aiBestSiege(c);
    }
    else if (atWarAny && sk >= 1 && shooters >= 3 && spotters < (sk >= 2 ? std::min(3, shooters / 3) : 1) && aiBestSpotter(c) >= 0 && afford(aiBestSpotter(c))) {
        kind = BK_UNIT;  // a spotter, so the archers and engines can stand further from the walls
        id = aiBestSpotter(c);
    }
    else if (cv.warPrep >= 0 && cities[cv.warPrepCity].walls > 0 && siege < 2 && mil >= 3 && aiBestSiege(c) >= 0 && afford(aiBestSiege(c))) {
        kind = BK_UNIT;  // walls stand in the way of the coming invasion
        id = aiBestSiege(c);
    }
    else if (mil < milWant) { kind = BK_UNIT; id = bestMilitary(mil % 3 == 2); }
    else if (cv.warPrep >= 0 && mil < myCities + aiPrepNeed(c) + 1 && afford(bestMilitary(false))) { kind = BK_UNIT; id = bestMilitary(mil % 3 == 2); }
    else if (mil < milWant + warlike && afford(bestMilitary(false)) && rng.chance(0.5)) { kind = BK_UNIT; id = bestMilitary(mil % 3 == 2); }  // warlike peoples keep a bigger army
    else if (scouts < aiScoutWant(c) && canBuild(city, BK_UNIT, uniqueFor(c, ID.uScout))) { kind = BK_UNIT; id = uniqueFor(c, ID.uScout); }  // someone to look around
    else if (workers < workWant && city.pop >= 2) { kind = BK_UNIT; id = uniqueFor(c, ID.uGatherer); }
    else if (city.pop >= 3 && canBuild(city, BK_UNIT, uniqueFor(c, ID.uCaravan)) && rng.chance(sk == 0 ? 0.35 : sk == 1 ? 0.55 : 0.75)) {
        kind = BK_UNIT;  // a caravan for a free trade route
        id = uniqueFor(c, ID.uCaravan);
    }
    else if (myCities + settlers < targetCities && settlers < settlerSlots && city.pop >= 2 && turn < dur(260) && canBuild(city, BK_UNIT, ID.uElder)) { kind = BK_UNIT; id = ID.uElder; }
    else if (isCoastal(city.x, city.y) && aiNeedsTransport(city) >= 0) {
        kind = BK_UNIT;
        id = aiNeedsTransport(city);
    }
    else if (seaPort(city.x, city.y) && ships < aiShipWant(c, atWarAny) && afford(aiBestShip(c, ships % 2 == 1)) && rng.chance(sk >= 2 ? 0.8 : 0.5)) {
        kind = BK_UNIT;
        id = aiBestShip(c, ships % 2 == 1);
    }
    else if (!seaPort(city.x, city.y) && hasRiver(city.x, city.y) && ships < aiShipWant(c, atWarAny) && afford(aiBestShip(c, ships % 2 == 1, true)) &&
             rng.chance(sk >= 2 ? 0.4 : 0.2)) {
        kind = BK_UNIT;  // a river boat to patrol the river
        id = aiBestShip(c, ships % 2 == 1, true);
    }
    else if (planes < aiAirWant(c, atWarAny) && airUnitsAt(city.x, city.y, c) < AIR_CAP &&
             rng.chance(atWarAny ? 0.7 : 0.35) &&
             afford(aiBestAir(c, fighters * 3 < planes + 1 || aiEnemyFlies(c)))) {
        kind = BK_UNIT;  // aircraft: about one fighter in three, more if the enemy flies
        id = aiBestAir(c, fighters * 3 < planes + 1 || aiEnemyFlies(c));
    }
    else if (sk >= 2 && atWarAny && pd && pd->aggression >= 6 && cv.warheads == 0 && canBuild(city, BK_UNIT, ID.uNuke) && rng.chance(0.15)) {
        kind = BK_UNIT;
        id = ID.uNuke;
    }
    else if (atWarAny && mil < myCities * 3 && afford(bestMilitary(false)) && rng.chance(0.6)) {
        kind = BK_UNIT;
        id = bestMilitary(rng.chance(0.35));
        if (sk >= 2) {  // a real army brings siege engines
            int siege = 0;
            for (auto& u : units) if (u.alive && u.owner == c && g_units[u.type].cls == UnitClass::Siege) siege++;
            if (siege < 1 + myCities / 3)
                for (int u : availableUnits(c))
                    if (g_units[u].cls == UnitClass::Siege && (id < 0 || g_units[id].cls != UnitClass::Siege || g_units[u].rstr > g_units[id].rstr)) id = u;
        }
    }
    if (id < 0 && !blocked && sk >= 1 && !atWarAny && !cv.minor && city.yields.prod >= 12 && hasTech(c, ID.tCanals) && rng.chance(0.15)) {
        std::vector<int> plan = aiCanalPlan(city);
        if (!plan.empty() && canBuild(city, BK_CANAL, plan[0])) {
            kind = BK_CANAL;
            id = plan[0];
            city.queue.clear();
            for (size_t k = 1; k < plan.size(); k++) { city.queue.push_back(BK_CANAL); city.queue.push_back(plan[k]); }
        }
    }
    if (id < 0) {
        int best = -1;
        double bs = -1;
        for (int b : availableBuildings(city)) {
            const BuildingDef& bd = g_buildings[b];
            if (bd.special == BSpecial::Victory) continue;
            double v = bd.flat.food * 3 + bd.flat.prod * 3 + bd.flat.sci * 3 + bd.flat.cult * 2.5 + bd.flat.gold * 1.5 + bd.stores * 2;
            v += (bd.pct.food * city.yields.food + bd.pct.prod * city.yields.prod + bd.pct.sci * city.yields.sci +
                  bd.pct.cult * city.yields.cult + bd.pct.gold * city.yields.gold) / 30.0;
            v += bd.defense * (atWarAny ? 1.5 : 0.4) * (wantWalls ? 2.5 : 1.0);
            if (bd.flat.faith > 0) {  // faith: dear to the pious - but a clever people watches what zeal costs its science
                int piety = pd ? pd->piety : 5;
                double fw = 0.5 + piety * 0.15;
                if (sk >= 1 && cv.zealPenalty >= 8 && piety < 8) fw *= 0.2;
                else if (sk >= 2 && cv.zeal >= 20 && piety < 6) fw *= 0.5;
                if (cv.founded < 0 && (int)religions.size() >= maxReligions() && piety < 6) fw *= 0.6;
                v += bd.flat.faith * fw;
            }
            if (bd.happy || bd.special == BSpecial::HappyAll) {  // contentment matters most where the city is near its limit
                int spare = city.happy - city.unhappy;
                double hw = spare < 0 ? 9 : spare <= 1 ? 5 : spare <= 3 ? 2 : 0.6;
                v += (bd.special == BSpecial::HappyAll ? std::max(1, numCities(c) / 2) : bd.happy) * hw;
            }
            if (bd.special == BSpecial::RuinScience || bd.special == BSpecial::RuinProd) v += ruinTilesInTerritory(city) * 2.5;
            if (bd.special == BSpecial::FreeTech) v += 10;
            if (bd.special == BSpecial::Veterans)  // drilled troops matter to warlike peoples and to busy, productive cities
                v += (atWarAny ? 3 : pd && pd->aggression >= 6 ? 1.2 : 0.3) * (city.yields.prod >= 10 ? 1.0 : 0.3);
            v -= buildingUpkeep(b) * (hasGold(c) && cv.goldPerTurn < 5 ? 3.0 : 0.5);
            if (bd.wonder) v = v * 0.8 + (city.yields.prod >= 8 ? 4 : -100);
            double noise = sk == 0 ? 1.0 : sk == 1 ? 0.4 : sk == 2 ? 0.16 : 0.06;
            v = v * 100.0 / (bd.cost + 30) * (1.0 - noise / 2 + noise * rng.unit());
            if (v > bs) { bs = v; best = b; }
        }
        if (best >= 0) { kind = BK_BUILDING; id = best; }
        else {  // nothing left worth building: work for the treasury, learning, culture or faith - not for a bigger army
            kind = BK_PROJECT;
            int piety = pd ? pd->piety : 5;
            bool poor = hasTreasury(c) && (cv.goldPerTurn < 5 || cv.gold < 50 + 30 * era(c));
            if (poor || !hasTreasury(c)) id = PRJ_PROSPERITY;
            if (!poor) {
                if (piety >= 7 && canBuild(city, BK_PROJECT, PRJ_OFFERINGS) && rng.chance(0.4)) id = PRJ_OFFERINGS;
                else if (canBuild(city, BK_PROJECT, PRJ_SCHOLARSHIP) && rng.chance(0.7)) id = PRJ_SCHOLARSHIP;
                else if (canBuild(city, BK_PROJECT, PRJ_FESTIVITIES)) id = PRJ_FESTIVITIES;
                else id = PRJ_PROSPERITY;
            }
        }
    }
    if (id >= 0) setProduction(city, kind, id);
    if (sk > 0 && hasGold(c) && city.buildKind == BK_UNIT && buyCost(city) > 0 && cv.gold > buyCost(city) * 2) buy(city);
    else if (sk > 0 && hasGold(c) && city.buildKind == BK_BUILDING && buyCost(city) > 0 && cv.gold - buyCost(city) >= sc(300) + 120 * era(c)) buy(city);
}

void Game::aiUnit(Unit& uref) {
    int uid = uref.id;
    auto U = [&]() -> Unit& { return units[uid]; };
    if (!U().alive) return;
    int c = U().owner;
    const UnitDef& d = g_units[U().type];
    if (U().order == ORD_BUILD || U().order == ORD_EXCAVATE || U().order == ORD_DECON) return;

    if (d.cls == UnitClass::Band) {
        aiBand(U());
        return;
    }
    if (d.cls == UnitClass::Great) return;  // see aiGreat
    if (d.support()) {
        aiSpotter(U());
        return;
    }
    if (d.naval()) {
        aiNaval(U());
        return;
    }
    if (d.air()) {
        aiAir(U());
        return;
    }
    if (d.cls == UnitClass::Trader && U().carrier < 0 && U().ferryX < 0) {
        aiTrader(U());
        return;
    }
    // crossing the water: keep going while the goal still makes sense
    if (U().ferryX >= 0 || U().carrier >= 0) {
        int fx = U().ferryX, fy = U().ferryY;
        bool valid = fx >= 0 && (d.cls == UnitClass::Settler ? aiSiteScore(c, fx, fy) > 0 : isEnemyTarget(c, fx, fy));
        if (!valid) {
            U().ferryX = U().ferryY = -1;
            if (U().carrier >= 0) {
                if (!isWater(U().x, U().y)) { leaveShip(U()); }
                else {  // go home: land next to our nearest city
                    const City* home = nullptr;
                    for (auto& ci : cities)
                        if (ci.alive && ci.owner == c && (!home || dist(ci.x, ci.y, U().x, U().y) < dist(home->x, home->y, U().x, U().y))) home = &ci;
                    if (home) { aiFerry(U(), home->x, home->y); return; }
                }
            }
        } else {
            if (U().carrier < 0) {
                // already on the same landmass as the goal? then just walk
                Unit probe = U();
                if (!findPath(probe, fx, fy, true).empty() && dist(U().x, U().y, fx, fy) <= 4) U().ferryX = U().ferryY = -1;
            }
            if (U().ferryX >= 0 && aiFerry(U(), fx, fy)) {
                if (U().alive && U().carrier < 0 && U().ferryX < 0 && d.cls == UnitClass::Settler && canFoundAt(c, U().x, U().y) &&
                    dist(U().x, U().y, fx, fy) <= 1 && U().moves > 0) {
                    foundCity(c, U().x, U().y);
                    killUnit(U());
                }
                return;
            }
            U().ferryX = U().ferryY = -1;
        }
        if (!U().alive || U().moves <= 0) return;
    }
    // ---------------- settlers
    if (d.cls == UnitClass::Settler) {
        if (numCities(c) == 0 && (turn >= 2 || aiSiteScore(c, U().x, U().y) >= 40) && canFoundAt(c, U().x, U().y)) {
            bool nearHumans = false;
            for (auto& s : sites) if (!warHappened && dist(s.x, s.y, U().x, U().y) <= 4) nearHumans = true;
            if (!nearHumans || turn > 4) { foundCity(c, U().x, U().y); killUnit(U()); return; }
        }
        if (U().order == ORD_GOTO && aiSiteScore(c, U().gx, U().gy) > 0) {
            continueGoto(U());
            if (U().order != ORD_GOTO && U().x == U().gx && U().y == U().gy && canFoundAt(c, U().x, U().y)) {
                foundCity(c, U().x, U().y);
                killUnit(U());
            }
            return;
        }
        int best = -1, bx = -1, by = -1;
        for (auto& p : ring(U().x, U().y, 9)) {
            int s = aiSiteScore(c, p.x, p.y);
            if (s < 0) continue;
            bool danger = false;
            for (auto& e : units)
                if (e.alive && atWar(c, e.owner) && dist(e.x, e.y, p.x, p.y) <= 2) { danger = true; break; }
            if (danger) continue;
            s = s * 3 - dist(U().x, U().y, p.x, p.y) * 4;
            if (s > best) {
                if (findPath(U(), p.x, p.y).empty() && !(p.x == U().x && p.y == U().y)) continue;
                best = s; bx = p.x; by = p.y;
            }
        }
        if (bx < 0 || best < 60) {
            // nothing good on this landmass: look across the water
            bool canSail = false;
            for (int t : availableUnits(c)) if (g_units[t].cargo > 0) canSail = true;
            for (auto& o : units) if (o.alive && o.owner == c && g_units[o.type].cargo > 0) canSail = true;
            if (canSail && skillOf(c) >= 1) {
                int sb = -1, sx = -1, sy = -1;
                for (auto& p : ring(U().x, U().y, 14)) {
                    int s = aiSiteScore(c, p.x, p.y);
                    if (s < 35) continue;
                    s = s * 3 - dist(U().x, U().y, p.x, p.y) * 3;
                    if (s > sb && s > best + 30) { sb = s; sx = p.x; sy = p.y; }
                }
                if (sx >= 0) {
                    Unit probe = U();
                    if (findPath(probe, sx, sy, true).empty() && aiFerry(U(), sx, sy)) return;
                }
            }
        }
        if (bx < 0) {
            if (canFoundAt(c, U().x, U().y)) { foundCity(c, U().x, U().y); killUnit(U()); }
            return;
        }
        if (bx == U().x && by == U().y) { foundCity(c, bx, by); killUnit(U()); return; }
        U().order = ORD_GOTO; U().gx = bx; U().gy = by;
        continueGoto(U());
        if (U().x == bx && U().y == by && U().moves > 0) { foundCity(c, bx, by); killUnit(U()); }
        return;
    }

    // ---------------- workers
    if (d.cls == UnitClass::Worker) {
        aiWorker(U());
        return;
    }

    // ---------------- scouts explore (AIExplore.cpp)
    if (d.cls == UnitClass::Recon) {
        if (aiScout(U())) return;
        if (!U().alive) return;
        if (numCities(c) > 0) { killUnit(U()); return; }  // nothing left to find on foot: stand the scout down
        Pt nb[6];  // nomads with nothing left to see: wander
        int n = neighbors(U().x, U().y, nb);
        if (n > 0) {
            Pt q = nb[rng.range(n)];
            int mc = moveCost(U(), U().x, U().y, q.x, q.y);
            if (mc > 0 && mc < 99) stepUnit(U(), q.x, q.y);
        }
        return;
    }

    // ---------------- military
    if (U().order == ORD_FORTIFY || U().order == ORD_SLEEP) U().order = ORD_NONE;
    City* here = cityAt(U().x, U().y);
    bool isGarrison = false;
    if (here && here->owner == c) {
        isGarrison = true;
        for (auto& o : units)
            if (o.alive && o.id < uid && o.owner == c && o.x == U().x && o.y == U().y && g_units[o.type].landMilitary()) isGarrison = false;
    }
    // ranged: shoot first
    if (d.ranged()) {  // the weakest in reach - but first whatever is battering our walls
        Unit* tgt = nullptr;
        int tv = -1;
        for (auto& e : units)
            if (e.alive && atWar(c, e.owner) && canAttack(U(), e.x, e.y)) {
                int v = 100 - e.hp + (skillOf(c) >= 1 ? aiThreatBonus(c, e) : 0);
                if (v > tv) { tv = v; tgt = &e; }
            }
        if (tgt) { attack(U(), tgt->x, tgt->y); return; }
        for (auto& ci : cities)
            if (ci.alive && canAttack(U(), ci.x, ci.y)) { attack(U(), ci.x, ci.y); return; }
    }
    if (isGarrison) {
        // garrison only strikes adjacent weak enemies - and sallies out against the engines at the walls
        int wm = wallMax(*here);
        bool wallsHold = wm > 0 && here->walls * 10 >= wm * 4;
        for (auto& e : units)
            if (e.alive && atWar(c, e.owner) && dist(e.x, e.y, U().x, U().y) == 1 && canAttack(U(), e.x, e.y) && !d.ranged()) {
                double A = unitStrength(U(), true, false, U().x, U().y), D = unitStrength(e, false, false, e.x, e.y);
                if (A > D * 1.3) { attack(U(), e.x, e.y); return; }
                const UnitDef& ed = g_units[e.type];
                if (skillOf(c) >= 1 && (ed.cls == UnitClass::Siege || ed.ranged())) {
                    int dealt = combatDamage(A, D), taken = combatDamage(D, A);
                    // a kill leaves the city behind for a moment (the victor steps out): only while the walls still hold
                    bool kill = dealt >= e.hp;
                    if ((kill ? wallsHold : true) && taken < U().hp - 30 && (kill || dealt >= taken * 3 / 2)) { attack(U(), e.x, e.y); return; }
                }
            }
        U().order = ORD_FORTIFY;
        return;
    }
    // nomads: warriors guard the bands
    if (numCities(c) == 0) {
        int ward = -1, wd = 99;
        for (auto& b : units) {
            if (!b.alive || b.owner != c || g_units[b.type].cls != UnitClass::Band) continue;
            int dd = dist(b.x, b.y, U().x, U().y);
            if (dd == 0) { ward = b.id; wd = 0; break; }
            bool guarded = false;
            for (auto& o : units)
                if (o.alive && o.id != uid && o.owner == c && o.x == b.x && o.y == b.y && g_units[o.type].landMilitary()) guarded = true;
            if (!guarded && dd < wd) { wd = dd; ward = b.id; }
        }
        if (ward >= 0) {
            int wx = units[ward].x, wy = units[ward].y;
            for (auto& e : units)
                if (e.alive && atWar(c, e.owner) && g_units[e.type].military() && dist(e.x, e.y, wx, wy) <= 2 && canAttack(U(), e.x, e.y)) {
                    double A = unitStrength(U(), true, d.ranged(), U().x, U().y), D = unitStrength(e, false, false, e.x, e.y);
                    if (A > D * 0.8 || e.hp < U().hp) { attack(U(), e.x, e.y); return; }
                }
            if (wd == 0) return;
            U().order = ORD_GOTO; U().gx = wx; U().gy = wy;
            continueGoto(U());
            if (U().alive && U().order == ORD_GOTO) U().order = ORD_NONE;
            return;
        }
    }
    if (U().hp < (skillOf(c) >= 2 ? 50 : 40)) {
        City* home = nullptr;
        for (auto& ci : cities)
            if (ci.alive && ci.owner == c && (!home || dist(ci.x, ci.y, U().x, U().y) < dist(home->x, home->y, U().x, U().y))) home = &ci;
        if (home) {
            if (home->x == U().x && home->y == U().y) { U().order = ORD_FORTIFY; return; }
            U().order = ORD_GOTO; U().gx = home->x; U().gy = home->y; continueGoto(U());
            return;
        }
    }
    if (skillOf(c) >= 2) {
        if (aiArmyUnit(U())) return;
    } else {
    if (skillOf(c) >= 1 && aiRelieveSiege(U())) return;
    if (!U().alive) return;
    // attack nearby enemies
    {
        int bx = -1, by = -1, bs = -1;
        for (auto& e : units) {
            if (!e.alive || !atWar(c, e.owner)) continue;
            int dd = dist(e.x, e.y, U().x, U().y);
            if (dd > 5) continue;
            int s = 200 - dd * 20 - e.hp + (g_units[e.type].civilian() ? 40 : 0);
            if (s > bs) { bs = s; bx = e.x; by = e.y; }
        }
        for (auto& ci : cities) {
            if (!ci.alive || !atWar(c, ci.owner)) continue;
            int dd = dist(ci.x, ci.y, U().x, U().y);
            if (dd > 6) continue;
            int s = 160 - dd * 15 - ci.hp / 4;
            if (s > bs) { bs = s; bx = ci.x; by = ci.y; }
        }
        if (bx >= 0) {
            const City* wc = cityAt(bx, by);
            if (wc && wc->walls > 0 && !d.ranged() && skillOf(c) >= 1 && dist(U().x, U().y, bx, by) <= 1) { U().order = ORD_FORTIFY; return; }  // wait for a breach
            if (canAttack(U(), bx, by) && !(wc && wc->walls > 0 && !d.ranged() && skillOf(c) >= 1)) {
                double A = unitStrength(U(), true, d.ranged(), U().x, U().y);
                double D;
                if (const City* tc = cityAt(bx, by)) D = cityStrength(*tc) * (tc->hp > 60 ? 1.0 : 0.5);
                else {
                    Unit* m = militaryAt(bx, by);
                    D = m ? unitStrength(*m, false, false, bx, by) : 1;
                }
                if (A >= D * (skillOf(c) == 0 ? 0.5 : 0.75) || U().hp > 80) { attack(U(), bx, by); return; }
            } else if (wc && wc->walls > 0 && !d.ranged() && skillOf(c) >= 1) {  // close in, but stop short of the walls
                std::vector<Pt> p = findPath(U(), bx, by, true);
                if (p.size() >= 3) {
                    U().order = ORD_GOTO; U().gx = p[p.size() - 2].x; U().gy = p[p.size() - 2].y;
                    continueGoto(U());
                    if (U().alive && U().order == ORD_GOTO) U().order = ORD_NONE;
                }
                return;
            } else if (!d.ranged() || dist(U().x, U().y, bx, by) > d.range) {
                orderMoveOrAttack(U(), bx, by);
                return;
            }
        }
    }
    }
    // ungarrisoned city needs us?
    for (auto& ci : cities) {
        if (!ci.alive || ci.owner != c) continue;
        bool has = false;
        for (auto& o : units)
            if (o.alive && o.owner == c && g_units[o.type].landMilitary() &&
                ((o.x == ci.x && o.y == ci.y) || (o.order == ORD_GOTO && o.gx == ci.x && o.gy == ci.y && o.id != uid))) has = true;
        if (!has && dist(ci.x, ci.y, U().x, U().y) <= 12) {
            Unit probe = U();
            if (findPath(probe, ci.x, ci.y).empty()) continue;
            U().order = ORD_GOTO; U().gx = ci.x; U().gy = ci.y;
            continueGoto(U());
            if (U().x == ci.x && U().y == ci.y) U().order = ORD_FORTIFY;
            return;
        }
    }
    if (aiMusterUnit(U())) return;  // an invasion is being prepared
    if (!U().alive) return;
    // offensive: march on the nearest enemy city
    if (skillOf(c) < 2) {
        City* tgt = nullptr;
        for (auto& ci : cities)
            if (ci.alive && atWar(c, ci.owner) && ci.owner >= FIRST_PRIMATE_CIV &&
                (!tgt || dist(ci.x, ci.y, U().x, U().y) < dist(tgt->x, tgt->y, U().x, U().y))) tgt = &ci;
        if (tgt && dist(tgt->x, tgt->y, U().x, U().y) <= 25) {
            if (d.ranged() && dist(tgt->x, tgt->y, U().x, U().y) <= d.range) return;
            orderMoveOrAttack(U(), tgt->x, tgt->y);
            return;
        }
    }
    // patrol: hunt ferals near our lands, otherwise rest
    if (U().order == ORD_GOTO) { continueGoto(U()); return; }
    for (auto& e : units)
        if (e.alive && e.owner == CIV_FERAL && at(e.x, e.y).owner == c && dist(e.x, e.y, U().x, U().y) <= 8) {
            orderMoveOrAttack(U(), e.x, e.y);
            return;
        }
    if (here && here->owner == c) U().order = ORD_FORTIFY;
    else {
        // drift towards own territory
        City* home = nullptr;
        for (auto& ci : cities)
            if (ci.alive && ci.owner == c && (!home || dist(ci.x, ci.y, U().x, U().y) < dist(home->x, home->y, U().x, U().y))) home = &ci;
        if (home && dist(home->x, home->y, U().x, U().y) > 2) { U().order = ORD_GOTO; U().gx = home->x; U().gy = home->y; continueGoto(U()); }
        else U().order = ORD_FORTIFY;
    }
}

// ============================================================ Hard / Expert: planned wars
// Instead of every unit charging the nearest enemy on its own, the army picks one target city,
// gathers at a rally point a few tiles short of it, and only attacks once it is strong enough.
void Game::aiPlanWar(int c) {
    if ((int)aiPlans.size() < (int)civs.size()) aiPlans.resize(civs.size());
    AIPlan old = aiPlans[c];
    AIPlan P;
    if (numCities(c) == 0) { aiPlans[c] = P; return; }
    int best = -1;
    double bs = 1e9;
    for (auto& ci : cities) {
        if (!ci.alive || ci.owner < FIRST_PRIMATE_CIV || !atWar(c, ci.owner)) continue;
        int d = 99;
        for (auto& m : cities) if (m.alive && m.owner == c) d = std::min(d, dist(m.x, m.y, ci.x, ci.y));
        if (d > 14) continue;
        double s = d * 3 + cityStrength(ci) / 10.0 * ci.hp / std::max(1, cityMaxHP(ci)) - (old.target == ci.id ? 15 : 0);
        s += ci.walls / (aiBestSiege(c) >= 0 ? 40.0 : 8.0);  // walls are a job for siege engines: without them, look elsewhere
        {  // a city we cannot march to needs ships: much harder
            const City* from = nullptr;
            for (auto& m : cities)
                if (m.alive && m.owner == c && (!from || dist(m.x, m.y, ci.x, ci.y) < dist(from->x, from->y, ci.x, ci.y))) from = &m;
            Unit probe;
            probe.type = ID.uWarband;
            probe.owner = c;
            probe.x = from->x; probe.y = from->y;
            if (findPath(probe, ci.x, ci.y, true).empty()) s += 60;
            int ways = 0;  // a city with almost no land around it can hardly be stormed
            Pt nb[6];
            int nn = neighbors(ci.x, ci.y, nb);
            for (int k = 0; k < nn; k++) if (!isWater(nb[k].x, nb[k].y) && !at(nb[k].x, nb[k].y).mountain) ways++;
            if (ways < 2) s += 30;
        }
        if (s < bs) { bs = s; best = ci.id; }
    }
    if (best < 0) { aiPlans[c] = P; return; }
    const City& T = cities[best];
    P.target = best;
    const City* home = nullptr;
    for (auto& m : cities)
        if (m.alive && m.owner == c && (!home || dist(m.x, m.y, T.x, T.y) < dist(home->x, home->y, T.x, T.y))) home = &m;
    P.rx = home->x; P.ry = home->y;
    Unit probe;
    probe.type = ID.uWarband;
    probe.owner = c;
    probe.x = home->x; probe.y = home->y;
    std::vector<Pt> path = findPath(probe, T.x, T.y, true);
    if (path.size() >= 4) { P.rx = path[path.size() - 4].x; P.ry = path[path.size() - 4].y; }
    for (auto& u : units) {
        if (!u.alive || u.owner != c || u.hp < 50) continue;
        const UnitDef& ud = g_units[u.type];
        bool breaker = ud.cls == UnitClass::Siege || (ud.air() && !ud.interceptor && dist(u.x, u.y, T.x, T.y) <= ud.range) ||
                       (ud.naval() && ud.ranged() && dist(u.x, u.y, T.x, T.y) <= 4);
        if (ud.air() || ud.naval()) { if (breaker) P.siege++; continue; }
        if (!ud.landMilitary() || ud.cls == UnitClass::Recon) continue;
        if (dist(u.x, u.y, P.rx, P.ry) <= 3 || dist(u.x, u.y, T.x, T.y) <= 3) {
            P.army++;
            if (breaker) P.siege++;
        }
    }
    P.need = 3 + T.pop / 3 + (skillOf(c) >= 3 ? 0 : 1);
    // walls: bring siege engines (or bombers, or warships), if we can build any
    P.siegeNeed = T.walls > 0 ? std::min(3, 1 + T.walls / 200) : 0;
    if (P.siegeNeed > 0 && aiBestSiege(c) < 0) {  // no siege engines yet: archers will have to wear the walls down
        P.siege = 0;
        for (auto& u : units)
            if (u.alive && u.owner == c && g_units[u.type].landMilitary() && g_units[u.type].ranged() && u.hp >= 50 &&
                (dist(u.x, u.y, P.rx, P.ry) <= 3 || dist(u.x, u.y, T.x, T.y) <= 3))
                P.siege++;
        P.siegeNeed = std::min(4, 2 + T.walls / 100);
    }
    bool ready = P.army >= P.need && P.siege >= P.siegeNeed;
    P.assault = old.target == best && old.assault ? P.army >= std::max(2, P.need - 2) : ready;
    aiPlans[c] = P;
}

bool Game::aiArmyUnit(Unit& uref) {
    int uid = uref.id;
    auto U = [&]() -> Unit& { return units[uid]; };
    int c = U().owner;
    const UnitDef& d = g_units[U().type];
    int sk = skillOf(c);
    if (U().moves <= 0) return true;
    auto odds = [&](const Unit& e) {  // expected damage we deal / take
        double A = unitStrength(U(), true, d.ranged(), U().x, U().y), D = unitStrength(e, false, false, e.x, e.y);
        return std::make_pair(combatDamage(A, D), d.ranged() || g_units[e.type].civilian() ? 0 : combatDamage(D, A));
    };
    // 1. strikes with good odds on anything in reach
    {
        int bx = -1, by = -1;
        double bv = 0;
        for (auto& e : units) {
            if (!e.alive || !atWar(c, e.owner) || !canAttack(U(), e.x, e.y)) continue;
            auto o = odds(e);
            bool kill = o.first >= e.hp;
            double v = kill ? 300 + o.first : o.first - o.second * 1.2;
            if (g_units[e.type].civilian()) v = 250;
            v += aiThreatBonus(c, e);  // engines and archers at our own walls first
            if (!d.ranged() && !kill && o.second >= U().hp - 10) continue;  // would die or nearly
            if (v > bv) { bv = v; bx = e.x; by = e.y; }
        }
        // siege engines save their shots for the target's walls when they can reach them
        bool wallsFirst = d.cls == UnitClass::Siege && c < (int)aiPlans.size() && aiPlans[c].target >= 0 && aiPlans[c].assault &&
                          canAttack(U(), cities[aiPlans[c].target].x, cities[aiPlans[c].target].y);
        if (wallsFirst) { attack(U(), cities[aiPlans[c].target].x, cities[aiPlans[c].target].y); return true; }
        if (bx >= 0 && (bv > 0 || d.ranged())) { attack(U(), bx, by); return true; }
        if (d.ranged())
            for (auto& ci : cities)
                if (ci.alive && canAttack(U(), ci.x, ci.y)) { attack(U(), ci.x, ci.y); return true; }
    }
    // 2. break sieges of our own cities - unless this unit is in the middle of storming one of theirs
    {
        bool storming = c < (int)aiPlans.size() && aiPlans[c].target >= 0 && aiPlans[c].assault &&
                        dist(U().x, U().y, cities[aiPlans[c].target].x, cities[aiPlans[c].target].y) <= 4;
        if (!storming && aiRelieveSiege(U())) return true;
        if (!U().alive) return true;
    }
    // 3. drive out intruders in our own lands
    {
        int bx = -1, by = -1, bd = 99;
        for (auto& e : units) {
            if (!e.alive || !atWar(c, e.owner) || !g_units[e.type].military()) continue;
            if (at(e.x, e.y).owner != c) continue;
            int dd = dist(e.x, e.y, U().x, U().y);
            if (dd > 5 || dd >= bd) continue;
            auto o = odds(e);
            if (o.first < o.second && e.hp > 40) continue;
            bd = dd; bx = e.x; by = e.y;
        }
        if (bx >= 0) {
            std::vector<Pt> p = findPath(U(), bx, by, true);
            if (p.size() >= 2) {
                Pt stand = p[p.size() - 1 - std::min((int)p.size() - 1, d.ranged() ? d.range : 1)];
                U().order = ORD_GOTO; U().gx = stand.x; U().gy = stand.y;
                continueGoto(U());
                if (U().alive && U().order == ORD_GOTO) U().order = ORD_NONE;
                return true;
            }
        }
    }
    // 4. the war plan
    if (c >= (int)aiPlans.size() || aiPlans[c].target < 0) return false;
    const AIPlan& P = aiPlans[c];
    const City& T = cities[P.target];
    if (!T.alive || !atWar(c, T.owner)) return false;
    int dT = dist(U().x, U().y, T.x, T.y);
    if (dT > 1 && isCoastal(T.x, T.y)) {  // across the sea: go by ship
        Unit probe = U();
        if (findPath(probe, T.x, T.y, true).empty()) return aiFerry(U(), T.x, T.y);
    }
    if (!P.assault) {
        if (!aiMoveNear(U(), P.rx, P.ry, 0, 2) && U().alive) U().order = ORD_FORTIFY;  // gathered: wait for the rest of the army
        return true;
    }
    // assault: each unit to its own place - melee beside the city, siege and archers within range
    int want = d.ranged() ? d.range : 1;
    if (dT > want) {
        int bx = U().x, by = U().y;
        bool going = aiMoveNear(U(), T.x, T.y, d.ranged() ? want : 1, want);  // archers and engines stand back, at their full range
        if (!U().alive) return true;
        if (!going || (U().x == bx && U().y == by)) {
            // no way through: the defenders around the city are in the way - fight through them
            Unit* e = nullptr;
            for (auto& o : units)
                if (o.alive && atWar(c, o.owner) && g_units[o.type].military() && !g_units[o.type].air() && !g_units[o.type].naval() &&
                    dist(o.x, o.y, T.x, T.y) <= 4 && (!e || dist(o.x, o.y, U().x, U().y) < dist(e->x, e->y, U().x, U().y)))
                    e = &o;
            if (e) {
                int ex = e->x, ey = e->y;
                if (canAttack(U(), ex, ey)) {
                    auto o = odds(*e);
                    if (d.ranged() || o.second < U().hp - 25 || o.first >= e->hp) { attack(U(), ex, ey); return true; }
                    U().order = ORD_FORTIFY;
                    return true;
                }
                if (U().moves > 0 && !aiMoveNear(U(), ex, ey, 1, d.ranged() ? want : 1) && U().alive && U().order != ORD_GOTO)
                    aiMoveNear(U(), T.x, T.y, want + 1, want + 3);
                return true;
            }
            if (!going) aiMoveNear(U(), T.x, T.y, want + 1, want + 3);  // every place is taken: wait close by for one to free up
            return true;
        }
    }
    if (!U().alive || U().moves <= 0 || !canAttack(U(), T.x, T.y)) return true;
    if (d.ranged()) { attack(U(), T.x, T.y); return true; }  // siege engines and archers pound the walls, then the city
    if (T.walls > 0) { U().order = ORD_FORTIFY; return true; }  // wait for the breach: storming standing walls is suicide
    double A = unitStrength(U(), true, false, U().x, U().y) * 1.5;
    int taken = combatDamage(cityStrength(T), A);
    int dealt = combatDamage(A, cityStrength(T));
    bool capture = dealt >= T.hp;
    if (capture || U().hp - taken >= (sk >= 3 ? 30 : 25)) attack(U(), T.x, T.y);
    else U().order = ORD_FORTIFY;
    return true;
}

// Tiles civ c would like roads on: the shortest web that joins all of its cities, and its
// overland trade routes. Worked out once a turn.
const std::vector<uint8_t>& Game::aiRoadWant(int c) const {
    if (roadWant.size() != civs.size()) {
        roadWant.assign(civs.size(), {});
        roadWantTurn.assign(civs.size(), -1);
    }
    std::vector<uint8_t>& w = roadWant[c];
    if (roadWantTurn[c] == turn && (int)w.size() == W * H) return w;
    roadWantTurn[c] = turn;
    w.assign(W * H, 0);
    // the shortest web of roads that joins them all up: the nearest pairs first, unless already joined
    struct Link { int d, a, b; };
    std::vector<Link> links;
    std::vector<int> group(cities.size());
    for (size_t i = 0; i < cities.size(); i++) group[i] = (int)i;
    for (auto& a : cities)
        for (auto& b : cities)
            if (a.alive && b.alive && a.owner == c && b.owner == c && a.id < b.id && dist(a.x, a.y, b.x, b.y) < 13) links.push_back({dist(a.x, a.y, b.x, b.y), a.id, b.id});
    std::sort(links.begin(), links.end(), [](const Link& p, const Link& q) { return p.d != q.d ? p.d < q.d : p.a != q.a ? p.a < q.a : p.b < q.b; });
    for (auto& l : links) {
        int ga = group[l.a], gb = group[l.b];
        if (ga == gb) continue;
        std::vector<int> path = tradePath(c, l.a, l.b, false);
        if (path.empty()) continue;
        for (int ti : path) w[ti] = 1;
        for (int& x : group) if (x == gb) x = ga;
    }
    for (auto& r : routes)
        if (r.owner == c && !r.sea)
            for (int ti : r.path) w[ti] = 1;
    return w;
}

int Game::aiBestSiege(int c) const {
    int best = -1;
    for (int u : availableUnits(c)) {
        const UnitDef& d = g_units[u];
        if (d.cls != UnitClass::Siege) continue;
        if (best < 0 || d.rstr > g_units[best].rstr) best = u;
    }
    return best;
}

// Head for the nearest free tile (no other unit there or bound there) between minD and maxD tiles of (tx, ty).
bool Game::aiMoveNear(Unit& uref, int tx, int ty, int minD, int maxD) {
    int uid = uref.id;
    auto U = [&]() -> Unit& { return units[uid]; };
    int c = U().owner;
    // archers and siege engines may stand a tile further off where a spotter or a hill gives them the reach
    const UnitDef& ud = g_units[U().type];
    bool stretch = ud.ranged() && ud.spotted() && maxD >= ud.range;
    auto bandMax = [&](int x, int y) { return stretch ? maxD + attackRange(U(), x, y, tx, ty) - ud.range : maxD; };
    int d0 = dist(U().x, U().y, tx, ty);
    if (d0 >= minD && d0 <= bandMax(U().x, U().y)) return false;
    // a place another of our units is heading for is taken - if that unit is nearer to it than we are
    std::vector<uint8_t> claimed(W * H, 0);
    for (auto& o : units)
        if (o.alive && o.id != uid && o.owner == c && o.order == ORD_GOTO && inMap(o.gx, o.gy) &&
            dist(o.x, o.y, o.gx, o.gy) <= dist(U().x, U().y, o.gx, o.gy))
            claimed[idx(o.gx, o.gy)] = 1;
    // breadth-first over the tiles this unit can walk, nearest first
    std::vector<int> steps(W * H, -1);
    std::vector<int> q;
    q.push_back(idx(U().x, U().y));
    steps[q[0]] = 0;
    std::vector<int> cands;  // free places in the band, nearest first
    for (size_t h = 0; h < q.size() && cands.size() < 8; h++) {
        int cur = q[h], cx = cur % W, cy = cur / W;
        if (steps[cur] >= 30) continue;
        Pt nb[6];
        int n = neighbors(cx, cy, nb);
        for (int k = 0; k < n; k++) {
            int ni = idx(nb[k].x, nb[k].y);
            if (steps[ni] >= 0) continue;
            if (moveCost(U(), cx, cy, nb[k].x, nb[k].y) < 0 || isWater(nb[k].x, nb[k].y)) continue;
            if (cityAt(nb[k].x, nb[k].y) && cityAt(nb[k].x, nb[k].y)->owner != c) continue;
            steps[ni] = steps[cur] + 1;
            bool free = canEnter(U(), nb[k].x, nb[k].y) && !claimed[ni];
            int dd = dist(nb[k].x, nb[k].y, tx, ty);
            if (free && dd >= minD && dd <= bandMax(nb[k].x, nb[k].y)) cands.push_back(ni);
            bool foe = false;  // walking through our own units is fine; through the enemy's, not
            forUnitsAt(nb[k].x, nb[k].y, [&](const Unit& o) { if (o.owner != c) foe = true; });
            if (!foe) q.push_back(ni);
        }
    }
    int goal = -1;
    for (int ci : cands) {  // the first one there is really a way to
        Unit probe = U();
        if (!findPath(probe, ci % W, ci / W).empty()) { goal = ci; break; }
    }
    if (goal < 0) return false;
    U().order = ORD_GOTO;
    U().gx = goal % W;
    U().gy = goal / W;
    continueGoto(U());
    if (U().alive && U().order == ORD_GOTO && U().x == U().gx && U().y == U().gy) U().order = ORD_NONE;
    return true;
}

// ============================================================ defending against sieges
// Each of civ c's cities: the enemy might camped within 3 tiles, with siege engines, archers and warships
// that can reach the walls counting half again, against our own might within 2 tiles and the city's own.
void Game::aiAssessSieges(int c) {
    aiSiege.assign(cities.size(), SiegeInfo());
    for (auto& ci : cities) {
        if (!ci.alive || ci.owner != c) continue;
        SiegeInfo& s = aiSiege[ci.id];
        for (auto& u : units) {
            if (!u.alive) continue;
            const UnitDef& d = g_units[u.type];
            if (!d.military() || d.air()) continue;
            int dd = dist(u.x, u.y, ci.x, ci.y);
            if (dd > 3) continue;
            int pow = std::max(d.str, d.rstr) * std::max(10, u.hp) / 100;
            if (atWar(c, u.owner)) {
                bool reach = d.ranged() && dd <= d.range;
                s.enemy += reach ? pow * 3 / 2 : pow;
                if (reach) s.shooters++;
            } else if (u.owner == c && dd <= 2 && d.landMilitary()) s.own += pow;
        }
        if (s.enemy > 0) s.own += (int)(cityStrength(ci) * (ci.walls > 0 ? 1.0 : 0.5) * ci.hp / std::max(1, cityMaxHP(ci)));
    }
}

int Game::aiThreatBonus(int c, const Unit& e) const {
    const UnitDef& d = g_units[e.type];
    if (!d.military()) return 0;
    int best = 0;
    for (auto& ci : cities) {
        if (!ci.alive || ci.owner != c) continue;
        int dd = dist(e.x, e.y, ci.x, ci.y);
        if (dd > 3) continue;
        int v = d.cls == UnitClass::Siege ? 90 : d.ranged() && dd <= d.range ? 50 : dd <= 1 ? 30 : 10;
        if (ci.walls <= 0 && dd <= 1 && !d.ranged()) v = 70;  // at the breach: the next blow takes the city
        best = std::max(best, v);
    }
    return best;
}

// A unit near one of our besieged cities marches to break the siege: first at the engines and archers
// pounding the walls, standing where it can strike them. Returns true if it moved (or struck).
bool Game::aiRelieveSiege(Unit& uref) {
    int uid = uref.id;
    auto U = [&]() -> Unit& { return units[uid]; };
    int c = U().owner;
    const UnitDef& d = g_units[U().type];
    if (U().moves <= 0 || !d.landMilitary() || U().hp < 45) return false;
    if (const City* h = cityAt(U().x, U().y); h && h->owner == c) {  // the last soldier in a city stays in it
        int n = 0;
        for (auto& o : units) if (o.alive && o.owner == c && o.x == U().x && o.y == U().y && g_units[o.type].landMilitary()) n++;
        if (n <= 1) return false;
    }
    // the city in the worst trouble within 8 tiles that still needs help
    const City* worst = nullptr;
    int wv = 0;
    for (auto& ci : cities) {
        const SiegeInfo* si = aiSiegeOf(ci);
        if (!si || ci.owner != c) continue;
        int dd = dist(ci.x, ci.y, U().x, U().y);
        if (dd > 8 || si->enemy * 10 <= si->own * 6) continue;  // holding well enough without us
        int v = si->enemy - si->own / 2 + si->shooters * 10 + (ci.walls <= 0 ? 40 : 0) - dd * 4;
        if (v > wv) { wv = v; worst = &ci; }
    }
    if (!worst) return false;
    // the besieger to go for: engines and archers first, the nearest of them
    const Unit* tgt = nullptr;
    int tv = -1000;
    for (auto& e : units) {
        if (!e.alive || !atWar(c, e.owner) || !g_units[e.type].military() || g_units[e.type].air() || g_units[e.type].naval()) continue;
        if (dist(e.x, e.y, worst->x, worst->y) > 3) continue;
        int v = aiThreatBonus(c, e) - dist(e.x, e.y, U().x, U().y) * 12 - e.hp / 4;
        if (v > tv) { tv = v; tgt = &e; }
    }
    if (!tgt) return false;
    int ex = tgt->x, ey = tgt->y;
    if (canAttack(U(), ex, ey)) {
        double A = unitStrength(U(), true, d.ranged(), U().x, U().y), D = unitStrength(*tgt, false, false, ex, ey);
        int dealt = combatDamage(A, D), taken = d.ranged() ? 0 : combatDamage(D, A);
        if (d.ranged() || dealt >= tgt->hp || taken < U().hp - 30) { attack(U(), ex, ey); return true; }
    }
    int bx = U().x, by = U().y;
    bool going = aiMoveNear(U(), ex, ey, d.ranged() ? 2 : 1, d.ranged() ? d.range : 1);
    if (!U().alive) return true;
    if (going && U().moves > 0 && canAttack(U(), ex, ey)) {
        // arrived with moves to spare: strike now
        const Unit* t2 = nullptr;
        for (auto& e : units) if (e.alive && e.x == ex && e.y == ey && atWar(c, e.owner) && g_units[e.type].military()) { t2 = &e; break; }
        if (t2) {
            double A = unitStrength(U(), true, d.ranged(), U().x, U().y), D = unitStrength(*t2, false, false, ex, ey);
            int taken = d.ranged() ? 0 : combatDamage(D, A);
            if (d.ranged() || taken < U().hp - 30) attack(U(), ex, ey);
        }
    }
    return going || U().x != bx || U().y != by;
}

// ============================================================ spotters
int Game::aiBestSpotter(int c) const {
    int best = -1;
    for (int u : availableUnits(c))
        if (g_units[u].support() && (best < 0 || g_units[u].cost > g_units[best].cost)) best = u;
    return best;
}

// A spotter rides with the archers and siege engines nearest the enemy: on the same tile as one of them
// (safe behind it), where the rest of the battery is close. Alone with an enemy near, it runs home.
void Game::aiSpotter(Unit& uref) {
    int uid = uref.id;
    auto U = [&]() -> Unit& { return units[uid]; };
    int c = U().owner;
    if (U().moves <= 0) return;
    bool guarded = militaryAt(U().x, U().y) && militaryAt(U().x, U().y)->owner == c;
    bool danger = false;
    for (auto& e : units)
        if (e.alive && atWar(c, e.owner) && g_units[e.type].military() && !g_units[e.type].air() && dist(e.x, e.y, U().x, U().y) <= 2) danger = true;
    // the battery to join: a shooter with no spotter yet, nearest an enemy, and near us
    const Unit* best = nullptr;
    int bv = -(1 << 30);
    for (auto& s : units) {
        if (!s.alive || s.owner != c || !g_units[s.type].spotted() || !g_units[s.type].ranged() || s.carrier >= 0) continue;
        int dd = dist(s.x, s.y, U().x, U().y);
        if (dd > 15) continue;
        bool served = false;
        for (auto& o : units)
            if (o.alive && o.id != uid && o.owner == c && g_units[o.type].support() && dist(o.x, o.y, s.x, s.y) <= 1) served = true;
        if (served) continue;
        int foe = 99;
        for (auto& ci : cities) if (ci.alive && atWar(c, ci.owner)) foe = std::min(foe, dist(ci.x, ci.y, s.x, s.y));
        for (auto& e : units)
            if (e.alive && atWar(c, e.owner) && g_units[e.type].military() && !g_units[e.type].air()) foe = std::min(foe, dist(e.x, e.y, s.x, s.y));
        int near = 0;  // other shooters it would also serve
        for (auto& o : units)
            if (o.alive && o.id != s.id && o.owner == c && g_units[o.type].spotted() && g_units[o.type].ranged() && dist(o.x, o.y, s.x, s.y) <= 1) near++;
        int v = -foe * 6 - dd * 4 + near * 10;
        if (v > bv) { bv = v; best = &s; }
    }
    if (best) {
        int bx = best->x, by = best->y;
        if (U().x == bx && U().y == by) { U().order = ORD_NONE; return; }
        Unit probe = U();
        if (canEnter(probe, bx, by) && !findPath(probe, bx, by).empty()) {
            U().order = ORD_GOTO; U().gx = bx; U().gy = by;
            continueGoto(U());
            return;
        }
    }
    if (danger && !guarded) {  // caught in the open: back to the nearest city of ours
        const City* home = nullptr;
        for (auto& ci : cities)
            if (ci.alive && ci.owner == c && (!home || dist(ci.x, ci.y, U().x, U().y) < dist(home->x, home->y, U().x, U().y))) home = &ci;
        if (home && !(home->x == U().x && home->y == U().y)) { U().order = ORD_GOTO; U().gx = home->x; U().gy = home->y; continueGoto(U()); }
        return;
    }
    if (!best && !cityAt(U().x, U().y)) {  // nothing to do: wait in a city
        const City* home = nullptr;
        for (auto& ci : cities)
            if (ci.alive && ci.owner == c && (!home || dist(ci.x, ci.y, U().x, U().y) < dist(home->x, home->y, U().x, U().y))) home = &ci;
        if (home) { U().order = ORD_GOTO; U().gx = home->x; U().gy = home->y; continueGoto(U()); }
    } else if (!best) U().order = ORD_SLEEP;
}

// A Gatherer's turn: dig ruins, then improve the tiles our cities work, then build roads between them.
// Used by the AI and by the player's automated Gatherers.
bool Game::aiRoadWork(Unit& uref, bool wide) {
    int uid = uref.id;
    auto U = [&]() -> Unit& { return units[uid]; };
    int c = U().owner;
    std::vector<uint8_t> want = aiRoadWant(c);
    if (wide)  // a Gatherer told to see to the roads also mends every old one in our lands
        for (int i = 0; i < W * H; i++) if (tiles[i].road > 0 && tiles[i].owner == c) want[i] = 1;
    if (want[idx(U().x, U().y)] && roadOption(U()) >= 0) { startBuild(U(), IMP_ROAD); return true; }
    int bd = 99, rx = -1, ry = -1;
    for (int i = 0; i < W * H; i++) {
        if (!want[i]) continue;
        int x = i % W, y = i / W, dd = dist(U().x, U().y, x, y);
        if (dd >= bd || dd > (wide ? 40 : 12)) continue;
        Unit probe = U();
        probe.x = x; probe.y = y;
        if (roadOption(probe) < 0) continue;
        bool taken = false;
        for (auto& e : units)
            if (e.alive && e.id != uid && g_units[e.type].civilian() &&
                ((e.x == x && e.y == y) || (e.owner == c && e.order == ORD_GOTO && e.gx == x && e.gy == y))) { taken = true; break; }
        if (taken) continue;
        if (wide && findPath(U(), x, y).empty()) continue;
        bd = dd; rx = x; ry = y;
    }
    if (rx < 0) return false;
    U().order = ORD_GOTO; U().gx = rx; U().gy = ry;
    continueGoto(U());
    if (U().alive && U().x == rx && U().y == ry && U().moves > 0 && roadOption(U()) >= 0) startBuild(U(), IMP_ROAD);
    return true;
}

// The player's order "Road to": build a road tile by tile along the best way to the goal.
bool Game::roadRoute(Unit& uref) {
    int uid = uref.id;
    auto U = [&]() -> Unit& { return units[uid]; };
    int c = U().owner;
    for (int guard = 0; guard < 12; guard++) {
        if (roadOption(U()) >= 0) {
            if (U().moves <= 0) return true;
            startBuild(U(), IMP_ROAD);
            return true;
        }
        std::vector<int> path = roadPath(c, U().x, U().y, U().routeX, U().routeY);
        int next = -1;
        for (size_t k = 1; k < path.size() && next < 0; k++) {
            Unit probe = U();
            probe.x = path[k] % W; probe.y = path[k] / W;
            if (roadOption(probe) >= 0) next = path[k];
        }
        if (next < 0) return false;
        int nx = next % W, ny = next / W;
        if (findPath(U(), nx, ny).empty()) return true;  // someone is in the way: wait for them
        U().order = ORD_GOTO; U().gx = nx; U().gy = ny;
        continueGoto(U());
        if (!U().alive) return true;
        U().order = ORD_NONE;
        if (U().x != nx || U().y != ny || U().moves <= 0) return true;
    }
    return true;
}

void Game::aiWorker(Unit& uref) {
    int uid = uref.id;
    auto U = [&]() -> Unit& { return units[uid]; };
    if (!U().alive) return;
    int c = U().owner;
    int fo = at(U().x, U().y).fallout;
    if (excavateTier(U()) >= 0 && (fo <= 1 || U().hp > 70)) { startExcavate(U()); return; }
    if (U().order == ORD_GOTO) {
        continueGoto(U());
        if (U().order == ORD_GOTO) return;
    }
    if (excavateTier(U()) >= 0 && (fo <= 1 || U().hp > 70)) { startExcavate(U()); return; }
    if (U().hp < 50 && fo > 0) {
        // flee the fallout
        for (auto& ci : cities)
            if (ci.alive && ci.owner == c) { U().order = ORD_GOTO; U().gx = ci.x; U().gy = ci.y; continueGoto(U()); return; }
    }
    // look for ruins to excavate
    int bestD = 99, tx = -1, ty = -1;
    for (auto& s : sites) {
        int dd = dist(U().x, U().y, s.x, s.y);
        if (dd >= bestD || dd > 14) continue;
        const Tile& t = at(s.x, s.y);
        if (excavateTierFor(c, s.x, s.y) < 0 || t.fallout > 2 || (t.fallout == 2 && U().hp < 90)) continue;
        if (t.owner >= 0 && t.owner != c) continue;
        bool danger = false, taken = false;
        for (auto& e : units) {
            if (!e.alive) continue;
            if (atWar(c, e.owner) && dist(e.x, e.y, s.x, s.y) <= 2) danger = true;
            if (e.id != uid && e.x == s.x && e.y == s.y && g_units[e.type].civilian()) taken = true;
            if (e.id != uid && e.owner == c && e.order == ORD_GOTO && e.gx == s.x && e.gy == s.y && g_units[e.type].civilian()) taken = true;
        }
        if (danger || taken) continue;
        if (findPath(U(), s.x, s.y).empty()) continue;
        bestD = dd; tx = s.x; ty = s.y;
    }
    if (tx >= 0) {
        U().order = ORD_GOTO; U().gx = tx; U().gy = ty;
        continueGoto(U());
        if (U().x == tx && U().y == ty && excavateTier(U()) >= 0) startExcavate(U());
        return;
    }
    if (canDecon(U()) && at(U().x, U().y).owner == c) { startDecon(U()); return; }
    auto pickImp = [&](const std::vector<int>& opts) {
        const Tile& here = at(U().x, U().y);
        int pref = resourceImp(here.res);
        if (resourceVisible(c, U().x, U().y)) for (int o : opts) if (o == pref) return o;
        for (int want : {IMP_MINE, IMP_FARM, IMP_LUMBER, IMP_PASTURE, IMP_TRADEPOST})
            for (int o : opts) if (o == want) return o;
        return opts.empty() ? -1 : opts[0];
    };
    // improve here?
    {
        std::vector<int> opts = buildOptions(U());
        const Tile& t = at(U().x, U().y);
        if (!opts.empty() && (t.imp == IMP_NONE || opts[0] == neededImp(c, U().x, U().y)) && t.city >= 0) { startBuild(U(), pickImp(opts)); return; }
    }
    std::vector<int> noWay;  // places we cannot get to
    for (int tries = 0; tries < 6; tries++) {
    bestD = 99; tx = -1;
    for (auto& ci : cities) {
        if (!ci.alive || ci.owner != c) continue;
        std::vector<int> cand = ci.worked;
        for (auto& p : ring(ci.x, ci.y, 3))  // unimproved resources in territory are worth it too
            if (at(p.x, p.y).city == ci.id && resourceVisible(c, p.x, p.y)) cand.push_back(idx(p.x, p.y));
        for (int wi : cand) {
            int x = wi % W, y = wi / W;
            const Tile& t = at(x, y);
            int need = neededImp(c, x, y);
            if (need != IMP_NONE && !hasTech(c, g_improvements[need].techId)) need = IMP_NONE;
            if (t.imp != IMP_NONE && need == IMP_NONE) continue;
            if (std::find(noWay.begin(), noWay.end(), wi) != noWay.end()) continue;
            int dd = dist(U().x, U().y, x, y);
            if (need != IMP_NONE) {  // a resource lying idle comes first, above all one we do not have at all
                int kind = g_resources[t.res].kind;
                dd -= (kind == RK_LUXURY || kind == RK_STRATEGIC) && !hasResource(c, t.res) ? 12 : 5;
            }
            if (dd >= bestD) continue;
            Unit probe = U();
            probe.x = x; probe.y = y;
            if (buildOptions(probe).empty()) continue;
            bool taken = false;
            for (auto& e : units)
                if (e.alive && e.id != uid && e.owner == c && g_units[e.type].civilian() &&
                    ((e.x == x && e.y == y) || (e.order == ORD_GOTO && e.gx == x && e.gy == y))) taken = true;
            if (taken) continue;
            bestD = dd; tx = x; ty = y;
        }
    }
    if (tx < 0 || (tx == U().x && ty == U().y) || !findPath(U(), tx, ty).empty()) break;
    noWay.push_back(idx(tx, ty));
    tx = -1;
    }
    if (tx >= 0) {
        if (tx == U().x && ty == U().y) { startBuild(U(), pickImp(buildOptions(U()))); return; }
        U().order = ORD_GOTO; U().gx = tx; U().gy = ty;
        continueGoto(U());
        if (U().x == tx && U().y == ty && U().moves > 0) {
            std::vector<int> o = buildOptions(U());
            if (!o.empty()) startBuild(U(), pickImp(o));
        }
        return;
    }
    // nothing to improve: build roads linking our cities and along our trade routes
    if (aiRoadWork(U(), false)) return;
    U().order = ORD_SKIP;
    return;
}
