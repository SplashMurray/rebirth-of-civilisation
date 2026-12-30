// Rebirth of Civilisation - game state and rules engine
// SPDX-License-Identifier: MIT
#pragma once
#include "Data.h"
#include <algorithm>
#include <string>
#include <vector>
#include <array>

static const int CIV_HUMANS = 0;   // humanity: alive until the Fall, never playable
static const int CIV_FERAL = 1;    // feral packs and rogue machines (barbarians)
static const int FIRST_PRIMATE_CIV = 2;
static const int EMBARKED_STR = 2;  // land units at sea defend with this, +1 per era
static const int PROLOGUE_TURNS = 6;
static const int CULTURE_WIN_POLICIES = 16;  // traditions adopted for a Cultural victory (there are more to choose from)  // the war happens at the end of turn 6 (2034)
static const int MAX_STRANDS = 2;      // evolutionary strands a species may commit to

struct Tile {
    uint8_t terrain = T_OCEAN;
    uint8_t veg = V_NONE;
    bool hills = false;
    bool mountain = false;
    uint8_t res = R_NONE;
    uint8_t imp = IMP_NONE;
    int8_t owner = -1;      // civ that owns the tile
    int16_t city = -1;      // city that owns the tile
    uint8_t ruin = RUIN_NONE;
    uint8_t ruinDone = 0;   // bitmask of excavated tiers
    int16_t site = -1;      // index into Game::sites
    uint8_t fallout = 0;    // 0..3
    uint8_t foraged = 0;    // 0..3: how picked-over the land is by roaming bands
    uint8_t road = 0;       // RoadLevel
    uint8_t river = 0;      // bitmask of the directions (0..5) a river joins this tile to its neighbours
    int8_t riverOut = -1;   // the direction the river flows on towards the sea (-1: none)
    uint8_t riverSize = 0;  // RiverSize
    uint8_t feature = F_NONE;
    int8_t natural = -1;    // natural wonder (index into g_naturals) when feature == F_WONDER
    uint8_t canal = 0;      // a canal, dug by a city (Canals.cpp): joined to all water, rivers, canals and cities beside it
};

// A natural wonder on the map and which species have found it.
struct NaturalSite {
    int type = 0, x = 0, y = 0;
    std::vector<uint8_t> found;  // per civ
};

// A caravan's trade route: from one of the owner's cities to another city, for a set number of turns.
struct TradeRoute {
    int owner = -1, from = -1, to = -1;  // civ, origin city, destination city
    int start = 0, until = 0;            // turns
    bool sea = false;
    std::vector<int> path;               // tile indices from origin to destination
};

// One possible destination for a caravan, with what the route would earn.
struct RouteOption {
    int city = -1;
    bool sea = false;
    bool ok = false;
    std::string why;      // why not, when !ok
    int length = 0;       // tiles
    int roadPct = 0;      // bonus from roads (or the sea)
    Yields origin, dest;  // per turn, before city modifiers
    std::vector<int> path;
};

struct HumanSite {
    std::string name;
    int x = 0, y = 0;
    int type = RUIN_CITY;
    int population = 0;  // thousands (flavour)
};

enum Order : uint8_t { ORD_NONE, ORD_FORTIFY, ORD_SLEEP, ORD_GOTO, ORD_BUILD, ORD_EXCAVATE, ORD_DECON, ORD_SKIP };

struct Unit {
    int id = 0;
    int type = 0;
    int owner = 0;
    int x = 0, y = 0;
    int hp = 100;
    int moves = 0;
    uint8_t order = ORD_NONE;
    int gx = -1, gy = -1;
    int work = 0;       // turns left on build/excavate/decon
    int buildImp = 0;
    int fortTurns = 0;
    bool acted = false;
    bool attacked = false;
    bool alive = true;
    int carrier = -1;   // id of the ship carrying this unit, or -1
    int ferryX = -1, ferryY = -1;  // AI: where a ferried unit (or its ship) is heading
    bool explorer = false;         // AI: a ship sent to chart unknown waters (worked out each turn, not saved)
    int band = 0;       // Roaming Band: members
    int bandFood = 0;   // Roaming Band: food store towards the next member
    std::string name;   // Great Primates have names
    int rallyUntil = -1;  // rallied by a Great Warleader: +20% strength through this turn
    int xp = 0;           // experience from battle (see Promotions.cpp)
    uint32_t promos = 0;  // promotions taken (bit per PromoId)
    int religion = -1;    // a Missionary's faith
    int interceptTurn = -1;  // aircraft: the last turn this fighter rose to intercept
    uint8_t autoMode = 0;    // the player's orders: 1 an automated Gatherer, 2 exploring on its own, 3 roads only, 4 a road to (routeX, routeY)
    int routeX = -1, routeY = -1;  // saved from v43
    int lon = 0, lonMin = 0, lonMax = 0;  // tiles travelled east (less those west), and the extremes: a whole circle is W (Voyage.cpp; saved from v44)
};

enum PromoId { PR_SHOCK1, PR_SHOCK2, PR_GUARD1, PR_GUARD2, PR_WOODSMAN, PR_HIGHLANDER, PR_RAIDER, PR_MEDIC, PR_SWIFT, PR_SIGHT, PR_SEALEGS, PR_COUNT };
struct PromotionDef {
    std::string name, desc;
    int req;        // promotion needed first (-1 none, -2 any one)
    int classMask;  // bit per UnitClass that may take it
};
extern std::vector<PromotionDef> g_promotions;
inline bool hasPromo(const Unit& u, int p) { return (u.promos >> p) & 1u; }

enum BuildKind { BK_NONE = 0, BK_UNIT = 1, BK_BUILDING = 2, BK_PROJECT = 3, BK_CANAL = 4 };  // BK_CANAL's id is the tile to dig
const int CANAL_RANGE = 3;  // how far from the city it can dig
// city projects: work that makes nothing new (append only: saved). From Prosperity on they never finish: a fifth of the
// city's production becomes treasury, science, culture or faith every turn (isConversion)
enum ProjectId { PRJ_REPAIR_WALLS = 0, PRJ_PROSPERITY = 1, PRJ_SCHOLARSHIP = 2, PRJ_FESTIVITIES = 3, PRJ_OFFERINGS = 4, PRJ_COUNT };
inline bool isConversion(int id) { return id >= PRJ_PROSPERITY && id < PRJ_COUNT; }

// The fate a conqueror chooses for a city's people (Conquest.cpp), and how the city is ruled afterwards
enum CityFate { FATE_ASK = -1, FATE_OCCUPY = 0, FATE_ENSLAVE, FATE_GENOCIDE, FATE_LIBERATE };
enum CityRule { RULE_FREE = 0, RULE_OCCUPIED, RULE_ENSLAVED, RULE_PURGED };
// Just causes for war
enum CasusBelli { CB_NONE = 0, CB_RECLAIM, CB_LIBERATE, CB_DEFEND, CB_SANCTIONS, CB_RETALIATE };

struct City {
    int id = 0;
    std::string name;
    int owner = 0, origOwner = 0;
    bool capital = false, origCapital = false;
    int x = 0, y = 0;
    int pop = 1;
    int food = 0;
    int prod = 0;
    int buildKind = BK_NONE, buildId = -1;
    std::vector<uint8_t> has;   // per building
    int borderCulture = 0, claims = 0;
    int hp = 200;
    bool alive = true;
    int founded = 0;
    // derived each turn
    Yields yields;
    int foodSurplus = 0;
    std::vector<int> worked;
    int droughtTurns = 0;   // drought: -33% food while > 0
    Yields greatBonus;      // Great Primates who settled here
    int happy = 0, unhappy = 0;  // derived: citizens' mood (see Happiness.cpp)
    int8_t moodWas = 0;     // mood last turn, to report changes
    int religion = -1;      // the faith most of its people follow (see Religion.cpp)
    int sciRaw = 0;         // derived: science before the cost of zeal
    std::vector<int> pressure;  // per religion: how strongly it is pressing on this city
    // conquest (Conquest.cpp)
    int rule = RULE_FREE, ruleUntil = 0;  // occupied, enslaved or purged, until this turn
    int conqueredFrom = -1;               // who held it before its last conquest
    int capturedPop = 0;                  // its size when taken
    int walls = 0;                        // wall hit points left (see wallMax); city HP can only be hurt once they are down
    int lastHit = -100;                   // the last turn it was attacked
    int strikeTurn = -1;                  // the last turn its archers on the walls fired
    std::vector<int> queue;               // what to build after the current item: pairs of kind, id
    int fate = FATE_ASK;                  // the fate chosen for its people
    bool fateOpen = false;                // the conqueror may still choose
};

// City moods, from worst to best.
enum CityMood { MOOD_UNREST = -2, MOOD_UNHAPPY = -1, MOOD_CONTENT = 0, MOOD_CELEBRATING = 1 };
static const int CONTENT_BASE = 5;  // citizens content with nothing at all

// Where a city's happiness and unhappiness come from.
struct MoodParts {
    int luxuries = 0, buildings = 0, wonders = 0, naturals = 0, traditions = 0, festival = 0, faith = 0, council = 0, level = 0;  // happiness
    int crowding = 0, empire = 0, war = 0, conquest = 0;                                                              // unhappiness
    int happy() const { return luxuries + buildings + wonders + naturals + traditions + festival + faith + council + level; }
    int unhappy() const { return crowding + empire + war + conquest; }
};

// evolutionary pressure that lingers for a few turns after a disaster
struct TempPressure {
    std::string name;
    int cat = 0;
    int value = 0;
    int turns = 0;
};

// The palace (Palace.cpp): the people honour their leader by adding to it, one part at a time, in the
// style of any era they have reached
enum PalacePart { PAL_HALL, PAL_LTOWER, PAL_RTOWER, PAL_LWING, PAL_RWING, PAL_LGARDEN, PAL_RGARDEN, PAL_COURT, PAL_WALL, PAL_COUNT };

struct Civ {
    int id = 0;
    int primate = -1;
    bool player = false;
    bool alive = true;
    bool humans = false;
    bool feral = false;
    std::string name, leader, adjective;
    Color color;
    std::vector<uint8_t> techs;
    std::vector<int> techProgress;
    int research = -1, goal = -1;
    int scienceBank = 0;
    int sciencePerTurn = 0, culturePerTurn = 0, goldPerTurn = 0;
    int culture = 0, cultureTotal = 0, gold = 0;
    std::vector<uint8_t> policies;
    int policiesAdopted = 0;
    std::vector<uint8_t> explored, visible;
    std::vector<uint8_t> war, met;
    std::vector<int> warSince;
    int capital = -1;
    int ruinsExcavated = 0;
    int nameIdx = 0;
    int yieldBonusPct = 0;  // from the level of difficulty (LevelDef): never above 0 for a rival, never below for a human
    int aiSkill = 1;        // how well this civ is played by the AI: 0 loose, 1 sensible, 2 planning, 3 the retired Expert
    // evolution
    std::vector<uint8_t> traits;            // per trait: gained?
    int evoGoal = -1;                       // trait being evolved towards
    std::vector<int> evoPool, evoRate;      // per pressure category
    int battles = 0;                        // fights this turn (conflict pressure)
    TraitFx fx;                             // summed trait effects (derived, not saved)
    std::vector<TempPressure> tempPressures;  // lingering pressure from disasters
    int warheads = 0;       // nuclear warheads in the silos
    // lifetime counters (achievements, statistics)
    int nukesLaunched = 0, timesNuked = 0, citiesCaptured = 0, citiesLost = 0, bandSplits = 0;
    int disastersSuffered = 0, warsDeclared = 0, falloutCleaned = 0, maxBand = 0, shipsSunk = 0;
    int unitsUpgraded = 0, unitsFerried = 0, promotions = 0;
    int routesMade = 0, routesPlundered = 0, bestRoad = 0;
    int naturalsFound = 0, riverSailed = 0;
    int weariness = 0;       // war weariness: grows with war and losses, fades in peace
    int mostCelebrating = 0, mostLuxuries = 0;  // natural wonders seen, river tiles sailed
    int lastDisaster = -100;
    // diplomacy: memories of how others treated us, and treaties
    std::vector<int> grievance;       // wrongs done to us by each civ (decays)
    std::vector<int> goodwill;        // gifts and fair dealing (decays)
    std::vector<int> peaceUntil;      // no war with them before this turn
    std::vector<int> denouncedUntil;  // we have denounced them until this turn
    std::vector<int> lastOffer;       // AI: last turn we proposed something to them
    std::vector<int> embargo;         // 1: we refuse all trade with them
    int dealsMade = 0, backstabs = 0;
    int slavesBought = 0, slavesSold = 0;  // citizens traded as slaves (saved from v41)
    int homeX = -1, homeY = -1;             // where the people began (saved from v42): the AI's bands stay near it
    int grantTurn = -1, granted = 0;        // research grants bought this turn (not saved)
    int lessons = 0;                  // the War Chief's lessons already given (bits; see UIAdvisors.cpp)
    std::vector<int> palace = std::vector<int>(PAL_COUNT, 0);  // each part's style (an era; 0: not built)
    int palaceFavours = 0;            // additions the people wish to make, waiting for the leader's choice
    int palaceEra = 0, palacePopStep = 0, palaceWonders = 0, palaceCaps = 0, palaceBuilt = 0;  // what has been rewarded so far
    int conduct = 0;                  // war conduct: above 0 a warmonger, below 0 a peacekeeper (-100..100, see Conquest.cpp)
    int genocides = 0, lastGenocide = -10000;
    // minor tribes: the tribe's own state...
    bool minor = false;
    int tribe = -1;                   // index into g_tribes
    std::vector<int> influence;       // each major civ's standing with this tribe
    int ally = -1;                    // the major civ it is allied with
    int allySince = 0;                // since when
    int questKind = 0, questTarget = -1, questUntil = 0;
    std::vector<uint8_t> questDone;   // who has completed the current quest
    std::vector<int> lastUnitGift;    // militant tribes: last turn each major was sent troops
    int firstMet = -1;                // the first major to meet them
    // ...and a major civ's dealings with tribes
    int tribeFoodCapital = 0, tribeFoodAll = 0;  // maritime tribes' gifts (derived each turn)
    int questsCompleted = 0, mostAllies = 0;
    // Great Primates
    int greatPts[GK_COUNT] = {};    // points towards the next of each kind
    int greatBorn[GK_COUNT] = {};   // how many of each kind have been born
    int festivalUntil = -1;         // a Great Storyteller's festival: +2 happiness in every city through this turn
    bool preservation = false;      // the Last Human's memories: excavations yield half as much again
    bool metCassandra = false;
    int greatEarned = 0;
    int patronBought[2] = {};       // Great Primates sponsored with gold, and called with faith
    // faith (see Religion.cpp)
    int faith = 0, faithPerTurn = 0, faithTotal = 0;
    int sciRawPerTurn = 0;    // science before the cost of zeal (derived)
    int zeal = 0;             // how strongly the people's faith resists new ideas (derived)
    int zealPenalty = 0;      // % of science lost to it (derived)
    int founded = -1;         // the religion this civ founded
    int missionariesBought = 0, festivalsHeld = 0;
    std::string playerName;      // a hotseat player's name
    int lastAggression = -1000;  // the last turn they declared war (World Council: censure, sanctions)
    int termsAsChair = 0;
    // the AI's invasions (saved from v43, see WarPrep.cpp): the army gathers near the enemy first, war comes after
    int warPrep = -1, warPrepCity = -1, warPrepSince = -10000;  // whom, which city, and since when (kept afterwards: no new plan too soon)
    int warPrepX = -1, warPrepY = -1;                           // where the army gathers
    bool warPrepSeen = false;                                   // the victim has been told of the gathering
    std::vector<int> lastClash;                                 // the last turn we and each other people fought
    int circledTurn = -1;  // when a unit of theirs first went right round the world (saved from v44)
};

// ---- the World Council (see Council.cpp)
enum ResolutionKind { RS_NONPROLIF, RS_ARCHIVES, RS_TRADE, RS_SECULAR, RS_TRIBES, RS_RECLAIM, RS_SANCTIONS, RS_PEACE, RS_ABOLITION, RS_COUNT };  // append only
static const int RES_FOREVER = 1 << 28;  // ActiveResolution::until of a resolution that never lapses
struct ResolutionDef {
    const char* name;
    const char* desc;
    int targets;   // 0: none, 1: one people, 2: two peoples
    int duration;  // turns at standard speed
};
extern const ResolutionDef g_resolutions[RS_COUNT];
enum ChairPower { CP_MEDIATE, CP_LEVY, CP_SANCTION, CP_CENSURE, CP_COUNT };
extern const char* CHAIR_POWER_NAMES[CP_COUNT];
static const int ABUSE_BAR = 3;  // a chair whose abuse of power reaches this cannot stand for election
struct Proposal {
    int kind = -1;              // -1: the proposer (a human) has not chosen yet
    int t1 = -1, t2 = -1;
    int proposer = -1;
    std::vector<int> votes;     // per civ, humans' choices: 1 yes, -1 no, 0 abstain
};
struct ActiveResolution {
    int kind = 0, t1 = -1, t2 = -1, until = 0;
};
struct Council {
    bool formed = false;
    int founded = 0, founder = -1;
    int chair = -1, termStart = 0;
    int nextSession = 0;
    bool electionNext = true;
    int sessions = 0;
    std::vector<Proposal> agenda;           // to be voted on at the next session
    std::vector<int> ballot;                // per civ: the candidate a human votes for (-1: abstain)
    std::vector<ActiveResolution> active;
    std::vector<int> abuse;                 // per civ: abuse of the chair's powers (fades slowly)
    int powersUsed = 0;                     // bit per ChairPower: used this term
    std::vector<std::string> lastResults;   // what happened at the last session
    std::vector<int> lastElection;          // delegates each candidate won at the last election
};

// ---- religion
enum BeliefId {
    // follower beliefs: every city following the religion, whoever rules it
    BL_PRAYER, BL_GROVES, BL_BUILDERS, BL_SONGS, BL_SCRIBES, BL_DEVOUT, BL_MONKS,
    // founder beliefs: the people who founded it
    BL_TITHES, BL_PILGRIMS, BL_WORLD_CHURCH, BL_HOLY_WARRIORS, BL_ORTHODOXY, BL_INQUISITION, BL_NATURAL_PHIL,
    BL_COUNT
};
struct BeliefDef {
    const char* name;
    bool founder;  // founder belief (else follower)
    int zeal;      // how much it adds to (or takes from) its followers' zeal
    const char* desc;
};
extern const BeliefDef g_beliefs[BL_COUNT];
static const int MAX_RELIGIONS = 6;
static const int ZEAL_UNITS = 40;  // zeal at which the faithful will also pay for units
extern const char* RELIGION_NAMES[];
extern const int NUM_RELIGION_NAMES;
struct Religion {
    std::string name;
    int founder = -1, holyCity = -1, founded = 0;
    int nameIdx = 0;          // also picks its colour and symbol
    bool enhanced = false;
    std::vector<int> beliefs;
    int followers = 0;        // cities following it (derived each turn)
};

// Influence thresholds with a minor tribe.
static const int TRIBE_FRIEND = 30, TRIBE_ALLY = 60;
enum TribeStatus { TS_WAR = -1, TS_NEUTRAL = 0, TS_FRIEND = 1, TS_ALLY = 2 };
enum TribeQuest { TQ_NONE, TQ_ROUTE, TQ_FERALS };

// ---- diplomacy
enum AgreementKind { AG_OPEN_BORDERS, AG_RESEARCH, AG_DEFENSIVE, AG_FRIENDSHIP, AG_RESOURCE, AG_GOLD_PER_TURN, AG_COUNT };
struct Agreement {
    int kind = 0;
    int a = -1, b = -1;  // mutual kinds: the two parties; open borders, resource, gold: a gives to b
    int until = 0;       // the turn it ends
    int value = 0;       // resource id, or gold per turn
};
// append only (saved in pending offers). DI_SLAVES: one citizen of the giver's city (value) moves to the taker's capital
enum DealItemKind { DI_GOLD, DI_GPT, DI_RESOURCE, DI_OPEN_BORDERS, DI_RESEARCH, DI_DEFENSIVE, DI_FRIENDSHIP, DI_PEACE, DI_WAR_ON, DI_CITY, DI_SLAVES, DI_TILE, DI_COUNT };  // DI_TILE: one tile (value: its index) on the shared border
struct DealItem {
    int kind = 0;
    int from = -1;   // the side giving it; -1 for mutual agreements
    int value = 0;   // gold, gold per turn, resource id, the civ to declare war on, the city or the tile ceded
};
struct Deal {
    int a = -1, b = -1;  // a proposes to b
    std::vector<DealItem> items;
    bool demand = false; // a tribute demand: refusing it angers them
};

// The history of a game, recorded every turn for the end-game timeline (History.cpp)
enum HistStat { HS_SCORE, HS_CITIES, HS_POP, HS_LAND, HS_GOLD, HS_SCIENCE, HS_CULTURE, HS_FAITH, HS_MILITARY, HS_TECHS, HS_WONDERS, HS_ERA, HS_COUNT };
enum HistKind { HK_FOUND, HK_CAPTURE, HK_RAZE, HK_TRANSFER, HK_WONDER, HK_WAR, HK_PEACE, HK_RELIGION, HK_NUKE, HK_FALL, HK_ERA, HK_GONE, HK_VICTORY, HK_VOYAGE, HK_COUNT };
struct HistEvent {
    int turn = 0, kind = 0, civ = -1, other = -1, x = -1, y = -1;
    std::string text;
};
struct HistCity { int id = 0, owner = -1, x = 0, y = 0; };  // owner -1: the city is gone
struct HistTurn {
    int turn = 0;
    std::string date;
    std::vector<int> stats;              // civs x HS_COUNT
    std::vector<int> tiles;              // pairs: tile index, new owner (-1 none)
    std::vector<HistCity> cities;        // cities founded, changing hands or gone this turn
};

// What a notification is about, so the player can choose which to see.
enum NoteCat { NC_COMBAT, NC_DIPLO, NC_CITY, NC_TRADE, NC_WORLD, NC_COUNT };
NoteCat classifyNote(const std::string& text);
struct Notification {
    int turn = 0;
    std::string text;
    int x = -1, y = -1;
    int cat = NC_WORLD;
};

enum PopupKind { POP_INFO, POP_NUKE, POP_INTRO, POP_TECH, POP_RUIN, POP_WAR, POP_VICTORY, POP_DEFEAT, POP_WONDER, POP_EVOLUTION, POP_DISASTER, POP_SETTLE, POP_DEAL, POP_NATURAL, POP_GREAT, POP_CAPTURE, POP_ERA };
struct Popup {
    int kind = POP_INFO;
    std::string title, body;
    int x = -1, y = -1;
    int deal = -1;  // POP_DEAL: index into Game::offers
    int city = -1;  // POP_CAPTURE: the conquered city
};

struct GameSettings {
    int primate = 0;
    int mapSize = 1;     // 0 small, 1 standard, 2 large
    int difficulty = LEVEL_DEFAULT;  // index into g_levels
    uint64_t seed = 1;
    bool allAI = false;  // simulation / test mode
    int speed = 1;       // 0 quick, 1 standard, 2 epic
    bool tutorial = false;  // guide a new player step by step
    int mapType = 0;     // MapType
    int seaLevel = 1;    // 0 low, 1 medium, 2 high
    std::vector<int> hotseat;  // hotseat: the primates of human players 2, 3, ... (player 1 is 'primate')
    std::vector<std::string> playerNames;  // hotseat: each human's name (player 1 first); empty: "Player N"
    int turnTimer = 0;         // hotseat: seconds each human has for a turn (0: no limit)
    int rivals = -1;           // computer-played species besides the humans (-1: as suits the map size)
    int tribes = -1;           // minor tribes (-1: as suits the map size)
    int victories = 15;        // which victories can be won (bits of VictoryKind); the last survivor always wins
};
enum VictoryKind { VK_REBIRTH = 1, VK_DOMINATION = 2, VK_CULTURAL = 4, VK_TIME = 8 };
enum MapType { MT_CONTINENTS, MT_PANGAEA, MT_ARCHIPELAGO, MT_FRACTAL, MT_COUNT };
extern const char* MAP_TYPE_NAMES[MT_COUNT];
extern const char* SEA_LEVEL_NAMES[3];

struct CombatResult {
    bool happened = false;
    int dmgToDef = 0, dmgToAtt = 0;
    bool defenderDied = false, attackerDied = false, cityCaptured = false;
    bool hitWalls = false;  // the blow fell on a city's walls
};

struct Pt { int x, y; };

// A record of one attack, kept briefly so the interface can animate it. Not saved.
struct CombatFx {
    uint64_t seq = 0;
    int attacker = -1, atkType = 0, atkOwner = -1;
    int ax = 0, ay = 0, tx = 0, ty = 0;
    int dmgDef = 0, dmgAtt = 0;
    bool ranged = false, defDied = false, attDied = false, city = false;
};

struct Pressure {
    std::string name;
    int value;
    int cat;  // PressureCat
    std::string why;
};

class Game {
public:
    // ---- state
    int W = 0, H = 0;
    std::vector<Tile> tiles;
    std::vector<Civ> civs;
    std::vector<Unit> units;
    std::vector<City> cities;
    std::vector<HumanSite> sites;
    std::vector<int> wonderCity;   // per building index, city id or -1
    int turn = 1;
    int player = -1;  // the human whose turn it is (in hotseat games each human takes a turn in civ order)
    bool human(int c) const { return c >= 0 && c < (int)civs.size() && civs[c].player; }
    int numHumans() const;
    std::vector<int> viewers() const;       // who hears world news: every human (the watched civ in an all-AI game)                  // living human players
    int nextHuman(int after) const;         // the next living human after civ 'after' this turn, or -1
    void switchPlayer(int c);
    void deliverPopup(int c, const Popup& p);  // now, or kept until that human's turn
    void aiOfferTo(int c, int p);
    bool offerToHuman(const Deal& d);           // hotseat: one human proposes a deal to another, answered on their turn               // hand the game to another human: their messages and pop-ups come back
    Rng rng;
    GameSettings settings;
    bool warHappened = false;
    bool gameOver = false;
    int winner = -1;
    std::string victoryType;
    std::vector<Notification> log;
    std::vector<Popup> popups;
    // hotseat: each waiting human's own messages and pop-ups, kept until their turn
    std::vector<std::vector<Notification>> heldLog;
    std::vector<std::vector<Popup>> heldPopups;
    bool nukeAnimPending = false;
    // strategic resources owned by each civ (cached; rebuilt when territory or techs change)
    mutable std::vector<std::vector<int>> resCache;
    mutable bool resDirty = true;
    mutable std::vector<std::vector<uint8_t>> allyRes;  // resources reaching each civ from allied tribes (cache)
    mutable int allyResTurn = -1;
    void markResourcesDirty() { resDirty = true; }
    int resourceCount(int c, int r) const;
    bool hasResource(int c, int r) const;   // Scrap Metal also counts as Iron
    bool hasNeeds(int c, const std::vector<int>& needs) const;
    bool unitBelongsTo(int c, int u) const;
    // game speed: everything that costs points or lasts a number of turns is scaled by speedPct
    int speedPct = 150;   // length of time: durations, calendar, fallout decay
    int costPct = 180;    // cost of everything: science, production, growth, culture, evolution
    int maxTurns = 500;
    int sc(int v) const { return (int)((long long)v * costPct / 100); }
    int dur(int turns) const { return turns * speedPct / 100; }
    // Bigger maps give each species more room and bigger empires, so (as in Civilization) research,
    // traditions and the Rebirth Project cost more on them. Derived from the map size, not saved.
    int mapCostPct() const { static const int P[] = {100, 130, 170}; return P[std::clamp(settings.mapSize, 0, 2)]; }
    int researchCost(int v) const { return (int)((long long)sc(v) * mapCostPct() * 140 / 10000); }  // +40%: Great Primates (born and bought), happier cities, the World Council, fewer wars and more buildings speed things up
    int eraGate(int c, int t) const;                      // the first era that must be finished before t can be studied (-1: none)
    std::vector<uint8_t> techPath(int c, int goal) const; // every technology still needed for goal, itself included
    std::string techUnlocks(int c, int t) const;
    int techCost(int t) const { return researchCost(g_techs[t].cost); }
    int traitCost(int t, int k) const { return sc(g_traits[t].cost[k]); }
    int statWars = 0, statCaptures = 0, statRazes = 0, statNukes = 0;  // diagnostics only (not saved)

    // ---- setup (MapGen.cpp)
    void newGame(const GameSettings& s);
    void generateMap();
    void placeHumanity();
    std::vector<Pt> chooseStarts(int count);

    // ---- map helpers
    bool inMap(int x, int y) const { return x >= 0 && y >= 0 && x < W && y < H; }
    int idx(int x, int y) const { return y * W + x; }
    // the world is round: its east and west edges meet (there is no way over the poles)
    int wrapX(int x) const { x %= W; return x < 0 ? x + W : x; }
    int wrapDx(int from, int to) const {  // the short way from one column to another: below 0 is westwards
        int d = wrapX(to - from);
        return d > W / 2 ? d - W : d;
    }
    Tile& at(int x, int y) { return tiles[idx(x, y)]; }
    const Tile& at(int x, int y) const { return tiles[idx(x, y)]; }
    int neighbors(int x, int y, Pt out[6]) const;
    bool neighborDir(int x, int y, int dir, Pt& out) const;  // dir 0..5 = E, NE, NW, W, SW, SE
    int dist(int x1, int y1, int x2, int y2) const;
    std::vector<Pt> ring(int x, int y, int radius) const;  // all tiles within radius
    bool isWater(int x, int y) const { return g_terrain[at(x, y).terrain].water; }
    bool isLand(int x, int y) const { return !isWater(x, y); }

    // ---- civ queries
    Civ& civ(int i) { return civs[i]; }
    bool hasTech(int c, int t) const { return t < 0 || civs[c].techs[t]; }
    bool hasGold(int c) const { return hasTech(c, ID.tCurrency); }
    // the treasury and the upkeep of armies (Economy.cpp): before Currency, civ.gold holds FOOD STORES
    bool paysUpkeep(const Unit& u) const;
    int upkeepOf(const Unit& u) const;
    int unitSupply(int c) const;                 // units supported for free
    int buildingUpkeep(int b) const;             // gold a turn, once there is money
    int cityUpkeep(const City& city) const;
    int civBuildingUpkeep(int c) const;
    int unitUpkeep(int c) const;                 // per turn, for all units beyond the free ones
    bool hasTreasury(int c) const;               // Currency, or a city to keep food stores in
    bool hasCache(int c) const;                  // at least one Food Cache: unlimited stores and a bigger harvest
    int storesCap(int c) const;                  // the most food a people without a Food Cache can put by
    void bankIncome(int c);
    int tributeNet(int c) const;                 // per turn, from deals: received less paid
    int perTurnToGive(int c) const;              // income not yet promised away
    int storesIncome(const City& city) const;    // food put into store each turn, before Currency (with a treasury)
    int buildingStores(const City& city) const;  // Storehouses and the like: to the treasury every turn
    static const char* projectName(int id);
    static int projectTech(int id);
    int prosperityOf(const City& city) const;    // treasury from a city working for Prosperity
    std::string treasuryName(int c) const;       // "Gold" or "Food stores"
    std::string treasuryAmount(int c, int amount) const;  // "40 gold" / "40 food"
    void payUpkeep(int c);
    int extraUpkeep(int c, int unitType) const;
    void aiTrimArmy(int c);
    void aiSpend(int c);
    void meltdowns(int c);
    // research grants: gold buys science at GRANT_RATE gold each, up to a fifth of the civ's own science a turn
    static const int GRANT_RATE = 5;
    int grantRoom(int c) const;       // science that can still be bought this turn
    bool fundResearch(int c, int science);  // a treasury beyond what it needs to keep buys buildings
    bool hasPolicy(int c, int p) const { return civs[c].policies[p] != 0; }
    int policyPct(int c, PolicyEffect e) const;
    bool ownsWonderSpecial(int c, BSpecial s) const;
    bool atWar(int a, int b) const;
    bool isPrimateCiv(int c) const { return c >= FIRST_PRIMATE_CIV; }
    const PrimateDef* primate(int c) const { return civs[c].primate >= 0 ? &g_primates[civs[c].primate] : nullptr; }
    int era(int c) const;
    int score(int c) const;
    int numCities(int c) const;
    int militaryPower(int c) const;
    std::string dateString(int t) const;     // full date for the current turn (t only matters in the prologue)
    std::string shortDate() const;           // compact form for narrow windows
    long long yearAF = 0;                    // years since the Fall (advances by yearsPerTurn)
    int yearsPerTurn() const;                // depends on how far the most advanced species has come
    std::string calendarPhase() const;

    // ---- techs (Game.cpp)
    bool canResearch(int c, int t) const;
    void setResearch(int c, int t);
    void setGoal(int c, int t);
    int nextTowardGoal(int c, int goal) const;
    void grantTech(int c, int t, bool announce = true);
    void addScience(int c, int amount);
    int researchTurns(int c) const;

    // ---- evolution
    bool hasTrait(int c, int t) const { return t >= 0 && t < (int)civs[c].traits.size() && civs[c].traits[t]; }
    int traitCount(int c) const;
    bool capstoneTaken(int c) const;
    int strandsStarted(int c) const;
    bool strandStarted(int c, int strand) const;
    bool canEvolve(int c, int t) const;          // prerequisites met (cost aside)
    bool affordable(int c, int t) const;
    int evolveTurns(int c, int t) const;         // -1 = this species lacks a needed pressure
    std::string traitBlocker(int c, int t) const;
    void setEvoGoal(int c, int t);
    void gainTrait(int c, int t);
    void refreshTraitFx(int c);
    int aiChooseTrait(int c);
    int bestFitStrand(int c) const;
    std::vector<Pressure> evolutionPressures(int c) const;
    std::vector<int> evolutionRates(int c) const;
    void processEvolution(int c);

    // ---- traditions
    int policyCost(int c) const;
    bool canAdopt(int c, int p) const;
    bool policyOpen(int c, int p) const;  // the one before it in its line is adopted, and its technology known
    void adoptPolicy(int c, int p);

    // ---- tiles & cities
    Yields tileYields(int c, int x, int y) const;
    bool resourceVisible(int c, int x, int y) const;
    bool resourceTapped(int x, int y) const;   // is the tile's resource in use: improved as it needs, or under a city (tribes live off the land)
    int neededImp(int c, int x, int y) const;  // the improvement that would open this tile's known resource to c (IMP_NONE: nothing to do)
    void computeCity(City& city);
    int growthThreshold(int pop) const;
    int cityStrength(const City& city) const;
    int cityStrikeStrength(const City& city) const;  // x10: the archers on its walls
    bool spotterNear(int c, int x, int y) const;    // one of c's support units on or next to (x,y)
    bool hillShot(int fx, int fy, int tx, int ty) const;  // firing from hills down onto lower ground
    int attackRange(const Unit& u, int fx, int fy, int tx, int ty) const;  // ranged reach from (fx,fy) at (tx,ty); tx<0: ignoring hills
    int maxAttackRange(const Unit& u, int fx, int fy) const;  // the most it could reach from there (with a hill shot)
    int cityMaxHP(const City& city) const;
    int wallMax(const City& city) const;
    std::string buildName(int kind, int id) const;
    int repairCost(const City& city) const;  // Repair Walls in this city
    int repairWait(const City& city) const;
    int wallRebuildCost(const City& city) const;  // production to mend the walls from nothing
    int repairCap(const City& city) const;        // most wall points masons can raise in a turn
    int repairPerTurn(const City& city, int prod) const;  // wall points this much production raises in a turn  // turns before a city hit recently may start (or finish) Repair Walls; 0 = now
    int cityBuildCost(const City& city, int kind, int id) const { return kind == BK_PROJECT ? repairCost(city) : buildCost(city.owner, kind, id); }  // a unit's, building's or project's name
    static const char* projectDesc(int id);          // walls: Palisade 100, Stone Walls 150, Bastion 200 (they stack)
    static bool isWall(int b);
    static double wallDamageMult(const UnitDef& d);  // how well a unit breaks walls
    bool canFoundAt(int c, int x, int y, std::string* why = nullptr) const;
    City* cityAt(int x, int y);
    const City* cityAt(int x, int y) const;
    int foundCity(int c, int x, int y);
    // ---- roaming bands (Bands.cpp): the nomadic age before the first settlement
    static const int BAND_MAX = 8;
    bool canSettle(int c) const;                  // Speech evolved and Cultivation discovered
    bool nomadic(int c) const { return numCities(c) == 0; }
    int numBands(int c) const;
    int bandMembers(int c) const;
    int forageFood(int c, int x, int y) const;    // food a band would gather from one tile now
    int bandForage(const Unit& u, std::vector<int>* tiles = nullptr) const;  // food gathered this turn
    int bandGrowth(int size) const;               // food needed for the next member
    int bandScience(const Unit& u) const;
    int bandCulture(const Unit& u) const;
    int settlePop(const Unit& u) const { return 1 + (u.band - 1) / 2; }
    int settleBand(Unit& u);                      // found a city with the band; city id or -1
    bool splitBand(Unit& u);
    bool raiseWarParty(Unit& u);
    bool sendScout(Unit& u);
    int scoutCount(int c) const;  // Recon units: a wandering people sends out only one at a time
    bool hurtBand(Unit& u, int loss, const std::string& why);  // true if the band was wiped out
    bool bandSpawnSpot(const Unit& u, bool military, Pt& out) const;
    void processBands(int c, int& sci, int& cult);
    void regrowForage();
    bool nomadDisaster(int c);
    void aiBand(Unit& u);
    // ---- nuclear weapons (Nukes.cpp)
    static const int NUKE_RANGE = 12;
    bool canNukeAt(int c, int x, int y, std::string* why = nullptr) const;
    bool launchNuke(int c, int x, int y);
    void aiNukes(int c);
    std::vector<Pt> blasts;  // detonations this turn, for the UI to show (not saved)
    void claimTile(City& city, int x, int y);
    bool canBuild(const City& city, int kind, int id) const;
    bool canQueue(const City& city, int kind, int id) const;  // as canBuild, but what is being built or queued counts as standing
    int buildCost(int c, int kind, int id) const;
    int buyCost(const City& city) const;
    bool buy(City& city);
    void setProduction(City& city, int kind, int id);
    bool startNextInQueue(City& city);  // the current item is done or impossible: move on to the next one that can be built
    void enqueue(City& city, int kind, int id);  // add to the end of the queue (or build it now if nothing is being built)
    std::vector<int> availableUnits(int c) const;
    std::vector<int> availableBuildings(const City& city) const;
    int uniqueFor(int c, int baseUnit) const;
    bool unitObsolete(int c, int u) const;
    int turnsToBuild(const City& city) const;
    int turnsToGrow(const City& city) const;
    int ruinTilesInTerritory(const City& city) const;
    void captureCity(City& city, int newOwner);

    // ---- religion (Religion.cpp)
    std::vector<Religion> religions;
    int maxReligions() const;
    int foundCost() const;
    int enhanceCost() const;
    int missionaryCost(int c) const;
    int festivalCost(int c) const;
    bool canFoundReligion(int c, std::string* why = nullptr) const;
    bool canEnhanceReligion(int c, std::string* why = nullptr) const;
    bool beliefTaken(int b) const;
    bool hasBelief(int r, int b) const;
    bool founderHas(int c, int b) const;  // does c's own religion have this (founder) belief?
    int stateReligion(int c) const;       // the faith of c's capital
    int holyCityReligion(const City& ci) const;  // the religion whose holy city this is, or -1
    bool foundReligion(int c, int nameIdx, int follower, int founderBelief);
    bool enhanceReligion(int c, int follower, int founderBelief);
    bool buyMissionary(int c, std::string* why = nullptr);
    bool canPreach(const Unit& u, std::string* why = nullptr) const;
    City* preachTarget(const Unit& u) const;
    bool preach(Unit& u);
    int faithBuyCost(const City& city) const;  // Faith to finish what a city is making: buildings, and units with zeal 40+ (0: not possible)
    bool buyWithFaith(City& city);
    bool canHoldFestival(int c, std::string* why = nullptr) const;
    bool holdFestival(int c);
    void religionTurn();
    void convertCity(City& ci, int r, bool announce);
    int zealOf(int c, int* share = nullptr, int* beliefs = nullptr, int* traditions = nullptr) const;
    static int zealToPenalty(int zeal);
    int religionPressure(const City& from, const City& to, int r) const;  // pressure a city sends another each turn
    bool nearFaithful(int c, int x, int y) const;  // Holy Warriors: within 2 tiles of a city following c's religion
    void aiReligion(int c);
    int aiPickBelief(int c, bool founder) const;

    // ---- the World Council (Council.cpp)
    Council council;
    int delegates(int c, bool election = false) const;
    bool resolutionActive(int kind) const;
    bool sanctioned(int c) const;
    bool validProposal(const Proposal& p, std::string* why = nullptr) const;
    bool setProposal(int slot, int kind, int t1, int t2);  // the proposer (a human) chooses
    void setVote(int c, int slot, int vote);
    void setBallot(int c, int candidate);
    bool canStand(int c, std::string* why = nullptr) const;  // may stand for election as chair
    int powerAbuse(int power, int t1, int t2) const;          // the abuse the chair would incur
    bool canUsePower(int c, int power, int t1, int t2, std::string* why = nullptr) const;
    bool usePower(int c, int power, int t1, int t2);
    std::string proposalText(const Proposal& p, int viewer) const;
    void councilTurn();
    void holdSession();
    void prepareAgenda();
    void passResolution(const ActiveResolution& r);
    int aiVoteOn(int c, const Proposal& p) const;  // -1 no, 0 abstain, 1 yes
    int aiResolutionValue(int c, const Proposal& p) const;
    Proposal aiPropose(int c) const;
    int aiCandidate(int c) const;
    void aiChairPowers(int c);

    // ---- units
    int spawnUnit(int c, int type, int x, int y);
    void killUnit(Unit& u);
    Unit* militaryAt(int x, int y);
    Unit* civilianAt(int x, int y);
    std::vector<Unit*> unitsAt(int x, int y);
    int maxMoves(const Unit& u) const;
    int moveCost(const Unit& u, int fx, int fy, int tx, int ty) const;  // -1 impassable
    bool canEnter(const Unit& u, int x, int y) const;
    // A tile -> units index, built for the length of a path search (units cannot move meanwhile), so
    // canEnter and transportAt need not scan every unit for every tile the search looks at.
    mutable std::vector<int> occHead, occNext;
    mutable int occDepth = 0;
    struct OccScope {
        const Game& g;
        explicit OccScope(const Game& gm);
        ~OccScope() { g.occDepth--; }
    };
    template <class F> void forUnitsAt(int x, int y, F f) const {
        if (occDepth > 0) {
            for (int i = occHead[idx(x, y)]; i >= 0; i = occNext[i]) f(units[i]);
        } else {
            for (auto& o : units) if (o.alive && o.x == x && o.y == y) f(o);
        }
    }
    bool canEmbark(int c, int x, int y) const;
    bool isCoastal(int x, int y) const;  // next to water
    void aiNaval(Unit& u);
    // just wars, war conduct and conquered cities (Conquest.cpp)
    static const char* casusBelliName(int cb);
    int casusBelli(int a, int b, std::string* why = nullptr) const;
    int warConductCost(int a, int b) const;
    void addConduct(int c, int v);
    std::string conductName(int c) const;
    bool canLiberate(const City& city) const;
    static const char* fateName(int fate);
    bool chooseCityFate(City& city, int fate);
    void transferCity(City& city, int to);
    int aiCityFate(const City& city) const;
    void conquestTurn();
    // aircraft (Air.cpp)
    static const int AIR_CAP = 4;  // aircraft one city can base
    static const int CITY_STRIKE_RANGE = 2;
    int airUnitsAt(int x, int y, int c, int exclude = -1) const;
    int rebaseRange(const Unit& u) const;
    bool canRebase(const Unit& u, int x, int y, std::string* why = nullptr) const;
    bool rebase(Unit& u, int x, int y);
    double flakStrength(int attacker, int tx, int ty) const;
    const Unit* interceptorFor(int c, int tx, int ty) const;
    bool airIntercept(Unit& u, int tx, int ty, CombatResult& res);
    int aiBestAir(int c, bool fighter) const;
    int aiAirWant(int c, bool warNow) const;
    bool aiEnemyFlies(int c) const;
    void aiAir(Unit& u);
    // exploring (AIExplore.cpp)
    int unknownAround(int c, int x, int y, int r) const;
    bool aiExploreTarget(const Unit& u, int& tx, int& ty, int maxSteps) const;
    int aiFrontier(int c, bool water) const;
    mutable std::vector<std::array<int, 3>> aiFrontierCache;  // per civ: turn, unknown land, unknown water within reach
    bool aiMetEveryone(int c) const;
    int aiScoutWant(int c) const;
    int aiExplorerShips(int c) const;
    bool aiScout(Unit& u);
    bool aiExploreSea(Unit& u);
    double aiSeafaringValue(int c, int t) const;
    // ---- Great Primates (Great.cpp)
    int cassandraTurn = -1;  // when the blue box fell (-1: not yet)
    int cassandraPlan = -1;  // the turn it is due to fall, decided at the start (-1: not in this game)
    int cassandraX = -1, cassandraY = -1;
    enum GreatAct { GA_USE, GA_JOIN };
    int greatKind(const Unit& u) const;              // -1 if not a Great Primate
    int greatCost(int c, int kind) const;
    void addGreatPoints(int c, int kind, int pts);
    void greatTurn(int c, int sci, int cult, int gold, int prod);
    int spawnGreat(int c, int kind, int x = -1, int y = -1);
    bool canGreatAct(const Unit& u, int act, std::string* why = nullptr) const;
    std::string greatActName(const Unit& u, int act) const;
    std::string greatActTip(const Unit& u, int act) const;
    bool greatAct(Unit& u, int act);
    // Patronage: gold (from Banking) or faith (with a state religion and Theology) brings the next Great Primate of a kind
    enum PatronPay { PAY_GOLD, PAY_FAITH };
    int patronCost(int c, int kind, int pay) const;  // 0 if this kind cannot be had that way
    bool canPatronise(int c, int kind, int pay, std::string* why = nullptr) const;
    bool patronise(int c, int kind, int pay);
    void aiPatronage(int c);
    void cassandraCheck();
    void aiGreat(int c);
    // ---- minor tribes (Tribes.cpp)
    bool isMinor(int c) const { return c >= FIRST_PRIMATE_CIV && c < (int)civs.size() && civs[c].minor; }
    bool isMajor(int c) const { return c >= FIRST_PRIMATE_CIV && c < (int)civs.size() && !civs[c].minor; }
    int numMajors() const;
    void placeTribes(const std::vector<Pt>& starts);
    int tribeStatus(int major, int tribe) const;
    int influenceFor(int major, int tribe) const;
    void addInfluence(int major, int tribe, int amount, const std::string& why = "");
    int giftInfluence(int major, int tribe, int gold) const;
    bool giftGold(int major, int tribe, int gold);
    bool allyResource(int c, int r) const;           // a tribe allied with c has it
    std::string tribeTitle(int tribe) const;          // "the Tarsiers of Bohol"
    std::string tribeBonusText(int tribe) const;
    std::string questText(int tribe) const;
    void tribesTurn();
    void aiMinorTurn(int c);
    void aiTribes(int c);
    void tribeDeclaredOn(int major, int tribe);
    void feralKilled(int killer, const Unit& feral);
    bool tribePeaceOk(int major, int tribe, std::string* why = nullptr) const;
    // ---- happiness and luxuries (Happiness.cpp)
    std::vector<int> luxuriesOf(int c) const;   // distinct luxuries you own or are lent
    int luxuryCount(int c) const { return (int)luxuriesOf(c).size(); }
    MoodParts moodParts(const City& city) const;
    int moodOf(const City& city) const;
    static const char* moodName(int mood);
    void wearinessTurn(int c);
    void addWeariness(int c, int amount);
    void reportMood(City& city);
    // ---- rivers and terrain features (Rivers.cpp)
    std::vector<NaturalSite> naturals;
    int tutorialStep = -1;  // the tutorial's current step (-1: no tutorial); the steps live in the interface
    int dirTo(int fx, int fy, int tx, int ty) const;           // 0..5, or -1 if not neighbours
    bool hasRiver(int x, int y) const { return !isWater(x, y) && at(x, y).river != 0; }
    bool riverLink(int fx, int fy, int tx, int ty) const;      // a river runs straight from one tile into the other
    bool downstream(int fx, int fy, int tx, int ty) const;     // ... and flows that way
    bool isFalls(int x, int y) const;                          // boats cannot pass a waterfall
    bool waterStep(int fx, int fy, int tx, int ty, bool ocean, bool river) const;  // could a boat go this way?
    bool isPort(int x, int y) const;                           // on the coast, a lake or a navigable river
    bool freshWater(int x, int y) const;                       // on or beside a river, lake or oasis
    bool shipCanStand(const Unit& u, int x, int y) const;
    // ---- canals (Canals.cpp)
    bool hasCanal(int x, int y) const { return at(x, y).canal != 0; }
    bool isLock(int x, int y) const { return at(x, y).canal != 0 && at(x, y).hills; }  // on hills a canal is a lock
    bool canalGround(int c, int x, int y, std::string* why = nullptr) const;
    bool canCanal(const City& city, int tile, bool planned = false, std::string* why = nullptr) const;
    bool canalPlanned(int c, int tile, int exceptCity) const;
    std::vector<int> canalSites(const City& city) const;       // every tile this city could dig now, or queue
    int canalCost(int tile) const;
    bool canalToSea(int x, int y) const;
    bool seaPort(int x, int y) const { return isCoastal(x, y) || canalToSea(x, y); }  // by the water, or joined to it by canal
    void finishCanal(City& city, int tile);
    std::vector<int> aiCanalPlan(const City& city) const;
    void generateRivers(const std::vector<double>& elev);
    void generateFeatures();
    void discoverNaturals(int c, int x, int y, int r);
    void volcanoTurn();
    // ---- diplomacy (Diplomacy.cpp)
    std::vector<Agreement> agreements;
    // ---- trade and roads (Trade.cpp)
    std::vector<TradeRoute> routes;
    int roadLevelAt(int x, int y) const;               // cities count as roads
    int bestRoad(int c) const;                         // the best road level civ c can build
    std::vector<int> roadPath(int c, int x, int y, int tx, int ty) const;  // the tiles a road from here to there would take (own and open land)
    bool aiRoadWork(Unit& u, bool wide);               // build, or go and build, the nearest road wanted; false: none left
    bool roadRoute(Unit& u);                           // carry on with a road to (routeX, routeY); false: finished, or no way there
    int roadOption(const Unit& u) const;               // next road level a Gatherer could build here, or -1
    int tradeCapacity(int c) const;                    // trade routes (and caravans) civ c may have
    int tradeUsed(int c) const;                        // active routes plus caravans in the field
    int routesOf(int c) const;
    std::vector<RouteOption> tradeOptions(const Unit& u) const;
    RouteOption routeOption(int c, int from, int to, bool sea) const;
    bool establishRoute(Unit& u, int toCity, bool sea);
    Yields routeYields(const TradeRoute& r, bool forOrigin) const;
    Yields cityTradeYields(const City& city) const;   // all routes starting or ending here
    bool routeValid(const TradeRoute& r, std::string* why = nullptr) const;
    void endRoute(size_t i, bool comeHome, const std::string& why);
    void tradeTurn();
    void cancelRoutesBetween(int a, int b, const std::string& why);
    void aiTrader(Unit& u);
    std::vector<int> tradePath(int c, int from, int to, bool sea) const;
    const std::vector<uint8_t>& aiRoadWant(int c) const;
    mutable std::vector<std::vector<uint8_t>> roadWant;  // AI: road plans per civ (cache, not saved)
    mutable std::vector<int> roadWantTurn;
    // the timeline (History.cpp)
    std::vector<HistTurn> history;
    std::vector<HistEvent> histEvents;
    std::vector<int8_t> histOwner;       // tile owners as last recorded
    std::vector<int> histCityOwner;      // city owners as last recorded (-2 never seen, -1 gone)
    void recordHistory();
    void palaceTurn(int c);                     // new favours for great moments
    bool canBuildPalace(int c, int part, int style, std::string* why = nullptr) const;
    bool buildPalace(int c, int part, int style);
    static const char* palacePartName(int part);
    void histEvent(int kind, int civ, int other, int x, int y, const std::string& text);
    int histStat(int c, int stat) const;  // the value of a stat now
    static const char* histStatName(int stat);
    std::vector<Deal> offers;        // AI proposals waiting for the player's answer (not saved)
    int opinion(int c, int o, std::vector<std::pair<std::string, int>>* why = nullptr) const;  // c's view of o
    int attitude(int c, int o) const;  // -2 hostile, -1 unfriendly, 0 neutral, 1 friendly, 2 close
    static const char* attitudeName(int a);
    bool hasAgreement(int kind, int a, int b) const;
    const Agreement* findAgreement(int kind, int a, int b, int value = -1) const;
    int agreementTurnsLeft(int kind, int a, int b) const;
    void endAgreements(int a, int b);  // war breaks every treaty between them
    // borders: open to everyone until the owner discovers Tribal Law, then closed except by treaty
    bool bordersClosed(int owner) const { return owner >= FIRST_PRIMATE_CIV && hasTech(owner, ID.tLaw); }
    bool bordersOpenTo(int owner, int mover) const { return !bordersClosed(owner) || hasAgreement(AG_OPEN_BORDERS, owner, mover); }
    // embargoes: no trade of any kind between the two
    bool embargoed(int a, int b) const;
    bool canEmbargo(int a, int b, std::string* why = nullptr) const;
    void setEmbargo(int a, int b, bool on);
    bool canDeclareWar(int a, int b, std::string* why = nullptr) const;
    int diploSciPct(int c) const;
    bool lentResource(int c, int r) const;
    std::vector<int> tradeableResources(int giver, int receiver) const;
    bool dealItemValid(const Deal& d, const DealItem& it, std::string* why = nullptr) const;
    double dealValue(int c, const Deal& d, std::string* why = nullptr) const;  // how much civ c (AI) likes the deal
    bool aiAccepts(int c, const Deal& d, std::string* why = nullptr) const;
    bool executeDeal(const Deal& d);
    std::string dealItemText(const DealItem& it, int viewer) const;
    // cities change hands only in a peace treaty
    double cityWorth(int c, const City& city) const;           // how much civ c values owning this city
    bool cityReturns(const City& city, int to) const;          // handing it back to the people it was taken from
    // land in deals (Land.cpp)
    bool tileCedable(int giver, int taker, int i, std::string* why = nullptr) const;
    std::vector<int> borderTiles(int giver, int taker) const;  // every tile the giver could cede to the taker
    double tileWorth(int c, int i) const;
    std::string tileText(int i, int viewer) const;             // "land near X (Iron, Hills)"
    void cedeTile(int i, int giver, int taker);
    int bestBorderTile(int giver, int taker, bool resourceOnly) const;
    bool aiLandOffer(int c, int o, Deal& d) const;
    std::vector<int> cessionCandidates(int giver, int taker) const;  // the giver's cities that could be ceded, most likely first
    bool aiPeaceWithTerms(int from, int to, bool give);        // AI to AI: peace that hands a city to 'from' (give: from 'from')
    void aiPeaceTalks(int from, int to);
    double peaceValue(int c, int o) const;
    double luxuryPrice(int c, int o, int already) const;    // what c asks o for one, having sold them this many
    int idleWar(int a, int b) const;                        // turns of a war since anyone last fought
    void denounce(int a, int b);
    void expelUnits(int a, int b);  // a's military leaves b's lands
    void diplomacyTurn();
    void aiPacts(int c);
    void aiOffers(int c);
    void answerOffer(int idx, bool accept);
    int dealTurns() const { return dur(30); }
    // ---- upgrades and transports (Transport.cpp)
    bool canTrain(int c, int unitType) const;     // tech, resources and species allow it
    int upgradeTarget(const Unit& u) const;       // the best unit this one can become now, or -1
    int upgradeGold(const Unit& u, int to) const;
    int upgradeProd(const Unit& u, int to) const; // before Currency: production from the city it stands in
    bool canUpgrade(const Unit& u, std::string* why = nullptr) const;
    bool upgradeUnit(Unit& u);
    int cargoCount(const Unit& ship) const;
    int cargoSpace(const Unit& ship) const;
    const Unit* transportAt(int c, int x, int y, int exclude = -1) const;  // own ship with room
    bool boardShip(Unit& u);     // in a harbour city: go aboard the docked ship
    bool leaveShip(Unit& u);     // in a harbour city: step ashore
    void aiUpgrades(int c);
    // experience and promotions (Promotions.cpp)
    static int unitLevel(const Unit& u);
    static int xpForLevel(int level);
    bool promotionAllowed(const Unit& u, int p) const;
    bool canPromote(const Unit& u) const;
    bool promote(Unit& u, int p);
    void gainXP(Unit& u, int amount, bool vsFeral);
    int promoStrengthPct(const Unit& u, bool attacking, int x, int y) const;
    double cityAttackMult(const Unit& u) const;
    void aiPromote(int c);
    bool aiFerry(Unit& u, int gx, int gy);  // AI: get a land unit to a goal across the water
    void aiTransportShip(Unit& u);          // AI: a ship with cargo space acting as a ferry
    bool aiFerryJob(const Unit& ship) const;
    int aiNeedsTransport(const City& port) const;  // unit type to build for waiting passengers, or -1
    int aiShipWant(int c, bool atWar) const;
    int aiBestShip(int c, bool wantRanged, bool riverOnly = false) const;
    std::vector<Pt> findPath(const Unit& u, int tx, int ty, bool ignoreUnits = false) const;
    bool stepUnit(Unit& u, int nx, int ny);
    void continueGoto(Unit& u);
    bool orderMoveOrAttack(Unit& u, int tx, int ty);
    bool canAttack(const Unit& u, int tx, int ty) const;
    bool isEnemyTarget(int c, int tx, int ty) const;
    CombatResult attack(Unit& u, int tx, int ty);
    CombatResult attackImpl(Unit& u, int tx, int ty);
    std::vector<CombatFx> combatFx;  // recent attacks, newest last (capped)
    uint64_t combatSeq = 0;
    int unitStrength(const Unit& u, bool attacking, bool rangedAtk, int x, int y) const;
    int combatDamage(double a, double d);
    int sightRange(const Unit& u) const;
    std::vector<int> buildOptions(const Unit& u) const;
    int excavateTier(const Unit& u) const;  // -1 none
    int excavateTierFor(int c, int x, int y) const;
    bool canDecon(const Unit& u) const;
    void startBuild(Unit& u, int imp);
    void startExcavate(Unit& u);
    void startDecon(Unit& u);
    int workTurns(const Unit& u, int base) const;
    bool unitNeedsOrders(const Unit& u) const;
    void excavateReward(int c, int x, int y, int tier);

    // ---- turn flow
    void beginTurn(int c);
    void endTurn();          // called when the player (or sim) ends the turn
    void processCiv(int c);
    void processCity(City& city);
    void processUnitsEndOfTurn(int c);
    void updateVisibility(int c);
    void updateAllVisibility();
    void decayFallout();
    void triggerNuclearWar();
    void humanNews();
    // City strikes: a city with standing walls may fire once a turn at an enemy within CITY_STRIKE_RANGE.
    // Humans choose the target; the AI picks one with aiCityStrike.
    bool canCityStrike(const City& city, std::string* why = nullptr) const;
    bool cityStrikeTarget(const City& city, int tx, int ty, std::string* why = nullptr) const;  // a valid target there?
    Unit* cityStrikeVictim(const City& city, int tx, int ty);  // which unit on that tile the shot would hit
    int cityStrikeDamage(const City& city, const Unit& target) const;
    bool cityHasStrikeTarget(const City& city) const;
    bool cityStrike(City& city, int tx, int ty);
    void aiCityStrike(City& city);
    void checkElimination();
    void checkVictory();
    void declareWar(int a, int b, bool honouringPact = false);
    void makePeace(int a, int b);
    bool proposePeace(int from, int to);   // returns accepted
    void meet(int a, int b);

    // ---- disasters (Disasters.cpp)
    void disasterTurn(int c);
    bool triggerDisaster(int c, int type);   // returns true if it happened
    int statDisasters = 0;
    int statDisasterKind[8] = {};

    // ---- ferals
    void feralTurn();
    int feralType(int c) const;  // the wildlife a people faces: as dangerous as its soldiers can handle (c < 0: the world's median)

    // ---- AI (AI.cpp)
    void aiTurn(int c);
    void aiCity(City& city);
    void aiUnit(Unit& u);
    void aiResearch(int c);
    void aiDiplomacy(int c);
    // invasions (WarPrep.cpp)
    bool aiPrepareWar(int c, int o);        // pick a city we can march on and start gathering; false if none is within reach
    bool aiInvasionRoute(int c, int o, int* city, int* rx, int* ry);
    // round the world (Voyage.cpp)
    int firstCircled = -1;                  // the people who did it first
    void noteLongitude(Unit& u, int nx);    // call before a unit steps to column nx
    std::vector<Pt> voyageRoute(const Unit& u) const;  // the shortest way for it to complete the circle
    bool aiVoyage(Unit& u);                 // true if the ship is on such a voyage and has moved
    void aiPrepTurn(int c);                 // keep gathering, declare war once the army stands ready, or call it off
    int aiPrepNeed(int c) const;
    bool aiMusterUnit(Unit& u);             // true if the unit has its part in the gathering
    void noteClash(int a, int b);
    int aiSiteScore(int c, int x, int y) const;
    const LevelDef& level() const { return g_levels[settings.difficulty < 0 || settings.difficulty > LEVEL_COUNT ? LEVEL_DEFAULT : settings.difficulty]; }
    int skillOf(int c) const { return c >= FIRST_PRIMATE_CIV ? civs[c].aiSkill : 1; }
    double aiTechValue(int c, int t) const;
    bool aiOnRebirthPath(int t) const;
    int aiChoosePolicy(int c);
    // Hard/Expert war planning (recomputed every turn, not saved)
    struct AIPlan { int target = -1; int rx = -1, ry = -1; bool assault = false; int army = 0, need = 0, siege = 0, siegeNeed = 0; };
    int aiBestSiege(int c) const;
    bool aiMoveNear(Unit& u, int tx, int ty, int minD, int maxD);  // to a free tile in that band around (tx, ty); false if already there  // the best unit this people can build for breaking walls (-1: none)
    std::vector<AIPlan> aiPlans;
    // Sieges of the AI's own cities, worked out at the start of its turn (not saved)
    struct SiegeInfo {
        int enemy = 0;     // enemy might within 3 tiles (archers and engines that reach the walls count extra)
        int own = 0;       // our might within 2 tiles, the city's own included
        int shooters = 0;  // enemy siege engines and archers in reach of the walls
    };
    std::vector<SiegeInfo> aiSiege;
    void aiAssessSieges(int c);
    const SiegeInfo* aiSiegeOf(const City& city) const {  // null unless enemies are at the gates
        return city.id < (int)aiSiege.size() && aiSiege[city.id].enemy > 0 ? &aiSiege[city.id] : nullptr;
    }
    int aiThreatBonus(int c, const Unit& e) const;  // how much killing e would relieve our cities
    bool aiRelieveSiege(Unit& u);
    int aiBestSpotter(int c) const;
    void aiSpotter(Unit& u);
    void aiWorker(Unit& u);
    void autoUnits(int c);  // the player's automated Gatherers and explorers take their turn
    void aiPlanWar(int c);
    bool aiArmyUnit(Unit& u);   // Hard/Expert: act as part of the army; true if the unit acted

    // ---- messages
    void notify(int c, const std::string& text, int x = -1, int y = -1);
    void popup(int c, int kind, const std::string& title, const std::string& body, int x = -1, int y = -1);

    // ---- save/load (Save.cpp)
    bool save(const std::string& path) const;
    bool load(const std::string& path);
    std::string saveSummary() const;
    static bool peekSave(const std::string& path, int& version, std::string& summary);  // the summary line at the front of a save
    static int saveVersion();
    static bool canLoadVersion(int v);
    void fixupAfterLoad(int version);
};

const char* orderName(int o);
