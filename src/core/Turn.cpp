#include <cmath>
// Rebirth of Civilisation - turn processing, the Fall, diplomacy, ferals and victory
// SPDX-License-Identifier: MIT
#include "Game.h"

void revealAround(Game& g, int c, int x, int y, int r) {
    Civ& cv = g.civs[c];
    for (auto& p : g.ring(x, y, r)) {
        int i = g.idx(p.x, p.y);
        cv.visible[i] = 1;
        cv.explored[i] = 1;
    }
    g.discoverNaturals(c, x, y, r);
    // meet anyone we can now see
    for (auto& u : g.units)
        if (u.alive && u.owner != c && u.owner >= FIRST_PRIMATE_CIV && !cv.met[u.owner] && g.dist(u.x, u.y, x, y) <= r)
            g.meet(c, u.owner);
    for (auto& ci : g.cities)
        if (ci.alive && ci.owner != c && !cv.met[ci.owner] && g.dist(ci.x, ci.y, x, y) <= r) g.meet(c, ci.owner);
}

void Game::updateVisibility(int c) {
    Civ& cv = civs[c];
    std::fill(cv.visible.begin(), cv.visible.end(), 0);
    for (auto& u : units)
        if (u.alive && u.owner == c) revealAround(*this, c, u.x, u.y, sightRange(u));
    for (auto& ci : cities)
        if (ci.alive && ci.owner == c) revealAround(*this, c, ci.x, ci.y, 3);
}

void Game::updateAllVisibility() {
    for (int c = FIRST_PRIMATE_CIV; c < (int)civs.size(); c++)
        if (civs[c].alive) updateVisibility(c);
}

void Game::meet(int a, int b) {
    if (a == b || a < FIRST_PRIMATE_CIV || b < FIRST_PRIMATE_CIV) return;
    if (civs[a].met[b]) return;
    if (isMinor(a) && isMinor(b)) { civs[a].met[b] = civs[b].met[a] = 1; return; }
    civs[a].met[b] = civs[b].met[a] = 1;
    for (int k = 0; k < 2; k++) {
        int m = k ? b : a, t = k ? a : b;
        if (!isMajor(m) || !isMinor(t)) continue;
        bool first = civs[t].firstMet < 0;
        if (first) { civs[t].firstMet = m; addInfluence(m, t, 15); }
        notify(m, "You have met " + tribeTitle(t) + ", a " + TRIBE_KIND_NAMES[g_tribes[civs[t].tribe].kind] + " tribe. " + tribeBonusText(t) +
                               (first ? ". As the first to meet them you start with 15 influence." : ". See the Tribes screen."));
    }
    if (isMinor(a) || isMinor(b)) return;
    notify(a, "You have met the " + civs[b].name + ", led by " + civs[b].leader + ".");
    notify(b, "You have met the " + civs[a].name + ", led by " + civs[a].leader + ".");
}

void Game::declareWar(int a, int b, bool honouringPact) {
    if (a == b || civs[a].war[b]) return;
    if (isMajor(a) && isMinor(b) && resolutionActive(RS_TRIBES)) return;  // the World Council protects the tribes
    if (isMajor(a)) civs[a].lastAggression = turn;
    if (council.formed && council.chair == a && isMajor(b) && !sanctioned(b) && civs[b].lastAggression < turn - dur(10)) {  // the chair attacking a member: abuse of their office
        if ((int)council.abuse.size() < (int)civs.size()) council.abuse.resize(civs.size(), 0);
        council.abuse[a] += 2;
        for (int v : viewers())
            notify(v, "The " + civs[a].name + ", chair of the World Council, declared war on a fellow member. Abuse of power: " + std::to_string(council.abuse[a]) +
                          " of " + std::to_string(ABUSE_BAR) + ".");
    }
    bool friends = hasAgreement(AG_FRIENDSHIP, a, b) || hasAgreement(AG_DEFENSIVE, a, b);
    auto pactWithAttacker = [&](int x) { return hasAgreement(AG_DEFENSIVE, a, x); };
    if (a >= FIRST_PRIMATE_CIV && b >= FIRST_PRIMATE_CIV) addConduct(a, warConductCost(a, b) + (friends ? 10 : 0));  // judged before the war begins
    civs[a].war[b] = civs[b].war[a] = 1;
    if (isMajor(a) && isMajor(b)) histEvent(HK_WAR, a, b, -1, -1, "The " + civs[a].name + " declared war on the " + civs[b].name + ".");
    statWars++;
    civs[a].warsDeclared++;
    civs[a].warSince[b] = civs[b].warSince[a] = turn;
    meet(a, b);
    if (isMinor(a) || isMinor(b)) {  // a war with a tribe
        if (isMajor(a)) tribeDeclaredOn(a, b);
        cancelRoutesBetween(a, b, "war broke out between the " + civs[a].name + " and the " + civs[b].name);
        notify(a, "You declared war on " + tribeTitle(b) + ".");
        if (isMinor(a) && civs[a].ally >= 0)
            notify(b, tribeTitle(a) + " have joined their allies, the " + civs[civs[a].ally].name + ", in the war against you.");
        else popup(b, POP_WAR, "War!", "The " + civs[a].name + " have declared war on " + tribeTitle(b) + "!");
        for (int v : viewers())
            if (v != a && v != b && isMajor(a) && civs[v].met[a] && civs[v].met[b]) notify(v, "The " + civs[a].name + " declared war on " + tribeTitle(b) + ".");
        return;
    }
    // diplomacy: the victim remembers; betraying a friend shocks everyone
    if (b < (int)civs[a].grievance.size() && a >= FIRST_PRIMATE_CIV && b >= FIRST_PRIMATE_CIV) {
        civs[b].grievance[a] += 30;
        if (friends) {
            civs[a].backstabs++;
            civs[b].grievance[a] += 40;
            for (int x = FIRST_PRIMATE_CIV; x < (int)civs.size(); x++)
                if (x != a && x != b && civs[x].met[a]) civs[x].grievance[a] += 12;
            notify(b, "The " + civs[a].name + " have betrayed your friendship!");
        }
        endAgreements(a, b);
        cancelRoutesBetween(a, b, "war broke out between the " + civs[a].name + " and the " + civs[b].name);
    }
    popup(b, POP_WAR, "War!", civs[a].leader + " of the " + civs[a].name + " has declared war on you!");
    notify(a, "You declared war on the " + civs[b].name + ".");
    for (int v : viewers())
        if (v != a && v != b && civs[v].met[a]) notify(v, "The " + civs[a].name + " declared war on the " + civs[b].name + ".");
    // defensive pacts: an attack on one is an attack on all of its partners. Coming to a partner's defence is no attack, so
    // it does not bring in the aggressor's own partners; and a partner of both sides stays out
    if (!honouringPact && a >= FIRST_PRIMATE_CIV && b >= FIRST_PRIMATE_CIV) {
        std::vector<int> allies;
        for (auto& ag : agreements)
            if (ag.kind == AG_DEFENSIVE && ag.until > turn && (ag.a == b || ag.b == b)) {
                int x = ag.a == b ? ag.b : ag.a;
                if (x != a && civs[x].alive && !civs[x].war[a] && !pactWithAttacker(x)) allies.push_back(x);
            }
        for (int x : allies) {
            if (civs[x].war[a]) continue;
            civs[x].peaceUntil[a] = civs[a].peaceUntil[x] = 0;  // the pact overrides any treaty
            popup(x, POP_WAR, "Your Pact Is Called Upon",
                                   "The " + civs[a].name + " attacked your partners, the " + civs[b].name + ". Honouring your defensive pact, you are now at war with the " + civs[a].name + ".");
            for (int v : viewers())
                if (v != x && civs[v].met[x]) notify(v, "Honouring their defensive pact, the " + civs[x].name + " join the war against the " + civs[a].name + ".");
            declareWar(x, a, true);
            civs[x].warsDeclared--;  // defending a partner is not warmongering
            civs[a].grievance[x] -= 30;
            civs[a].grievance[x] = std::max(0, civs[a].grievance[x]);
        }
    }
}

void Game::makePeace(int a, int b) {
    if (!civs[a].war[b]) return;
    civs[a].war[b] = civs[b].war[a] = 0;
    civs[a].warSince[b] = civs[b].warSince[a] = turn;
    if (isMajor(a) && isMajor(b)) histEvent(HK_PEACE, a, b, -1, -1, "The " + civs[a].name + " and the " + civs[b].name + " made peace.");
    if (a >= FIRST_PRIMATE_CIV && b >= FIRST_PRIMATE_CIV) {
        addConduct(a, -1);  // making peace
        addConduct(b, -1);
        civs[a].peaceUntil[b] = civs[b].peaceUntil[a] = turn + dur(10);
        expelUnits(a, b);
        expelUnits(b, a);
    }
    for (int v : viewers())
        if (v == a || v == b) notify(v, "Peace has been made between " + (isMinor(a) ? tribeTitle(a) : "the " + civs[a].name) + " and " + (isMinor(b) ? tribeTitle(b) : "the " + civs[b].name) + ".");
}

bool Game::proposePeace(int from, int to) {
    if (!civs[from].war[to]) return false;
    if (isMinor(to) || isMinor(from)) {  // tribes make peace once tempers cool and their allies agree
        int m = isMinor(to) ? from : to, t = isMinor(to) ? to : from;
        if (!isMajor(m) || !tribePeaceOk(m, t)) return false;
        makePeace(from, to);
        return true;
    }
    int len = turn - civs[to].warSince[from];
    int pf = militaryPower(from) + 5, pt = militaryPower(to) + 5;
    bool accept = len >= dur(8) && pt < pf * 1.5 && rng.chance(0.75);
    if (civs[to].primate >= 0 && g_primates[civs[to].primate].aggression <= 2 && len >= dur(4)) accept = true;
    if (!human(to) && to != player && skillOf(to) >= 1) accept = peaceValue(to, from) > 0 || (accept && peaceValue(to, from) > -60);
    if (human(from) && !human(to) && level().warPct < 50) accept = true;  // the easiest levels
    if (accept) makePeace(from, to);
    return accept;
}

// ------------------------------------------------------------ start of a civ's turn
void Game::beginTurn(int c) {
    for (auto& u : units) {
        if (!u.alive || u.owner != c) continue;
        if (!u.acted && u.hp < 100 && !isWater(u.x, u.y)) {
            int heal = 10;
            const City* ci = cityAt(u.x, u.y);
            if (ci && ci->owner == c) heal = 25;
            else if (at(u.x, u.y).owner == c) heal = 15;
            if (const PrimateDef* pd = primate(c)) heal += pd->healBonus;
            if (c >= FIRST_PRIMATE_CIV) heal += policyPct(c, PolicyEffect::Heal) + civs[c].fx.heal;
            for (auto& hc : cities)
                if (hc.alive && hc.owner == c && dist(hc.x, hc.y, u.x, u.y) <= 1) {
                    int h = buildingIndex("Hospital");
                    if (h >= 0 && hc.has[h]) heal = 100;
                }
            for (auto& m : units)  // a medic tends the unit and its neighbours
                if (m.alive && m.owner == c && hasPromo(m, PR_MEDIC) && dist(m.x, m.y, u.x, u.y) <= 1) { heal += 10; break; }
            u.hp = std::min(100, u.hp + heal);
        }
        // bands tend their sick and wounded even while on the move
        if (u.acted && u.hp < 100 && g_units[u.type].cls == UnitClass::Band && !at(u.x, u.y).fallout) u.hp = std::min(100, u.hp + 10);
        if (u.order == ORD_FORTIFY) u.fortTurns++;
        if (u.order == ORD_SKIP) u.order = ORD_NONE;
        u.acted = false;
        u.attacked = false;
        u.moves = maxMoves(u);
        if (u.order == ORD_SLEEP && u.hp < 100) {}  // keep sleeping
        // work orders keep the unit busy
        if (u.order == ORD_BUILD || u.order == ORD_EXCAVATE || u.order == ORD_DECON) u.moves = 0;
    }
    if (human(c)) {
        for (auto& u : units)
            if (u.alive && u.owner == c && u.order == ORD_GOTO) continueGoto(u);
        // wake sentries when enemies are near
        for (auto& u : units) {
            if (!u.alive || u.owner != c || u.order != ORD_SLEEP) continue;
            for (auto& e : units)
                if (e.alive && atWar(c, e.owner) && dist(e.x, e.y, u.x, u.y) <= 2) { u.order = ORD_NONE; break; }
        }
    }
}

// ------------------------------------------------------------ end of turn: everyone acts, then the world updates
void Game::endTurn() {
    if (gameOver && winner >= 0 && !settings.allAI) {
        // allow continued play after victory; nothing special
    }
    for (int c = FIRST_PRIMATE_CIV; c < (int)civs.size(); c++)
        if (civs[c].alive && human(c)) autoUnits(c);
    for (int c = FIRST_PRIMATE_CIV; c < (int)civs.size(); c++)
        if (civs[c].alive && !civs[c].player) {
            if (civs[c].minor) aiMinorTurn(c);
            else aiTurn(c);
        }
    feralTurn();
    tradeTurn();
    tribesTurn();
    religionTurn();
    councilTurn();
    cassandraCheck();
    volcanoTurn();
    regrowForage();
    for (int c = 0; c < (int)civs.size(); c++)
        if (civs[c].alive && !civs[c].humans) processCiv(c);

    if (turn < PROLOGUE_TURNS) humanNews();
    else if (turn == PROLOGUE_TURNS && !warHappened) triggerNuclearWar();
    if (warHappened) decayFallout();

    checkElimination();
    checkVictory();
    if (turn == PROLOGUE_TURNS) yearAF = 1;
    else if (turn > PROLOGUE_TURNS) yearAF += yearsPerTurn();
    turn++;
    diplomacyTurn();
    conquestTurn();
    for (int c = FIRST_PRIMATE_CIV - 1; c < (int)civs.size(); c++)
        if (civs[c].alive) beginTurn(c);
    updateAllVisibility();
    recordHistory();
}

void Game::processCiv(int c) {
    Civ& cv = civs[c];
    if (cv.feral) {
        processUnitsEndOfTurn(c);
        return;
    }
    if (isMajor(c)) { wearinessTurn(c); palaceTurn(c); }
    int sci = 0, cult = 0, gold = 0, prod = 0, faith = 0, sciRaw = 0;
    bool coin = hasGold(c), treasury = hasTreasury(c);
    for (auto& ci : cities) {
        if (!ci.alive || ci.owner != c) continue;
        processCity(ci);
        if (!ci.alive || ci.owner != c) continue;
        if (treasury) {
            if (!coin) gold += storesIncome(ci);  // before Currency, the treasury is food put by
            gold += prosperityOf(ci) + buildingStores(ci) - cityUpkeep(ci);
        }
        faith += ci.yields.faith;
        sciRaw += ci.sciRaw;
        sci += ci.yields.sci;
        cult += ci.yields.cult;
        if (coin) gold += ci.yields.gold;
        prod += ci.yields.prod;
    }
    processBands(c, sci, cult);
    cv.sciencePerTurn = sci;
    cv.culturePerTurn = cult;
    cv.goldPerTurn = cv.minor && !coin ? 0 : gold - unitUpkeep(c);  // tribes keep no food stores
    addScience(c, sci);
    cv.culture += cult;
    cv.cultureTotal += cult;
    if (cv.minor) cv.gold += cv.goldPerTurn;
    else bankIncome(c);
    payUpkeep(c);
    if (!cv.minor && !cv.player && !human(c)) aiTrimArmy(c);
    cv.faithPerTurn = faith;
    cv.faith += faith;
    cv.faithTotal += faith;
    cv.sciRawPerTurn = sciRaw;
    cv.zeal = isMajor(c) ? zealOf(c) : 0;
    cv.zealPenalty = zealToPenalty(cv.zeal);
    if (cv.minor) {  // tribes neither evolve nor suffer the disasters of the great powers
        processUnitsEndOfTurn(c);
        for (auto& ci : cities)
            if (ci.alive && ci.owner == c) aiCityStrike(ci);
        return;
    }
    greatTurn(c, sci, cult, cv.goldPerTurn, prod);
    disasterTurn(c);
    processEvolution(c);
    processUnitsEndOfTurn(c);
    for (auto& ci : cities)
        if (ci.alive && ci.owner == c && !civs[c].player) aiCityStrike(ci);  // human players aim their own strikes
}

void Game::processCity(City& city) {
    int c = city.owner;
    computeCity(city);
    reportMood(city);
    if (city.droughtTurns > 0) city.droughtTurns--;
    // growth
    city.food += city.foodSurplus;
    int need = growthThreshold(city.pop);
    if (city.food >= need) {
        city.pop++;
        city.food -= need;
        if (city.pop % 3 == 0) notify(c, city.name + " has grown to size " + std::to_string(city.pop) + ".", city.x, city.y);
    } else if (city.food < 0) {
        if (city.pop > 1) {
            city.pop--;
            notify(c, city.name + " is starving and has lost population!", city.x, city.y);
        }
        city.food = 0;
    }
    // production
    city.prod += city.yields.prod;
    if (city.buildKind == BK_NONE && !city.queue.empty()) startNextInQueue(city);
    if (city.buildKind != BK_NONE) {
        if (!canBuild(city, city.buildKind, city.buildId)) {
            // e.g. a wonder completed elsewhere, or settler at size 1 (wait in that case)
            bool settlerWait = city.buildKind == BK_UNIT && g_units[city.buildId].cls == UnitClass::Settler && city.pop < 2;
            if (!settlerWait) {
                if (city.buildKind == BK_BUILDING && g_buildings[city.buildId].wonder)
                    notify(c, g_buildings[city.buildId].name + " was completed elsewhere. " + city.name + (city.queue.empty() ? " needs new production." : " moves on to the next item in its queue."), city.x, city.y);
                city.buildKind = BK_NONE;
                city.buildId = -1;
                startNextInQueue(city);
            }
        } else if (city.buildKind == BK_PROJECT && isConversion(city.buildId)) {
            city.prod = 0;  // the work became treasury, science, culture or faith (prosperityOf, computeCity)
        } else if (city.buildKind == BK_PROJECT) {
            // Repair Walls works like healing: each turn's production goes straight into the walls
            if (repairWait(city) > 0) {
                city.prod = std::min(city.prod, 60 + 20 * era(c));  // masons can't work under fire: production waits, as when idle
            } else {
                // one turn's work at a time (anything banked waits for the next build), and no more than the masons can raise
                int wm = wallMax(city), avail = std::min(city.prod, std::max(1, city.yields.prod));
                int pts = repairPerTurn(city, avail);
                int use = std::min(avail, (int)(((long long)pts * wallRebuildCost(city) + wm - 1) / std::max(1, wm)));
                city.walls = std::min(wm, city.walls + pts);
                city.prod -= use;
                if (city.walls >= wm) {
                    notify(c, city.name + " has fully rebuilt its walls (" + std::to_string(wm) + ").", city.x, city.y);
                    city.prod = std::min(city.prod, 60 + 20 * era(c));
                    city.buildKind = BK_NONE;
                    city.buildId = -1;
                    startNextInQueue(city);
                }
            }
        } else {
            int cost = cityBuildCost(city, city.buildKind, city.buildId);
            if (city.prod >= cost) {
                bool done = false;
                if (city.buildKind == BK_UNIT && g_units[city.buildId].cls == UnitClass::Nuke) {
                    civs[c].warheads++;
                    notify(c, city.name + " has built a Nuclear Warhead. It waits in the silo (" + std::to_string(civs[c].warheads) + " ready).", city.x, city.y);
                    done = true;
                } else if (city.buildKind == BK_UNIT) {
                    const UnitDef& ud = g_units[city.buildId];
                    Pt spot = {-1, -1};
                    Unit probe;
                    probe.type = city.buildId;
                    probe.owner = c;
                    probe.id = -1;
                    if (canEnter(probe, city.x, city.y)) spot = {city.x, city.y};
                    else {
                        Pt nb[6];
                        int n = neighbors(city.x, city.y, nb);
                        for (int k = 0; k < n; k++)
                        {
                            // ships launch onto the water next to the city, everything else steps onto land
                            bool terrainOk = ud.naval() ? moveCost(probe, city.x, city.y, nb[k].x, nb[k].y) >= 0
                                                        : !isWater(nb[k].x, nb[k].y) && !at(nb[k].x, nb[k].y).mountain;
                            if (terrainOk && canEnter(probe, nb[k].x, nb[k].y) && !isEnemyTarget(c, nb[k].x, nb[k].y)) { spot = nb[k]; break; }
                        }
                    }
                    if (spot.x >= 0) {
                        if (ud.cls == UnitClass::Settler) city.pop--;
                        spawnUnit(c, city.buildId, spot.x, spot.y);
                        units.back().moves = 0;
                        if (ud.military())
                            for (size_t b = 0; b < g_buildings.size(); b++)
                                if (city.has[b] && g_buildings[b].special == BSpecial::Veterans) units.back().xp += 15;  // drilled recruits
                        if (ud.military() && hasBelief(city.religion, BL_MONKS)) units.back().xp += 10;
                        notify(c, city.name + " has trained a " + ud.name + ".", city.x, city.y);
                        done = true;
                    } else {
                        city.prod = cost;  // blocked: wait, but don't stockpile
                    }
                } else if (city.buildKind == BK_CANAL) {
                    finishCanal(city, city.buildId);
                    done = true;
                } else {
                    const BuildingDef& bd = g_buildings[city.buildId];
                    city.has[city.buildId] = 1;
                    if (isWall(city.buildId)) city.walls = std::min(wallMax(city), city.walls + g_buildings[city.buildId].hp * 2);  // new walls stand at once
                    done = true;
                    if (bd.wonder) {
                        wonderCity[city.buildId] = city.id;
                        histEvent(HK_WONDER, c, -1, city.x, city.y, "The " + civs[c].name + " completed " + (bd.name.rfind("The ", 0) == 0 ? "t" + bd.name.substr(1) : "the " + bd.name) + " in " + city.name + ".");
                        for (int o = FIRST_PRIMATE_CIV; o < (int)civs.size(); o++)
                            if (o != c && civs[o].alive && civs[o].met[c]) notify(o, "The " + civs[c].name + " have completed the " + bd.name + ".");
                        popup(c, POP_WONDER, "Wonder Completed", "The " + bd.name + " has been completed in " + city.name + ".\n\n" + bd.desc, city.x, city.y);
                        if (bd.special == BSpecial::FreeTech) {
                            int best = -1;
                            for (size_t k = 0; k < g_techs.size(); k++)
                                if (canResearch(c, (int)k) && (best < 0 || techCost(k) > techCost(best))) best = (int)k;
                            if (best >= 0) grantTech(c, best);
                        }
                        if (bd.special == BSpecial::Victory && !gameOver) {
                            gameOver = true;
                            winner = c;
                            victoryType = "Rebirth";
                            histEvent(HK_VICTORY, c, -1, city.x, city.y, "The " + civs[c].name + " completed the Rebirth Project: a Rebirth victory.");
                            for (int v : viewers())
                                if (v != c) popup(v, POP_DEFEAT, "Defeat", "The " + civs[c].name + " have completed the Rebirth Project and will lead the new civilisation.");
                            popup(c, POP_VICTORY, "Victory: Rebirth of Civilisation",
                                      "The Rebirth Project is complete. From the ashes of humanity your people have built a new civilisation - "
                                      "one that remembers the mistakes of the last. History will remember the " + civs[c].name + ".");
                        }
                    }
                    notify(c, city.name + " has completed the " + bd.name + ".", city.x, city.y);
                }
                if (done) {
                    city.prod = std::min(city.prod - cost, cost);
                    city.buildKind = BK_NONE;  // players choose again (or the queue moves on); the AI re-plans next turn
                    city.buildId = -1;
                    startNextInQueue(city);
                }
            }
        }
    } else {
        // idle production is banked, but only up to a point
        city.prod = std::min(city.prod, 60 + 20 * era(c));
    }
    // borders
    int bc = std::max(1, city.yields.cult);
    int bp = policyPct(c, PolicyEffect::Borders);
    if (const PrimateDef* pd = primate(c)) bp += pd->borderPct;
    city.borderCulture += applyPct(bc, bp);
    int need2 = sc(10 + 6 * city.claims + city.claims * city.claims / 2);
    if (city.borderCulture >= need2) {
        int bestI = -1, bestS = -1;
        for (auto& p : ring(city.x, city.y, 3)) {
            Tile& t = at(p.x, p.y);
            if (t.owner >= 0) continue;
            bool adj = false;
            Pt nb[6];
            int n = neighbors(p.x, p.y, nb);
            for (int k = 0; k < n; k++) if (at(nb[k].x, nb[k].y).city == city.id) adj = true;
            if (!adj) continue;
            Yields y = tileYields(c, p.x, p.y);
            int s = y.food * 3 + y.prod * 3 + y.gold + y.sci * 3 + (t.res ? 4 : 0) + (t.ruin ? 5 : 0) + 2 - dist(city.x, city.y, p.x, p.y);
            if (s > bestS) { bestS = s; bestI = idx(p.x, p.y); }
        }
        if (bestI >= 0) {
            claimTile(city, bestI % W, bestI / W);
            city.claims++;
            city.borderCulture -= need2;
        } else {
            city.borderCulture = need2;  // nothing to claim
        }
    }
    // heal: slowly while under attack; walls are rebuilt only by the Repair Walls project
    int maxhp = cityMaxHP(city);
    bool besieged = turn - city.lastHit <= 1;
    int heal = besieged ? 5 : 15 + policyPct(c, PolicyEffect::CityDefense) / 5;
    city.hp = std::min(maxhp, city.hp + heal);
    int wm = wallMax(city);
    if (city.walls > wm) city.walls = wm;
    // broken walls stay broken until the city takes on the Repair Walls project
}

void Game::processUnitsEndOfTurn(int c) {
    size_t count = units.size();  // rewards may spawn units: index, never hold references across calls
    for (size_t ui = 0; ui < count; ui++) {
        if (!units[ui].alive || units[ui].owner != c) continue;
        if (units[ui].order == ORD_EXCAVATE && --units[ui].work <= 0) {
            units[ui].order = ORD_NONE;
            int tier = excavateTier(units[ui]);
            if (tier >= 0) excavateReward(c, units[ui].x, units[ui].y, tier);
        }
        Unit& u = units[ui];
        if (u.order == ORD_BUILD || u.order == ORD_DECON) {
            if (--u.work <= 0) {
                Tile& t = at(u.x, u.y);
                if (u.order == ORD_BUILD && u.buildImp == IMP_ROAD) {
                    int next = roadOption(u);
                    if (next > 0) {
                        t.road = (uint8_t)next;
                        civs[c].bestRoad = std::max(civs[c].bestRoad, next);
                        notify(c, g_roads[next].name + " completed.", u.x, u.y);
                    }
                } else if (u.order == ORD_BUILD) {
                    t.imp = (uint8_t)u.buildImp;
                    markResourcesDirty();
                    if (t.imp == IMP_FARM) t.veg = V_NONE;
                    if ((t.imp == IMP_FARM || t.imp == IMP_MINE) && t.feature == F_MARSH) t.feature = F_NONE;  // drained
                    notify(c, g_improvements[u.buildImp].name + " completed." + (resourceVisible(c, u.x, u.y) && resourceTapped(u.x, u.y) ? " We can now use the " + g_resources[t.res].name + " there." : std::string()), u.x, u.y);
                } else {
                    if (t.fallout > 0) t.fallout--;
                    civs[c].falloutCleaned++;
                    notify(c, "Fallout reduced.", u.x, u.y);
                }
                u.order = ORD_NONE;
            }
        }
        int fo = at(u.x, u.y).fallout;
        if (fo > 0 && u.owner != CIV_FERAL) {
            int dmg = 8 * fo;
            const PrimateDef* pd = primate(c);
            if (pd && pd->falloutResist) dmg /= 2;
            if (civs[c].fx.falloutHalf) dmg /= 2;
            if (policyPct(c, PolicyEffect::Heal) > 0) dmg /= 2;
            u.hp -= dmg;
            if (u.hp <= 0) {
                notify(c, "Your " + g_units[u.type].name + " died of radiation sickness.", u.x, u.y);
                killUnit(u);
            }
        }
    }
}

// City strikes (as in Civilization VI): archers on standing walls fire once a turn at an enemy unit within
// CITY_STRIKE_RANGE that the city can see. Breached walls (or none) mean no strike. Humans aim; the AI picks.
bool Game::canCityStrike(const City& city, std::string* why) const {
    auto fail = [&](const char* w) { if (why) *why = w; return false; };
    if (!city.alive) return fail("");
    if (wallMax(city) <= 0) return fail("Only a city with walls can strike");
    if (city.walls <= 0) return fail("The walls are breached: no one can fire from them");
    if (city.strikeTurn == turn) return fail("The city has already struck this turn");
    return true;
}

Unit* Game::cityStrikeVictim(const City& city, int tx, int ty) {
    if (!inMap(tx, ty) || cityAt(tx, ty)) return nullptr;  // a city's own aircraft are out of reach
    Unit* best = nullptr;
    for (auto& u : units)
        if (u.alive && u.x == tx && u.y == ty && atWar(city.owner, u.owner) && g_units[u.type].military() && !g_units[u.type].air())
            if (!best || u.hp < best->hp) best = &u;
    return best;
}

bool Game::cityStrikeTarget(const City& city, int tx, int ty, std::string* why) const {
    auto fail = [&](const char* w) { if (why) *why = w; return false; };
    if (!canCityStrike(city, why)) return false;
    if (!inMap(tx, ty) || dist(city.x, city.y, tx, ty) > CITY_STRIKE_RANGE) return fail("Out of range (2 tiles)");
    if (!civs[city.owner].visible[idx(tx, ty)]) return fail("The city cannot see there");
    if (!const_cast<Game*>(this)->cityStrikeVictim(city, tx, ty)) return fail("No enemy soldiers there");
    return true;
}

bool Game::cityHasStrikeTarget(const City& city) const {
    if (!canCityStrike(city)) return false;
    for (auto& u : units)  // (drawn every frame for each banner, so a single pass over the units)
        if (u.alive && dist(u.x, u.y, city.x, city.y) <= CITY_STRIKE_RANGE && atWar(city.owner, u.owner) && g_units[u.type].military() &&
            !g_units[u.type].air() && civs[city.owner].visible[idx(u.x, u.y)] && !cityAt(u.x, u.y))
            return true;
    return false;
}

// the typical damage (each shot varies by -20%..+20%)
int Game::cityStrikeDamage(const City& city, const Unit& target) const {
    double A = cityStrikeStrength(city);
    double D = std::max(1, unitStrength(target, false, false, target.x, target.y));
    return std::clamp((int)(30.0 * std::pow(A / D, 1.25)), 1, 100);
}

bool Game::cityStrike(City& city, int tx, int ty) {
    if (!cityStrikeTarget(city, tx, ty)) return false;
    Unit* target = cityStrikeVictim(city, tx, ty);
    int dmg = combatDamage(cityStrikeStrength(city), unitStrength(*target, false, false, target->x, target->y));
    city.strikeTurn = turn;
    target->hp -= dmg;
    meet(city.owner, target->owner);
    noteClash(city.owner, target->owner);
    civs[city.owner].battles++;
    civs[target->owner].battles++;
    // the look of the shot: the best archers (or guns) the city's people can field
    int shooter = -1;
    for (int t : availableUnits(city.owner))
        if (g_units[t].landMilitary() && g_units[t].ranged() && g_units[t].cls != UnitClass::Siege && (shooter < 0 || g_units[t].rstr > g_units[shooter].rstr)) shooter = t;
    if (shooter < 0) for (size_t t = 0; t < g_units.size(); t++) if (g_units[t].landMilitary() && g_units[t].ranged()) { shooter = (int)t; break; }
    CombatFx fx;
    fx.attacker = -1;
    fx.atkType = std::max(0, shooter);
    fx.atkOwner = city.owner;
    fx.ax = city.x; fx.ay = city.y; fx.tx = tx; fx.ty = ty;
    fx.ranged = true;
    fx.seq = ++combatSeq;
    fx.dmgDef = dmg;
    fx.defDied = target->hp <= 0;
    if (combatFx.size() >= 64) combatFx.erase(combatFx.begin());
    combatFx.push_back(fx);
    int victim = target->owner;
    std::string tail = g_units[target->type].name + " (-" + std::to_string(dmg) + ")";
    if (target->hp <= 0) {
        tail += ", destroying it";
        killUnit(*target);
    }
    notify(city.owner, city.name + " struck the " + civs[victim].adjective + " " + tail, tx, ty);
    notify(victim, city.name + " struck your " + tail, tx, ty);
    return true;
}

// The AI fires at what it can kill, then at the siege engines battering its walls, then at whatever it hurts most.
void Game::aiCityStrike(City& city) {
    if (!canCityStrike(city)) return;
    int bx = -1, by = -1;
    double bs = -1;
    for (auto& p : ring(city.x, city.y, CITY_STRIKE_RANGE)) {
        if (!cityStrikeTarget(city, p.x, p.y)) continue;
        Unit* u = cityStrikeVictim(city, p.x, p.y);
        int dmg = cityStrikeDamage(city, *u);
        const UnitDef& d = g_units[u->type];
        double s = std::min(dmg, u->hp) + (dmg >= u->hp ? 100 : 0) + (d.cls == UnitClass::Siege ? 40 : 0) + (d.ranged() ? 15 : 0) +
                   (dist(city.x, city.y, p.x, p.y) == 1 ? 10 : 0);
        if (s > bs) { bs = s; bx = p.x; by = p.y; }
    }
    if (bx >= 0) cityStrike(city, bx, by);
}

// ------------------------------------------------------------ the last days of humanity
void Game::humanNews() {
    static const char* NEWS[] = {
        "",
        "Human radio: border clashes erupt between the nuclear powers. Both sides blame the other.",
        "Human radio: armies are mobilising. Bombers fly over the jungle every night.",
        "Human radio: peace talks have collapsed. Leaders retreat to their bunkers.",
        "Human radio: the cities are being evacuated. The night sky flickers with test launches.",
        "Human radio: sirens wail across every human city. DEFCON 1.",
    };
    if (turn >= 1 && turn <= 5) {
        for (int c = FIRST_PRIMATE_CIV; c < (int)civs.size(); c++) notify(c, NEWS[turn]);
        if (turn == 5)
            for (int v : viewers()) popup(v, POP_INFO, "The Sirens",
                  "The human cities are howling with sirens. Strange lights rise from the military bases and arc across the sky.\n\n"
                  "Whatever is coming, it is coming soon. Keep your troop far from the human cities.");
    }
}

void Game::triggerNuclearWar() {
    warHappened = true;
    histEvent(HK_FALL, -1, -1, -1, -1, "The Fall: humanity destroyed itself in a nuclear war.");
    markResourcesDirty();
    civs[CIV_HUMANS].alive = false;
    for (auto& t : tiles) if (t.owner == CIV_HUMANS) t.owner = -1;
    int killed = 0;
    for (auto& s : sites) {
        int blast = g_ruins[s.type].blastRadius;
        for (auto& p : ring(s.x, s.y, blast)) {
            Tile& t = at(p.x, p.y);
            int d = dist(s.x, s.y, p.x, p.y);
            int lvl = std::min(3, blast - d + 1);
            if (s.type == RUIN_CITY && d <= 1) lvl = 3;
            if (lvl > t.fallout && !isWater(p.x, p.y)) t.fallout = (uint8_t)lvl;
            if (d <= 1 && !isWater(p.x, p.y) && !t.mountain) {
                if (t.veg != V_NONE && rng.chance(0.8)) t.veg = V_NONE;
                t.imp = IMP_NONE;
                markResourcesDirty();
            }
        }
        if (s.type == RUIN_CITY)
            for (auto& p : ring(s.x, s.y, 2)) {
                Tile& t = at(p.x, p.y);
                if (!isWater(p.x, p.y) && !t.mountain && t.res == R_NONE && t.site < 0 && rng.chance(0.3)) t.res = R_SCRAP;
            }
    }
    for (auto& u : units) {
        if (!u.alive) continue;
        int fo = at(u.x, u.y).fallout;
        if (fo >= 3) {
            notify(u.owner, "Your " + g_units[u.type].name + " was caught in a nuclear blast.", u.x, u.y);
            killUnit(u);
            killed++;
        } else if (fo == 2) {
            u.hp = std::max(1, u.hp - 50);
        }
    }
    for (auto& ci : cities) {
        if (!ci.alive) continue;
        int fo = at(ci.x, ci.y).fallout;
        for (auto& p : ring(ci.x, ci.y, 1)) fo = std::max(fo, (int)at(p.x, p.y).fallout);
        if (fo > 0) {
            ci.pop = std::max(1, ci.pop - fo);
            ci.hp = cityMaxHP(ci) / 2;
            notify(ci.owner, ci.name + " was struck by the blast and the fallout.", ci.x, ci.y);
        }
    }
    nukeAnimPending = civs[player].player;
    int nCities = 0;
    for (auto& s : sites) if (s.type == RUIN_CITY) nCities++;
    for (int v : viewers()) popup(v, POP_NUKE, "The Fall - August 2034",
          "It took less than an hour.\n\n"
          "The missiles rose from every continent. " + std::to_string(nCities) + " great cities and every human settlement on Earth vanished in fire. "
          "The skies darkened, the radio fell silent, and humanity was gone - wiped out completely by its own hand.\n\n"
          "The primates endure. The ruins of the human world still glow with poison, but the fallout will fade with time. "
          "Within those ruins lie the knowledge of a lost civilisation: scrap, books, machines and data, waiting for minds advanced enough to use them.\n\n"
          "The age of humanity is over. The rebirth of civilisation begins with you.");
    for (int c = FIRST_PRIMATE_CIV; c < (int)civs.size(); c++)
        notify(c, "THE FALL: Humanity has destroyed itself in a global nuclear war.");
}

void Game::decayFallout() {
    for (auto& t : tiles)
        if (t.fallout > 0 && rng.range(dur(16)) == 0) t.fallout--;
}

// ------------------------------------------------------------ ferals
// What roams the wilds grows more dangerous only as the peoples' soldiers do: dogs while spears and clubs are
// the best they have, mutant hounds once their best can stand up to them, and the old machines only when
// they field modern armies.
int Game::feralType(int c) const {
    auto best = [&](int o) {
        int b = 0;
        for (int t : availableUnits(o))
            if (g_units[t].landMilitary() && !g_units[t].ranged() && g_units[t].primate != -2) b = std::max(b, g_units[t].str);
        return b;
    };
    int s = 0;
    if (c >= FIRST_PRIMATE_CIV) s = best(c);
    else {
        std::vector<int> v;
        for (int o = FIRST_PRIMATE_CIV; o < (int)civs.size(); o++)
            if (civs[o].alive && isMajor(o)) v.push_back(best(o));
        if (!v.empty()) { std::sort(v.begin(), v.end()); s = v[v.size() / 2]; }
    }
    if (!warHappened || s < 17) return unitIndex("Feral Dogs");  // hounds (16) only once Iron Blades (17) or better can meet them
    if (s < 36) return unitIndex("Mutant Hounds");
    return unitIndex("Rogue Machines");
}

void Game::feralTurn() {
    if (!warHappened) return;
    int count = 0;
    for (auto& u : units) if (u.alive && u.owner == CIV_FERAL) count++;
    int cap = std::min(24, numMajors() * 2 + turn * 100 / speedPct / 40);
    if (turn % 3 == 0 && count < cap) {
        for (int tries = 0; tries < 40; tries++) {
            int x, y;
            if (!sites.empty() && rng.chance(0.6)) {
                const HumanSite& s = sites[rng.range((int)sites.size())];
                x = wrapX(s.x + rng.between(-3, 3));
                y = s.y + rng.between(-3, 3);
            } else {
                x = rng.range(W);
                y = rng.range(H);
            }
            if (!inMap(x, y) || isWater(x, y) || at(x, y).mountain || at(x, y).fallout >= 3) continue;
            if (!unitsAt(x, y).empty()) continue;
            bool seen = false;
            for (int c = FIRST_PRIMATE_CIV; c < (int)civs.size() && !seen; c++)
                if (civs[c].alive && civs[c].visible[idx(x, y)]) seen = true;
            if (seen) continue;
            bool nearCity = false;
            for (auto& ci : cities) if (ci.alive && dist(ci.x, ci.y, x, y) < 5) nearCity = true;
            for (auto& b : units)  // nor right next to wandering bands
                if (b.alive && g_units[b.type].cls == UnitClass::Band && dist(b.x, b.y, x, y) < 6) nearCity = true;
            if (nearCity) continue;
            // whoever is nearest will meet it: match it to them
            int near = -1, nd = 1 << 20;
            for (auto& ci : cities)
                if (ci.alive && ci.owner >= FIRST_PRIMATE_CIV && dist(ci.x, ci.y, x, y) < nd) { nd = dist(ci.x, ci.y, x, y); near = ci.owner; }
            spawnUnit(CIV_FERAL, feralType(near >= 0 && nd <= 12 ? near : -1), x, y);
            break;
        }
    }
    for (size_t i = 0; i < units.size(); i++) {
        Unit& u = units[i];
        if (!u.alive || u.owner != CIV_FERAL) continue;
        // pick nearest prey within 5
        int bx = -1, by = -1, bd = 99;
        for (auto& o : units) {
            if (!o.alive || o.owner < FIRST_PRIMATE_CIV) continue;
            int d = dist(u.x, u.y, o.x, o.y);
            if (d < bd && d <= 5 && !isWater(o.x, o.y)) { bd = d; bx = o.x; by = o.y; }
        }
        if (u.hp < 40) bx = -1;  // wounded animals retreat
        if (bx >= 0) {
            if (bd == 1 && canAttack(u, bx, by)) { attack(u, bx, by); continue; }
            std::vector<Pt> p = findPath(u, bx, by, true);
            for (size_t k = 0; k + 1 < p.size() && u.moves > 0; k++)
                if (!stepUnit(u, p[k].x, p[k].y)) break;
            if (u.alive && u.moves > 0 && dist(u.x, u.y, bx, by) == 1 && canAttack(u, bx, by)) attack(u, bx, by);
        } else {
            for (int s = 0; s < 2 && u.moves > 0; s++) {
                Pt nb[6];
                int n = neighbors(u.x, u.y, nb);
                Pt p = nb[rng.range(n)];
                if (moveCost(u, u.x, u.y, p.x, p.y) > 0 && moveCost(u, u.x, u.y, p.x, p.y) < 99 && !cityAt(p.x, p.y)) stepUnit(u, p.x, p.y);
            }
        }
    }
}

// ------------------------------------------------------------ end of game
void Game::checkElimination() {
    for (int c = FIRST_PRIMATE_CIV; c < (int)civs.size(); c++) {
        Civ& cv = civs[c];
        if (!cv.alive) continue;
        if (numCities(c) > 0) continue;
        bool settler = false;
        for (auto& u : units)
            if (u.alive && u.owner == c && (g_units[u.type].cls == UnitClass::Settler || g_units[u.type].cls == UnitClass::Band)) settler = true;
        if (settler) continue;
        cv.alive = false;
        if (!cv.minor) histEvent(HK_GONE, c, -1, -1, -1, "The " + cv.name + " were wiped out.");
        for (auto& u : units) if (u.alive && u.owner == c) killUnit(u);
        for (int o = FIRST_PRIMATE_CIV; o < (int)civs.size(); o++)
            if (o != c && civs[o].alive && (!cv.minor || civs[o].met[c]))
                notify(o, cv.minor ? "The " + cv.name + " of " + g_tribes[cv.tribe].city + " are no more." : "The " + cv.name + " have been wiped out.");
        if (human(c) && !gameOver && numHumans() > 0) {  // one hotseat player is out; the others play on
            popup(c, POP_DEFEAT, "Defeat", "Your people have been wiped out. The game goes on for the other players.");
        } else if ((c == player || human(c)) && !gameOver) {
            gameOver = true;
            winner = -1;
            victoryType = "Defeat";
            popup(c, POP_DEFEAT, "Defeat", "Your people have been wiped out. Like the humans before you, your civilisation has ended.");
        }
    }
}

void Game::checkVictory() {
    if (gameOver) return;
    int alivePrim = 0;
    for (int c = FIRST_PRIMATE_CIV; c < (int)civs.size(); c++) if (civs[c].alive && !civs[c].minor) alivePrim++;
    auto win = [&](int c, const std::string& type, const std::string& text) {
        gameOver = true;
        winner = c;
        victoryType = type;
        histEvent(HK_VICTORY, c, -1, -1, -1, "The " + civs[c].name + " won a " + type + " victory.");
        if (c == player || human(c)) popup(c, POP_VICTORY, type + " Victory!", text);
        for (int v : viewers())
            if (v != c) popup(v, POP_DEFEAT, "Defeat", "The " + civs[c].name + " have achieved a " + type + " victory.\n\n" + text);
    };
    // domination
    int capitals = 0;
    for (auto& ci : cities) if (ci.alive && ci.origCapital) capitals++;
    if (((settings.victories & VK_DOMINATION) && capitals >= 2) || alivePrim == 1) {
        for (int c = FIRST_PRIMATE_CIV; c < (int)civs.size(); c++) {
            if (!civs[c].alive || civs[c].minor) continue;
            bool all = true;
            for (auto& ci : cities) if (ci.alive && ci.origCapital && ci.owner != c) all = false;
            if (all && turn > PROLOGUE_TURNS + 1 && numCities(c) > 0) {
                win(c, "Domination", "The " + civs[c].name + " control every original capital of the primate world.");
                return;
            }
        }
    }
    // culture
    for (int c = FIRST_PRIMATE_CIV; c < (int)civs.size(); c++)
        if ((settings.victories & VK_CULTURAL) && civs[c].alive && !civs[c].minor && civs[c].policiesAdopted >= CULTURE_WIN_POLICIES) {
            win(c, "Cultural", "The " + civs[c].name + " have adopted " + std::to_string(CULTURE_WIN_POLICIES) + " traditions. Their songs, stories and art define the new world.");
            return;
        }
    // time
    if ((settings.victories & VK_TIME) && turn >= maxTurns) {
        int best = -1;
        for (int c = FIRST_PRIMATE_CIV; c < (int)civs.size(); c++)
            if (civs[c].alive && !civs[c].minor && (best < 0 || score(c) > score(best))) best = c;
        if (best >= 0) win(best, "Score", "Time has run out. The " + civs[best].name + " have the highest score.");
    }
}
