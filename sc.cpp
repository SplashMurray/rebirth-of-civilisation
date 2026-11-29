#include "src/core/Game.h"
#include <cstdio>
#include <cstdlib>
#include <algorithm>
int main(int argc,char**argv){ initData();
 Game g; if(!g.load(argv[1])) { puts("load fail"); return 1; } int k=atoi(argv[2]);
 g.settings.allAI = true; for (auto& c : g.civs) c.player = false;
 struct C{int a; int city; int d;}; std::vector<C> cand;
 for (auto& b : g.cities) { if(!b.alive||!g.isMajor(b.owner)||g.wallMax(b)==0) continue;
   for (auto& a : g.cities) if (a.alive && g.isMajor(a.owner) && a.owner!=b.owner) { int d=g.dist(a.x,a.y,b.x,b.y); if(d>=4&&d<=9){ cand.push_back({a.owner,b.id,d}); break; } } }
 if ((int)cand.size()<=k) { puts("none"); return 0; }
 std::sort(cand.begin(),cand.end(),[](const C&x,const C&y){return x.city*100+x.a<y.city*100+y.a;});
 C pick = cand[(k*7919) % cand.size()];
 City& T = g.cities[pick.city]; int A = pick.a, B = T.owner;
 if (!g.civs[A].war[B]) g.declareWar(A, B);
 g.popups.clear();
 int mel=-1, rng=-1; for (int t : g.availableUnits(A)) { const UnitDef& d=g_units[t]; if(!d.landMilitary()||d.cls==UnitClass::Recon||d.cls==UnitClass::Siege) continue;
   if(d.ranged()){ if(rng<0||d.rstr>g_units[rng].rstr) rng=t;} else if(mel<0||d.str>g_units[mel].str) mel=t; }
 int sg = g.aiBestSiege(A);
 std::vector<int> army; for(int i=0;i<3;i++) army.push_back(mel); for(int i=0;i<2;i++) army.push_back(sg>=0?sg:rng); for(int i=0;i<2;i++) army.push_back(rng);
 std::vector<int> mine; size_t ai=0;
 for (int r=3; r<=5 && ai<army.size(); r++) for (auto& p : g.ring(T.x,T.y,r)) { if (ai>=army.size()) break; if(g.dist(p.x,p.y,T.x,T.y)!=r) continue;
   if (g.isWater(p.x,p.y)||g.at(p.x,p.y).mountain||g.cityAt(p.x,p.y)) continue; bool occ=false; for(auto&u:g.units) if(u.alive&&u.x==p.x&&u.y==p.y) occ=true; if(occ) continue;
   if (army[ai]<0){ai++;continue;} mine.push_back(g.spawnUnit(A, army[ai], p.x, p.y)); ai++; }
 int defBefore=0; for(auto&u:g.units) if(u.alive&&u.owner==B&&g_units[u.type].landMilitary()&&g.dist(u.x,u.y,T.x,T.y)<=4) defBefore++;
 std::vector<int> defIds; for(auto&u:g.units) if(u.alive&&u.owner==B&&g_units[u.type].landMilitary()&&g.dist(u.x,u.y,T.x,T.y)<=6) defIds.push_back(u.id);
 int capT=-1, t0=g.turn;
 for (int i=0;i<25 && !g.gameOver;i++){ g.endTurn(); g.popups.clear(); if (T.owner!=B && capT<0) { capT=g.turn-t0; break; } }
 int lost=0; for(int id:mine) if(!g.units[id].alive || g.units[id].owner!=A) lost++;
 int dlost=0; for(int id:defIds) if(!g.units[id].alive) dlost++;
 printf("%s k%d A%d B%d city %s cap %d atkLost %d/%zu defLost %d/%zu walls %d/%d\n", argv[1], k, A, B, T.name.c_str(), capT, lost, mine.size(), dlost, defIds.size(), T.walls, g.wallMax(T));
}
