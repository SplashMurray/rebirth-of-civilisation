// Rebirth of Civilisation - just wars, war conduct and the fate of conquered cities
//
// Every people has a war conduct score from -100 to +100: above zero it is seen as a warmonger, below zero
// as a peacekeeper, and every other people's opinion of it follows. Starting a war with no just cause, and
// treating the conquered harshly, push it up; reclaiming lost cities, freeing others' cities and standing
// by one's partners pull it down. It drifts slowly back towards zero.
//
// A war has a just cause when the enemy holds a city we founded (reclaim), holds a city taken from another
// living people (liberation), is at war with our friend or pact partner (defence), is under the World
// Council's sanctions, or has wronged us gravely (retaliation).
//
// When a city is taken, its conqueror decides its people's fate:
//   Occupy   - a third of its people are lost in the fighting. For 25 turns: -30% Production, +1 unhappiness.
//   Enslave  - most of its people are kept and put to work. For 40 turns: +20% Production, -25% Science and
//              Culture, +3 unhappiness - and while they are unhappy they may rise up (far less likely with a
//              strong garrison), going back to their old masters or turning on the city.
//   Genocide - four in five of its people are killed. No unrest follows - nobody is left to resist - but the
//              whole world will remember it.
//   Liberate - a city first founded by another living people can be handed back to them.
// A city taken back by the people who founded it is simply welcomed home.
// SPDX-License-Identifier: MIT
#include "Game.h"
#include <algorithm>

const char* Game::casusBelliName(int cb) {
    switch (cb) {
        case CB_RECLAIM: return "Reclaiming our land";
        case CB_LIBERATE: return "Liberation";
        case CB_DEFEND: return "Defending a friend";
        case CB_SANCTIONS: return "Enforcing sanctions";
        case CB_RETALIATE: return "Retaliation";
        default: return "No just cause";
    }
}

int Game::casusBelli(int a, int b, std::string* why) const {
    auto say = [&](int cb, const std::string& w) { if (why) *why = w; return cb; };
    if (a < FIRST_PRIMATE_CIV || b < FIRST_PRIMATE_CIV || a == b || !civs[b].alive) return say(CB_NONE, "");
    // they hold a city we founded
    for (auto& ci : cities)
        if (ci.alive && ci.owner == b && ci.origOwner == a) return say(CB_RECLAIM, "They hold " + ci.name + ", which we founded.");
    // they hold a city taken from another people still living
    for (auto& ci : cities)
        if (ci.alive && ci.owner == b && ci.origOwner != b && ci.origOwner >= FIRST_PRIMATE_CIV && ci.origOwner < (int)civs.size() &&
            civs[ci.origOwner].alive && !civs[a].war[ci.origOwner])
            return say(CB_LIBERATE, "They hold " + ci.name + ", taken from " + (civs[ci.origOwner].minor ? tribeTitle(ci.origOwner) : "the " + civs[ci.origOwner].name) + ".");
    // they are at war with our friend or pact partner
    for (int x = FIRST_PRIMATE_CIV; x < (int)civs.size(); x++)
        if (x != a && x != b && civs[x].alive && civs[b].war[x] && (hasAgreement(AG_FRIENDSHIP, a, x) || hasAgreement(AG_DEFENSIVE, a, x)))
            return say(CB_DEFEND, "They are at war with our friends, the " + civs[x].name + ".");
    if (sanctioned(b)) return say(CB_SANCTIONS, "The World Council has placed them under sanctions.");
    if (a < (int)civs.size() && b < (int)civs[a].grievance.size() && civs[a].grievance[b] >= 60)
        return say(CB_RETALIATE, "They have wronged us gravely.");
    return say(CB_NONE, "We have no quarrel with them that others would recognise.");
}

// How a declaration of war changes the declarer's conduct
int Game::warConductCost(int a, int b) const {
    int cb = casusBelli(a, b);
    if (isMinor(b)) return cb == CB_NONE ? 6 : 0;
    switch (cb) {
        case CB_RECLAIM: case CB_LIBERATE: case CB_DEFEND: case CB_SANCTIONS: return -2;
        case CB_RETALIATE: return 4;
        default: return 12;
    }
}

void Game::addConduct(int c, int v) {
    if (c < FIRST_PRIMATE_CIV || c >= (int)civs.size() || v == 0) return;
    civs[c].conduct = std::clamp(civs[c].conduct + v, -100, 100);
}

std::string Game::conductName(int c) const {
    int v = civs[c].conduct;
    if (v >= 50) return "Notorious warmonger (" + std::to_string(v) + ")";
    if (v >= 10) return "Warmonger (" + std::to_string(v) + ")";
    if (v <= -40) return "Renowned peacekeeper (" + std::to_string(v) + ")";
    if (v <= -10) return "Peacekeeper (" + std::to_string(v) + ")";
    return "Neither warmonger nor peacekeeper (" + std::to_string(v) + ")";
}

bool Game::canLiberate(const City& city) const {
    int o = city.origOwner;
    return o >= FIRST_PRIMATE_CIV && o < (int)civs.size() && o != city.owner && civs[o].alive && !civs[city.owner].war[o];
}

const char* Game::fateName(int fate) {
    switch (fate) {
        case FATE_ENSLAVE: return "Enslave";
        case FATE_GENOCIDE: return "Genocide";
        case FATE_LIBERATE: return "Liberate";
        default: return "Occupy";
    }
}

// What each fate costs in conduct (the difference from the default, Occupy, is applied when it is changed)
static int fateConduct(int fate) {
    switch (fate) {
        case FATE_ENSLAVE: return 12;
        case FATE_GENOCIDE: return 35;
        case FATE_LIBERATE: return -15;
        default: return 4;
    }
}

// Decide (or change, while the choice is still open) the fate of a newly conquered city.
bool Game::chooseCityFate(City& city, int fate) {
    int c = city.owner, old = city.conqueredFrom;
    if (!city.fateOpen && city.fate != FATE_ASK) return false;
    if (fate == FATE_LIBERATE && !canLiberate(city)) return false;
    int prev = city.fate;
    city.fateOpen = false;
    city.fate = fate;
    if (prev >= 0) addConduct(c, fateConduct(fate) - fateConduct(prev));
    else addConduct(c, fateConduct(fate));
    int pop0 = std::max(1, city.capturedPop);
    bool oldMajor = old >= FIRST_PRIMATE_CIV && old < (int)civs.size();
    switch (fate) {
        case FATE_OCCUPY:
            city.pop = std::max(1, pop0 - (pop0 + 2) / 3);
            city.rule = RULE_OCCUPIED;
            city.ruleUntil = turn + dur(25);
            break;
        case FATE_ENSLAVE:
            city.pop = std::max(1, pop0 - (pop0 + 5) / 6);
            city.rule = RULE_ENSLAVED;
            city.ruleUntil = turn + dur(40);
            if (oldMajor) civs[old].grievance[c] += 15;
            for (int o = FIRST_PRIMATE_CIV; o < (int)civs.size(); o++)
                if (o != c && o != old && civs[o].alive && civs[o].met[c]) civs[o].grievance[c] += 3;
            notify(c, "The people of " + city.name + " have been enslaved. They will work hard, and hate you for it: keep a strong garrison there.", city.x, city.y);
            if (oldMajor) notify(old, "The " + civs[c].name + " have enslaved the people of " + city.name + ".", city.x, city.y);
            break;
        case FATE_GENOCIDE: {
            city.pop = std::max(1, pop0 / 5);
            city.rule = RULE_PURGED;
            city.ruleUntil = turn + dur(30);
            city.religion = -1;
            std::fill(city.pressure.begin(), city.pressure.end(), 0);
            if (oldMajor) civs[old].grievance[c] += 40;
            for (int o = FIRST_PRIMATE_CIV; o < (int)civs.size(); o++)
                if (o != c && civs[o].alive && civs[o].met[c]) {
                    civs[o].grievance[c] += 20;
                    if (o != old) notify(o, "The " + civs[c].name + " have massacred the people of " + city.name + ". The world will not forget.", city.x, city.y);
                }
            civs[c].lastGenocide = turn;
            civs[c].genocides++;
            addWeariness(c, 10);  // even their own people are sickened
            notify(c, "The people of " + city.name + " have been wiped out. Every people who knows of it will hold it against you.", city.x, city.y);
            if (oldMajor) popup(old, POP_INFO, "Atrocity", "The " + civs[c].name + " have killed most of the people of " + city.name + ".");
            break;
        }
        case FATE_LIBERATE: {
            int to = city.origOwner;
            city.pop = std::max(1, pop0 - pop0 / 6);
            city.rule = RULE_FREE;
            city.ruleUntil = 0;
            civs[to].grievance[c] = std::max(0, civs[to].grievance[c] - 40);
            if (civs[to].goodwill.size() > (size_t)c) civs[to].goodwill[c] += 20;
            if (isMinor(to)) addInfluence(c, to, 60);
            for (int o = FIRST_PRIMATE_CIV; o < (int)civs.size(); o++)  // the world takes note
                if (o != c && o != to && civs[o].alive && civs[o].met[c] && o < (int)civs[o].grievance.size())
                    civs[o].grievance[c] = std::max(0, civs[o].grievance[c] - 5);
            notify(c, "You liberated " + city.name + " and returned it to " + (isMinor(to) ? tribeTitle(to) : "the " + civs[to].name) + ".", city.x, city.y);
            popup(to, POP_INFO, "Liberated!", "The " + civs[c].name + " have freed " + city.name + " and returned it to us.");
            transferCity(city, to);
            break;
        }
    }
    city.food = 0;
    return true;
}

// Hand a city to another people without a fight (liberation, or a people rising against its masters)
void Game::transferCity(City& city, int to) {
    int from = city.owner;
    histEvent(HK_TRANSFER, to, from, city.x, city.y, city.name + " passed from the " + civs[from].name + " to the " + civs[to].name + ".");
    markResourcesDirty();
    allyResTurn = -1;
    for (auto& u : units)
        if (u.alive && u.x == city.x && u.y == city.y && u.owner != to) {
            // the garrison withdraws to the nearest tile it can stand on, or is lost
            bool moved = false;
            for (int r = 1; r <= 3 && !moved; r++)
                for (auto& p : ring(city.x, city.y, r)) {
                    if (dist(p.x, p.y, city.x, city.y) != r || cityAt(p.x, p.y) || !canEnter(u, p.x, p.y)) continue;
                    if (g_units[u.type].naval() != isWater(p.x, p.y)) continue;
                    if (g_units[u.type].air()) continue;
                    u.x = p.x; u.y = p.y; moved = true;
                    break;
                }
            if (!moved) killUnit(u);
        }
    city.owner = to;
    city.fate = FATE_ASK;
    city.fateOpen = false;
    city.buildKind = BK_NONE;
    city.buildId = -1;
    city.queue.clear();
    city.has[ID.bPalace] = 0;
    city.capital = false;
    for (auto& t : tiles) if (t.city == city.id) t.owner = (int8_t)to;
    if (city.origCapital && city.origOwner == to) {  // their old capital comes home
        if (civs[to].capital >= 0 && civs[to].capital != city.id) { cities[civs[to].capital].capital = false; cities[civs[to].capital].has[ID.bPalace] = 0; }
        city.capital = true;
        city.has[ID.bPalace] = 1;
        civs[to].capital = city.id;
    } else if (civs[to].capital < 0) {
        city.capital = true;
        city.has[ID.bPalace] = 1;
        civs[to].capital = city.id;
    }
    if (civs[from].capital == city.id) {
        civs[from].capital = -1;
        for (auto& ci : cities)
            if (ci.alive && ci.owner == from) { ci.capital = true; ci.has[ID.bPalace] = 1; civs[from].capital = ci.id; break; }
    }
    updateVisibility(to);
    updateVisibility(from);
}

// The computer's choice for a city it has taken
int Game::aiCityFate(const City& city) const {
    int c = city.owner, old = city.conqueredFrom;
    const PrimateDef* pd = primate(c);
    int aggr = pd ? pd->aggression : 5, friendly = pd ? pd->friendliness : 0;
    if (canLiberate(city)) {
        int to = city.origOwner;
        int op = isMajor(to) ? opinion(c, to) : 20;
        if (op >= 10 && aggr <= 6) return FATE_LIBERATE;
        if (op >= 25) return FATE_LIBERATE;
    }
    int garrison = 0;
    for (auto& u : units)
        if (u.alive && u.owner == c && g_units[u.type].landMilitary() && dist(u.x, u.y, city.x, city.y) <= 2) garrison++;
    int grudge = old >= FIRST_PRIMATE_CIV && old < (int)civs[c].grievance.size() ? civs[c].grievance[old] : 0;
    uint32_t h = (uint32_t)(city.id * 2654435761u + turn * 40503u);
    double roll = (h % 1000) / 1000.0;  // deterministic, and const
    if (aggr >= 8 && grudge >= 60 && friendly <= 0 && roll < 0.2) return FATE_GENOCIDE;
    if (aggr >= 6 && garrison >= 2 && roll < 0.12 + (aggr - 6) * 0.08) return FATE_ENSLAVE;
    return FATE_OCCUPY;
}

// Once a turn: conquered cities settle down, the enslaved may rise, and reputations drift back towards zero.
void Game::conquestTurn() {
    if (turn % std::max(1, dur(4)) == 0)
        for (int c = FIRST_PRIMATE_CIV; c < (int)civs.size(); c++) {
            int& v = civs[c].conduct;
            if (v > 0) v--;
            else if (v < 0) v++;
        }
    for (auto& city : cities) {
        if (!city.alive) continue;
        if (city.rule != RULE_FREE && turn >= city.ruleUntil) {
            int was = city.rule;
            city.rule = RULE_FREE;
            if (was == RULE_ENSLAVED) notify(city.owner, "The people of " + city.name + " are no longer slaves: they have become your citizens.", city.x, city.y);
            else if (was == RULE_OCCUPIED) notify(city.owner, city.name + " has accepted your rule.", city.x, city.y);
            continue;
        }
        if (city.rule != RULE_ENSLAVED || !isMajor(city.owner)) continue;
        // an uprising: likelier the unhappier they are, much less likely under a strong garrison
        int short_ = std::min(6, std::max(0, city.unhappy - city.happy));
        if (short_ <= 0) continue;
        int guards = 0;
        for (auto& u : units)
            if (u.alive && u.owner == city.owner && g_units[u.type].landMilitary() && dist(u.x, u.y, city.x, city.y) <= 1) guards++;
        double p = 0.012 + 0.012 * short_;
        p *= guards == 0 ? 1.2 : guards == 1 ? 0.4 : guards == 2 ? 0.18 : 0.1;
        if (!rng.chance(p)) continue;
        int masters = city.owner, back = city.conqueredFrom;
        if (back >= FIRST_PRIMATE_CIV && back < (int)civs.size() && civs[back].alive && back != masters) {
            notify(masters, "The slaves of " + city.name + " have risen up and gone back to " + (isMinor(back) ? tribeTitle(back) : "the " + civs[back].name) + "!", city.x, city.y);
            popup(back, POP_INFO, "An Uprising", "The enslaved people of " + city.name + " have thrown off the " + civs[masters].name + " and returned to us.");
            city.pop = std::max(1, city.pop - 1);
            city.rule = RULE_FREE;
            city.prod = 0;
            transferCity(city, back);
            city.conqueredFrom = masters;
            statCaptures++;
            civs[masters].citiesLost++;
        } else {
            // no one to return to: they burn what they can and take up arms
            notify(masters, "The slaves of " + city.name + " have risen up! Rebels are loose around the city.", city.x, city.y);
            city.pop = std::max(1, city.pop - 1);
            city.prod = 0;
            city.hp = std::max(1, city.hp / 2);
            int rebel = -1;
            for (int t : availableUnits(masters)) {
                const UnitDef& d = g_units[t];
                if (d.landMilitary() && d.cls != UnitClass::Recon && d.cls != UnitClass::Siege && (rebel < 0 || d.str < g_units[rebel].str)) rebel = t;
            }
            if (rebel >= 0) {
                int spawned = 0;
                for (auto& q : ring(city.x, city.y, 1)) {
                    if (spawned >= 2 || (q.x == city.x && q.y == city.y) || isWater(q.x, q.y) || militaryAt(q.x, q.y)) continue;
                    int id = spawnUnit(CIV_FERAL, rebel, q.x, q.y);
                    units[id].hp = 70;
                    spawned++;
                }
            }
        }
    }
}
