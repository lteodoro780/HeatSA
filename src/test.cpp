#include <array>
#include "logic.h"
#include "device.h"
#include "texts.h"
#include <fstream>
#include <sstream>
#include <string>
#include <algorithm>
#include <cstdio>
#include <cstdlib>
#define OK(x) do{ if(!(x)){printf("FALHOU linha %d: %s\n",__LINE__,#x);exit(1);} n++; }while(0)
int n=0; Heat h; Input in;
Output S(int ms=250){ in.ms+=ms; return h.Step(in);}
void fresh(){ h.Reset(); in=Input(); in.copDist=-1; in.sig[0]=11; in.sig[1]=21; in.ms=100000; in.playing=true; in.carRef=-1; S(); }
int until(int max){ for(int i=1;i<=max;i++){ Output o=S(); if(o.giveStars) return i*100+o.giveStars;} return 0;}
void wait10(){ for(int i=0;i<41;i++)S(); }
Output chase(float d,int stars=3){ in.stars=stars; in.copDist=d; S(); in.copDist=-1; in.stars=0; Output o=S(); wait10(); return o; } // termina dentro da zona
int zones(){int k=0; for(auto&a:h.z)k+=a.on; return k;}
int main(){
 // zona
 fresh(); in.stars=3; in.x=100; S(); in.x=900; S(); in.stars=0; Output o=S(); OK(o.ev==EV_ZONE&&o.end==END_ESCAPED);
 OK(h.z[0].x==100&&h.z[0].half==400&&h.Alpha(h.z[0])==170); OK(h.ZoneAt(499,0)&&!h.ZoneAt(501,0));
 fresh(); chase(-1,2); in.clockMin=300; S(); OK(zones()==1); in.clockMin=370; S(); OK(zones()==0);
 fresh(); for(int i=0;i<7;i++){ in.x=i*2000; in.stars=1; S(); in.stars=0; S(); in.clockMin++; } OK(zones()==5&&h.ZoneAt(12000,0)&&!h.ZoneAt(0,0));
 fresh(); chase(-1,5); chase(-1,1); OK(zones()==1&&h.z[0].stars==5&&h.z[0].half==600);
 fresh(); in.stars=2; in.blocked=in.mission=true; S(); in.stars=0; OK(S().end==END_MISSION); OK(zones()==0);
 fresh(); in.stars=2; S(); in.blocked=true; S(); in.stars=0; S(); OK(zones()==1);            // Pay n Spray
 fresh(); in.stars=2; S(); in.stars=0; S(); in.ms=5000; h.Step(in); OK(zones()==0);          // save carregado
 // preso
 fresh(); in.stars=2; in.copDist=5; in.carRef=4; S(); in.playing=false; S(); in.stars=0; in.playing=true; OK(S().end==END_CAUGHT); OK(zones()==0&&!h.c[0].on&&!h.k[0].on&&!h.k[1].on);
 // durante a perseguicao os icones valem em qualquer lugar
 fresh(); in.stars=2; in.copDist=10; S(); in.x=5000; S(); OK(h.known[CLOTHES]&&h.known[FACE]);
 // depois da fuga: dentro da zona aparecem, fora somem, e voltam ao entrar de novo
 fresh(); chase(20,2); OK(h.known[CLOTHES]&&!h.known[FACE]);
 in.x=5000; S(); OK(!h.known[CLOTHES]&&h.k[CLOTHES].on&&!h.cleaned[CLOTHES]); in.copDist=5; OK(until(400)==0);
 in.x=0; S(); OK(h.known[CLOTHES]&&h.seen[CLOTHES]); int u=until(40); OK(u%100==1&&u/100>=9&&u/100<=12); // roupa + zona = 3 s
 // trocou a roupa fora da zona: entra limpo
 fresh(); chase(20); in.x=5000; S(); in.sig[CLOTHES]=12; OK(S().ev==EV_LOOK_CLEAN); OK(!h.cleaned[CLOTHES]); in.x=0; in.copDist=5; S(); OK(!h.known[CLOTHES]); OK(until(400)==0);
 // trocou dentro: icone pisca branco
 fresh(); chase(10); in.sig[CLOTHES]=12; S(); OK(h.cleaned[CLOTHES]==1&&h.known[FACE]); in.sig[FACE]=0; S(); OK(h.cleaned[FACE]==1); in.copDist=5; OK(until(400)==0);
 // carro
 fresh(); in.carRef=5; in.carModel=400; in.c1=1; in.copDist=20; in.stars=2; OK(S().ev==EV_CAR_MARKED); OK(S().ev==EV_NONE); OK(h.known[SEEN_CAR]&&!h.known[CLOTHES]);
 in.copDist=-1; in.stars=0; S(); wait10(); OK(h.known[SEEN_CAR]);
 in.carRef=-1; S(); OK(!h.known[SEEN_CAR]&&!h.cleaned[SEEN_CAR]); in.carRef=6; S(); OK(!h.known[SEEN_CAR]); in.copDist=20; OK(until(400)==0); // outro carro
 in.copDist=-1; in.carRef=5; S(); OK(h.known[SEEN_CAR]); in.x=5000; in.copDist=20; S(); OK(!h.known[SEEN_CAR]); OK(until(400)==0);
 in.x=0; u=until(40); OK(u%100==1&&u/100>=7&&u/100<=9);
 fresh(); in.carRef=5; chase(20,2); in.c1=9; OK(S().ev==EV_CAR_CLEAN); OK(h.cleaned[SEEN_CAR]==1); in.copDist=20; OK(until(400)==0);
 // tolerancia de 10 s, mascara, arma, loja, duracao
 fresh(); in.stars=3; in.copDist=5; S(); in.stars=0; S(); OK(until(39)==0); OK(until(40)>0);
 fresh(); in.sig[FACE]=0; chase(5); OK(!h.known[FACE]); in.sig[FACE]=21; S(); OK(!h.known[FACE]);
 fresh(); in.sig[WEAPON]=30; chase(20); OK(h.known[WEAPON]); in.sig[WEAPON]=0; S(); OK(!h.known[WEAPON]);
 fresh(); chase(20); in.blocked=true; in.sig[CLOTHES]=99; S(); OK(h.k[CLOTHES].on); in.sig[CLOTHES]=11; in.blocked=false; S(); OK(h.known[CLOTHES]);
 fresh(); chase(20,5); for(int i=0;i<4;i++){in.clockMin=(in.clockMin+600)%1440;S();} OK(h.known[CLOTHES]); // 40 h depois, zona de 48 h
 // fora da zona, por estrelas
 fresh(); chase(20,3); in.x=5000; in.copDist=20; OK(until(400)==0); in.copDist=10; u=until(80); OK(u%100==2&&u/100>=46&&u/100<=50); // roupa 6 s / 50%
 OK(!h.known[CLOTHES]); in.stars=2; S(); OK(h.known[CLOTHES]); // com estrelas de novo, os icones voltam
 fresh(); chase(20,3); in.x=5000; in.copDist=10; for(int i=0;i<8;i++)S(); OK(!h.known[CLOTHES]&&h.suspicion>0);   // sem icone, mas a barra enche
 fresh(); chase(20,5); in.x=5000; in.copDist=30; u=until(40); OK(u%100==4&&u/100>=23&&u/100<=25);
 fresh(); chase(20,5); in.x=5000; in.sig[CLOTHES]=12; in.copDist=5; OK(until(400)==0);            // trocou: livre mesmo com 5
 fresh(); in.carRef=5; chase(20,3); in.x=5000; in.copDist=20; OK(until(400)==0); in.copDist=10; u=until(60); OK(u/100>=23&&u/100<=25);
 fresh(); in.stars=1; in.copDist=20; S(); in.copDist=-1; in.stars=5; S(); in.stars=0; S(); OK(h.k[CLOTHES].stars==5); // vale o maximo da fuga
 fresh(); chase(20,5); in.sig[CLOTHES]=12; chase(20,1); OK(h.k[CLOTHES].stars==1);
 // --- salvar e carregar
 Snapshot sn; auto reload=[&](int clock){ h.Store(sn,in.ms,in.clockMin); OK(sn.Valid(in.ms,in.clockMin)); OK(!sn.Valid(in.ms+60000,in.clockMin)&&!sn.Valid(in.ms,in.clockMin+1)); h.Reset(); h.Restore(sn); in.clockMin=clock; in.carRef=-1; };
 fresh(); in.clockMin=100; S(); chase(20,2); reload(460); for(int i=0;i<20;i++)S(); OK(zones()==1&&h.z[0].left==360&&h.known[CLOTHES]); // 6 h do save nao contam
 in.clockMin=470; S(); OK(h.z[0].left==350); in.copDist=10; OK(until(80)>0);
 fresh(); chase(20,2); { int c=in.clockMin; h.IgnoreSaveClock(in.ms); in.clockMin=c+360; S(); OK(zones()==1&&h.z[0].left==360); for(int i=0;i<30;i++)S(); in.clockMin+=300; S(); OK(h.z[0].left==60); } // continuar jogando
 fresh(); chase(20,2); reload(0); in.sig[CLOTHES]=0; S(); S(); in.sig[CLOTHES]=11; for(int i=0;i<20;i++)S(); OK(h.known[CLOTHES]); // roupa ainda carregando
 fresh(); chase(20,2); reload(0); in.sig[CLOTHES]=12; for(int i=0;i<20;i++)S(); OK(!h.k[CLOTHES].on);
 fresh(); in.stars=4; in.copDist=20; S(); reload(0); in.stars=0; in.copDist=-1; S(); OK(zones()==1&&h.k[CLOTHES].on&&h.k[CLOTHES].stars==4); // salvou fugindo
 fresh(); chase(20,2); h.Store(sn,in.ms,0); ((uint8_t*)&sn)[40]^=1; OK(!sn.Valid(in.ms,0));                                          // arquivo estragado
 // carro na garagem: volta com outra referencia, no mesmo lugar
 fresh(); in.carRef=5; in.carModel=400; in.c1=1; chase(20,2); in.x=50; S(); reload(0); in.x=0; for(int i=0;i<20;i++)S();
 in.x=54; in.carRef=9; S(); OK(h.known[SEEN_CAR]&&h.c[0].ref==9);
 fresh(); in.carRef=5; in.carModel=400; in.c1=1; chase(20,2); reload(0); in.x=80; in.carRef=9; S(); OK(!h.known[SEEN_CAR]);  // igual, mas em outro lugar
 in.x=0; in.c1=2; in.carRef=10; S(); OK(!h.known[SEEN_CAR]); in.c1=1; in.carRef=11; S(); OK(h.known[SEEN_CAR]);
 fresh(); in.carRef=5; chase(20,2); in.carRef=6; S(); OK(!h.known[SEEN_CAR]); // o marcado ainda existe: outro igual nao herda
 // --- missoes
 auto mission=[&](bool m){ in.mission=in.blocked=m; };
 fresh(); mission(true); in.stars=4; in.copDist=-1; S(); mission(false); in.copDist=5; in.carRef=5; for(int i=0;i<8;i++)S(); OK(!h.k[CLOTHES].on&&!h.k[FACE].on&&!h.c[0].on); // sobra de estrelas
 in.stars=2; S(); OK(!h.k[CLOTHES].on); in.stars=0; OK(S().end==END_MISSION); OK(zones()==0); OK(until(200)==0);
 fresh(); mission(true); in.stars=2; S(); mission(false); S(); in.stars=3; in.copDist=5; in.x=700; S(); OK(h.k[CLOTHES].on); in.stars=0; OK(S().ev==EV_ZONE); OK(h.z[0].x==700&&h.z[0].stars==3); // crime novo depois
 fresh(); chase(20,2); mission(true); { float l=h.z[0].left; in.clockMin=(in.clockMin+600)%1440; S(); in.stars=3; S(); in.playing=false; S(); OK(h.z[0].left==l); mission(false); S(); in.stars=0; OK(S().end==END_MISSION); in.playing=true; S(); OK(zones()==1&&h.z[0].left==l&&h.known[CLOTHES]); } // morreu na missao: nada muda
 fresh(); in.stars=3; in.copDist=20; in.x=100; S(); mission(true); in.stars=0; in.x=900; OK(S().end==END_ESCAPED); OK(zones()==1&&h.z[0].x==100&&h.k[CLOTHES].on); // fuga antes da missao
 fresh(); in.stars=3; in.x=100; S(); mission(true); S(); in.stars=5; in.x=900; S(); mission(false); in.stars=0; OK(S().end==END_MISSION); OK(zones()==1&&h.z[0].stars==3&&h.z[0].x==100);
 fresh(); mission(true); in.stars=2; S(); in.stars=0; OK(S().end==END_MISSION); mission(false); in.stars=1; in.copDist=20; S(); OK(h.k[CLOTHES].on); // proxima fuga normal

 // --- cumplice
 fresh(); in.partner=1; in.copDist=20; in.stars=2; S(); OK(h.mate.on&&h.known[PARTNER]&&h.seen[PARTNER]); in.stars=0; in.copDist=-1; S(); wait10();
 OK(h.known[PARTNER]&&h.known[CLOTHES]); in.partner=0; S(); OK(!h.known[PARTNER]&&h.mate.on&&!h.cleaned[PARTNER]);
 in.copDist=20; int sozinho=until(80)/100; fresh(); in.partner=1; chase(20,2); in.copDist=20; int juntos=until(80)/100; OK(juntos>0&&juntos<sozinho); // juntos e mais rapido
 fresh(); in.partner=1; chase(20,2); in.sig[CLOTHES]=12; S(); OK(h.mate.on&&!h.known[PARTNER]); in.copDist=5; OK(until(400)==0);  // trocou a roupa: a Denise sozinha nao entrega
 fresh(); in.partner=1; in.stars=2; S(); OK(!h.mate.on); in.copDist=20; in.partner=0; S(); OK(!h.mate.on);                  // ninguem viu os dois
 fresh(); in.partner=1; in.sig[CLOTHES]=0; in.copDist=20; in.stars=1; OK(S().ev==EV_PARTNER); OK(S().ev==EV_NONE);
 fresh(); in.partner=1; in.stars=2; in.copDist=20; S(); in.playing=false; S(); in.stars=0; in.playing=true; S(); OK(!h.mate.on);  // preso
 fresh(); mission(true); in.partner=1; in.copDist=20; in.stars=3; S(); OK(!h.mate.on); mission(false); S(); OK(!h.mate.on);
 fresh(); in.partner=1; chase(20,1); for(int i=0;i<3;i++){in.clockMin=(in.clockMin+600)%1440;S();} OK(!h.mate.on);                // passou de 24 h
 // --- vinculo
 Bond b; BondInput bi; auto B=[&](int ms=250){ bi.ms+=ms; return b.Step(bi); };
 auto day=[&](int d){ BondEvent r=BOND_NONE; for(int i=0;i<d*24;i++){ bi.clockMin=(bi.clockMin+60)%1440; BondEvent e=B(); if(e) r=e; } return r; };
 auto bf=[&]{ b.Reset(); bi=BondInput(); bi.ms=100000; bi.girlfriend=true; bi.dates=7; return b.Step(bi); };
 OK(bf()==BOND_MET&&b.s.value==20); OK(B()==BOND_NONE);
 b.Reset(); bi=BondInput(); bi.ms=1000; OK(b.Step(bi)==BOND_NONE&&!b.s.known); bi.girlfriend=true; OK(B()==BOND_MET);
 bf(); bi.together=true; for(int i=0;i<240;i++)B(); OK(b.s.value>22.9f&&b.s.value<23.1f); bi.together=false; OK(B()==BOND_NONE); { int c=0; for(int i=0;i<40;i++) c+=B()==BOND_LEFT; OK(c==1); }
 bf(); bi.dates++; B(); OK(b.s.value==20);                                                    // encontro com outra namorada
 bf(); bi.together=true; for(int i=0;i<40;i++)B(); { float a=b.s.value; bi.dates++; B(); OK(b.s.value>a+9.9f&&b.s.value<a+10.1f); } // terminou bem, ainda juntos
 bf(); bi.together=true; for(int i=0;i<40;i++)B(); bi.together=false; for(int i=0;i<40;i++)B(); { float a=b.s.value; bi.dates++; OK(B()==BOND_LEFT&&b.s.value==a+10); bi.dates+=5; B(); OK(b.s.value==a+10); }
 bf(); OK(day(1)==BOND_NONE); OK(day(1)==BOND_WARN&&b.s.value==20); OK(day(1)==BOND_DROP&&b.s.value==15); OK(day(1)==BOND_DROP&&b.s.value==10); day(9); OK(b.s.value==0); OK(day(3)==BOND_NONE);
 bf(); day(2); bi.together=true; for(int i=0;i<30;i++)B(); bi.together=false; OK(b.s.absent==0&&!b.s.warned); for(int i=0;i<30;i++)B(); OK(day(1)==BOND_NONE); OK(day(1)==BOND_WARN);
 bf(); day(1); bi.together=true; for(int i=0;i<4;i++)B(); bi.together=false; B(); OK(b.s.absent>=1440);                          // so passar perto
 bf(); day(1); bi.paused=true; day(5); OK(b.s.absent==1440&&b.s.value==20); bi.together=true; for(int i=0;i<99;i++)B(); OK(b.s.value==20); // missao pausa
 bf(); { float a=b.s.absent; b.IgnoreSaveClock(bi.ms); bi.clockMin+=360; B(); OK(b.s.absent==a); }
 bf(); bi.girlfriend=false; B(); OK(!b.s.known); bi.girlfriend=true; OK(B()==BOND_MET);
 // --- arquivo com os dois blocos
 fresh(); in.partner=1; chase(20,2); bf(); day(2); { SaveFile f; h.Store(f.heat,in.ms,in.clockMin); f.extra.Fill(h,b,in.ms,in.clockMin); OK(f.extra.Valid(f.heat)&&f.extra.mate.on);
  Bond r; r.Restore(f.extra.bond,bi.ms); BondInput x=bi; x.ms+=250; OK(r.Step(x)==BOND_NONE&&r.s.value==20&&r.s.absent==b.s.absent&&r.s.warned); f.extra.bond.value=99; OK(!f.extra.Valid(f.heat));
  memset((void*)&f.extra,0,sizeof f.extra); OK(!f.extra.Valid(f.heat)&&f.heat.Valid(in.ms,in.clockMin)); }
 // --- partes desligadas
 auto off=[&](int z,int c,int l,int p){ h.cfg.useZone=z; h.cfg.useCar=c; h.cfg.useLook=l; h.cfg.usePartner=p; };
 off(0,1,1,1); fresh(); OK(chase(20,3).ev!=EV_ZONE); OK(zones()==0&&h.k[CLOTHES].on); in.copDist=20; OK(until(400)==0); in.copDist=10; OK(until(80)>0);
 off(1,0,1,1); fresh(); in.carRef=5; chase(20,3); OK(!h.c[0].on&&zones()==1&&h.k[CLOTHES].on==false); in.carRef=-1; chase(20,3); OK(h.k[CLOTHES].on);
 off(1,1,0,1); fresh(); in.partner=1; chase(20,3); OK(!h.k[CLOTHES].on&&!h.k[FACE].on&&!h.known[PARTNER]); in.copDist=5; OK(until(400)==0);
 off(1,1,1,0); fresh(); in.partner=1; chase(20,3); OK(!h.mate.on&&h.k[CLOTHES].on);
 off(1,1,1,1); fresh(); in.carRef=5; chase(20,3); in.carRef=-1; in.copDist=20; in.stars=3; S(); { Snapshot q; h.Store(q,in.ms,in.clockMin); off(0,0,0,0); h.Restore(q); } OK(zones()==0&&!h.c[0].on&&!h.k[CLOTHES].on); off(1,1,1,1);
 // --- chamar a Denise
 Call cl; CallInput ci; auto K=[&](int ms=250){ ci.ms+=ms; CallOut o=cl.Step(ci); ci.key=false; return o; };
 auto cf=[&]{ cl.Reset(); ci=CallInput(); ci.ms=100000; ci.girlfriend=ci.playing=ci.outside=true; ci.bond=55; K(); };
 auto press=[&]{ ci.key=true; return K(); };
 auto with=[&]{ cf(); OK(press().act==ACT_PHONE); CallOut o{}; for(int i=0;i<17&&!o.act;i++)o=K(); OK(o.act==ACT_HANGUP&&o.msg==MSG_COMING); int j=0; ci.ready=true; for(;j<60;j++) if(K().act==ACT_SPAWN) break; OK(j>=30&&j<34); cl.SpawnResult(true,ci.ms); ci.exists=true; ci.dist=30; };
 with(); OK(cl.st==Call::WITH); { int joins=0; for(int i=0;i<40;i++) joins+=K().act==ACT_JOIN; OK(joins>=8&&joins<=10); } ci.dist=5; OK(K().msg==MSG_WITH); OK(K().msg==MSG_NONE);
 { CallOut o=press(); OK(o.act==ACT_LEAVE&&o.msg==MSG_BYE&&cl.st==Call::OFF); } OK(press().act==ACT_NONE); ci.exists=false; ci.ms+=6000; OK(press().act==ACT_PHONE);
 cf(); ci.bond=10; OK(press().msg==MSG_LOW); ci.girlfriend=false; OK(press().msg==MSG_NOT_YET); ci.mission=true; OK(press().msg==MSG_NOT_NOW); ci.mission=false; ci.outside=false; OK(press().msg==MSG_NOT_NOW);
 cf(); ci.near_=true; OK(press().msg==MSG_BUSY&&cl.st==Call::OFF);
 cf(); press(); ci.mission=true; OK(K().act==ACT_HANGUP&&cl.st==Call::OFF);
 cf(); press(); { CallOut o{}; for(int i=0;i<200&&o.msg!=MSG_NO_PLACE;i++){ o=K(); OK(o.act!=ACT_SPAWN); } OK(o.act==ACT_FORGET); }                      // modelo nunca carregou
 with(); ci.dead=true; { CallOut o=K(); OK(o.act==ACT_FORGET&&o.msg==MSG_HURT); } ci.exists=ci.dead=false; ci.ms+=6000; OK(press().msg==MSG_RESTING); for(int i=0;i<25;i++){ci.clockMin=(ci.clockMin+60)%1440;K();} OK(press().act==ACT_PHONE);
 with(); ci.mission=true; for(int i=0;i<12;i++) OK(K().act!=ACT_LEAVE); ci.mission=false; K(); OK(cl.st==Call::WITH);                                      // tela de salvar
 ci.mission=true; { CallOut o{}; for(int i=0;i<20&&!o.msg;i++)o=K(); OK(o.act==ACT_LEAVE&&o.msg==MSG_MISSION); }
 with(); ci.date=true; OK(K().act==ACT_DELETE&&cl.st==Call::OFF);
 with(); ci.playing=false; OK(K().act==ACT_LEAVE);
 with(); ci.dist=200; for(int i=0;i<70;i++)K(); ci.dist=50; K(); ci.dist=200; for(int i=0;i<70;i++)K(); OK(cl.st==Call::WITH); { CallOut o{}; for(int i=0;i<20&&!o.msg;i++)o=K(); OK(o.act==ACT_LEAVE&&o.msg==MSG_LOST); }
 with(); ci.outside=false; ci.dist=1500; for(int i=0;i<400;i++)K(); OK(cl.st==Call::WITH); ci.outside=true; ci.dist=20; K(); OK(cl.st==Call::WITH);       // CJ entrou em casa
 with(); ci.exists=false; OK(K().act==ACT_FORGET);
 fresh(); in.partner=1; in.carRef=5; in.copDist=20; in.stars=1; { Output q=S(); OK(q.ev==EV_CAR_MARKED&&q.sawPartner); } OK(!S().sawPartner);
 // --- atalho do controle
 OK(ParsePad("R3+ESQUERDA")==0x84); OK(ParsePad(" lb + cima ")==0x101); OK(ParsePad("LT+a")==(PAD_LT|0x1000)); OK(ParsePad("NAO")==0); OK(ParsePad("")==0);
 OK(ParsePad("R4")==-1); OK(ParsePad("R")==-1); OK(ParsePad("R3+")==0x80); OK(ParsePad("ESQUERDA_LONGA_DEMAIS")==-1);
 // --- trocar para a Denise
 Swap w; SwapInput si; auto W=[&](int ms=250){ si.ms+=ms; SwapOut o=w.Step(si); si.key=false; return o; };
 auto wf=[&]{ w.Reset(); si=SwapInput(); si.ms=100000; si.playing=si.outside=si.with=si.ok=si.exists=si.otherOk=si.ready=true; si.bond=55; si.dist=5; W(); };
 auto hit=[&]{ si.key=true; return W(); };
 auto den=[&]{ wf(); OK(hit().act==SW_FADE); OK(W().act==SW_NONE); { SwapOut o=W(); OK(o.act==SW_DENISE&&o.msg==SM_IS_DENISE&&w.Active()); } };
 wf(); si.bond=49; OK(hit().msg==SM_LOW); si.bond=50; si.vehicle=true; OK(hit().msg==SM_VEHICLE); si.vehicle=false; si.ok=false; OK(hit().msg==SM_FOOT); si.ok=true; si.otherOk=false; OK(hit().msg==SM_FOOT);
 si.otherOk=true; si.dist=151; OK(hit().msg==SM_FAR); si.with=false; OK(hit().msg==SM_CALL_FIRST); si.mission=true; OK(hit().msg==SM_NOT_NOW); si.mission=false; si.date=true; OK(hit().msg==SM_NOT_NOW); si.date=false; si.outside=false; OK(hit().msg==SM_NOT_NOW); OK(w.st==Swap::CJ);
 wf(); hit(); si.mission=true; OK(W().act==SW_CANCEL&&w.st==Swap::CJ);
 wf(); hit(); si.ready=false; { SwapOut o{}; for(int j=0;j<40&&!o.act;j++)o=W(); OK(o.act==SW_CANCEL&&w.st==Swap::CJ); }
 wf(); si.quick=true; OK(hit().act==SW_NONE); OK(W().act==SW_DENISE); OK(hit().act==SW_NONE&&w.st==Swap::BACK); OK(W().act==SW_CJ);   // no carro ou com estrelas: sem escurecer
 den(); { int joins=0; for(int j=0;j<40;j++) joins+=W().act==SW_JOIN; OK(joins>=8&&joins<=10); } OK(hit().act==SW_FADE); W(); OK(W().act==SW_CJ&&w.st==Swap::CJ);
 den(); si.dist=300; OK(hit().act==SW_FADE); W(); OK(W().act==SW_CJ);
 den(); si.otherOk=false; hit(); W(); { SwapOut o{}; int j=0; for(;j<20&&!o.act;j++)o=W(); OK(o.act==SW_CJ&&j<14); }
 den(); si.vehicle=true; OK(hit().msg==SM_VEHICLE&&w.Active()); si.vehicle=false; si.ok=false; OK(hit().msg==SM_FOOT&&w.Active());
 den(); si.mission=true; OK(W().act==SW_HERE_ALONE&&w.st==Swap::CJ);
 den(); si.savePoint=true; { SwapOut o=W(); OK(o.act==SW_HERE_ALONE&&o.msg==SM_SAVE); }
 den(); si.date=true; OK(W().act==SW_HERE_ALONE);
 den(); si.playing=false; si.exists=false; for(int j=0;j<50;j++) OK(W().act==SW_NONE); si.playing=true; { SwapOut o=W(); OK(o.act==SW_HERE_ALONE&&o.msg==SM_DIED); }
 den(); si.dead=true; { SwapOut o=W(); OK(o.act==SW_HERE&&o.msg==SM_CJ_DOWN); }
 den(); si.exists=false; OK(W().act==SW_HERE);
 den(); si.low=true; { SwapOut o=W(); OK(o.act==SW_FADE&&o.msg==SM_CJ_LOW); } W(); OK(W().act==SW_CJ);
 den(); hit(); si.playing=false; OK(W().act==SW_CANCEL&&w.st==Swap::DENISE); si.playing=true; OK(W().act==SW_HERE_ALONE);
 den(); hit(); si.mission=true; OK(W().act==SW_HERE_ALONE);
 { unsigned r=7; auto R=[&](int m){ r=r*1103515245u+12345u; return (int)((r>>16)%m); }; wf(); for(int j=0;j<200000;j++){ si.key=R(4)==0; si.playing=R(20)!=0; si.mission=R(25)==0; si.date=R(40)==0; si.outside=R(6)!=0; si.savePoint=R(40)==0; si.quick=R(3)==0; si.vehicle=R(9)==0; si.ok=R(4)!=0; si.otherOk=R(4)!=0; si.exists=R(30)!=0; si.dead=R(40)==0; si.low=R(20)==0; si.dist=R(100); bool a=w.Active(); SwapOut o=w.Step(si); si.ms+=250;
   bool in_=o.act==SW_DENISE, out=o.act==SW_CJ||o.act==SW_HERE||o.act==SW_HERE_ALONE; if((!a&&w.Active())!=in_||(a&&!w.Active())!=out||(w.Active()&&si.mission&&si.playing)) { OK(false); break; } } OK(true); }
 // --- parceiro ao volante
 Pilot pl; PilotInput pi; auto P=[&](int ms=250){ pi.ms+=ms; return pl.Step(pi); }; auto pf=[&]{ pl.Reset(); pi=PilotInput(); pi.ms=5000; pi.driving=true; pi.speed=12; };
 pf(); OK(P()==PI_WANDER); for(int j=0;j<100;j++) OK(P()==PI_NONE);
 pi.mark=true; pi.mx=500; OK(P()==PI_GOTO); OK(P()==PI_NONE); pi.stars=1; OK(P()==PI_FLEE); OK(P()==PI_NONE); pi.stars=0; OK(P()==PI_GOTO); // as estrelas somem: volta para o ponto
 pi.mx=900; OK(P()==PI_GOTO); pi.x=890; OK(P()==PI_STOP); pi.speed=0; for(int j=0;j<100;j++) OK(P()==PI_NONE); pi.x=875; OK(P()==PI_NONE); // passou um pouco: continua parado
 pi.mark=false; OK(P()==PI_NONE); pi.mark=true; pi.mx=100; OK(P()==PI_GOTO); pi.x=150; pi.speed=9; OK(P()==PI_NONE); pi.mark=false; OK(P()==PI_STOP);    // o jogo apagou o ponto na chegada
 pi.stars=2; OK(P()==PI_FLEE); pi.stars=0; OK(P()==PI_WANDER);
 pf(); pi.mark=true; pi.mx=500; P(); pi.mark=false; OK(P()==PI_WANDER);                                                              // ponto apagado longe
 pf(); pi.stars=1; P(); pi.speed=0; { int j=0; for(;j<40&&P()!=PI_REVERSE;j++); OK(j>=6&&j<=8&&pl.backs==0); for(j=0;j<20&&P()!=PI_FLEE;j++); OK(j>=4&&j<=6);      // preso: da re e foge de novo
   for(int b=1;b<4;b++) { for(j=0;j<40&&P()!=PI_REVERSE;j++); OK(j<=8&&pl.backs==b); for(j=0;j<20&&P()!=PI_FLEE;j++); OK(j>=7&&j<=9); }                        // preso de novo: muda de lado
   pi.speed=15; for(j=0;j<60;j++) OK(P()==PI_NONE); pi.speed=0; for(j=0;j<40&&P()!=PI_REVERSE;j++); OK(pl.backs==0); for(j=0;j<20&&P()!=PI_FLEE;j++); }       // andou bastante: comeca do zero
 OK(FleePush(10,9,1)>1&&FleePush(10,12,1)==1&&FleePush(1,0,1)==1&&FleePush(30,29,1)==1&&FleePush(10,9,-1)==1&&FleePush(10,9,.5f)==1);
 { Fetch t; t.Reset(); uint32_t q=9000; auto T=[&](bool can,float dd){ q+=250; return t.Step(q,can,dd); }; OK(T(true,30)==Fetch::NONE); OK(T(true,87)==Fetch::GO&&t.on); int j=0; for(;j<40&&T(true,60)!=Fetch::GO;j++); OK(j>=18&&j<=20);
   OK(T(true,30)==Fetch::NONE&&t.on); OK(T(true,12)==Fetch::NEAR_&&!t.on); OK(T(true,12)==Fetch::NONE); T(true,87); OK(T(false,87)==Fetch::NEAR_&&!t.on); OK(T(false,87)==Fetch::NONE); }
 pi.driving=false; OK(P()==PI_RELEASE); OK(P()==PI_NONE); pi.driving=true; OK(P()==PI_FLEE);

 // carro em chamas
 { Fire f; f.Reset(); FireInput q={}; auto F=[&]{ q.ms+=250; return f.Step(q); }; q.ms=9000; OK(F()==FI_NONE); q.playerIn=q.mateIn=true; OK(F()==FI_NONE);
   q.burning=true; for(int k=0;k<20;k++) OK(F()==FI_NONE&&!f.Active()&&!f.HoldFuse(q.ms));           // jogador ao volante: nada muda
   q.burning=q.aiDrove=true; q.speed=30; OK(F()==FI_BRAKE); int j=0; for(;j<50;j++) { OK(f.HoldFuse(q.ms)); if(F()==FI_EXIT) break; } OK(j>=8&&j<=10);
   q.speed=0; for(j=0;j<11;j++) OK(F()==FI_NONE); OK(F()==FI_EXIT); q.playerIn=false; OK(F()==FI_NONE&&f.HoldFuse(q.ms)); q.mateIn=false; OK(F()==FI_AWAY&&!f.HoldFuse(q.ms)&&f.Active());
   q.burning=false; for(j=0;j<23;j++) OK(F()==FI_NONE); OK(F()==FI_DONE&&!f.Active());
   f.Reset(); q.burning=q.playerIn=q.mateIn=q.aiDrove=true; F(); for(j=0;j<60&&F()!=FI_AWAY;j++); OK(j>=33&&j<=37); OK(!f.HoldFuse(q.ms)); // ninguem consegue sair: nao segura o fogo para sempre
   f.Reset(); F(); q.burning=false; OK(F()==FI_AWAY); }
 // trocar no meio da fuga: a zona fica guardada para quem saiu, e nao duas vezes sem fuga
 { fresh(); in.copDist=20; in.stars=2; for(int j=0;j<20;j++)S(); OK(zones()==0); h.LeaveChase(); OK(zones()==1); h.Resume(in.ms,in.clockMin); h.LeaveChase(); OK(zones()==1); in.stars=0; }
 // Heat guardado enquanto o outro joga: volta igual, sem contar o tempo parado
 { fresh(); in.carRef=5; in.copDist=20; in.stars=1; for(int j=0;j<20;j++)S(); in.stars=0; S(); int z1=zones(); Heat keep=h; in.ms+=600000; in.clockMin=(in.clockMin+600)%1440; h=keep; h.Resume(in.ms,in.clockMin); S(); OK(zones()==z1&&h.prevStars==0); }
 // cumplice: so vale com a mesma pessoa
 { fresh(); in.partner=1; chase(20,2); in.copDist=20; S(); OK(h.mate.sig==1&&h.known[PARTNER]); in.partner=3; S(); OK(!h.known[PARTNER]&&h.mate.on);
   fresh(); in.partner=1; in.copDist=20; in.stars=1; OK(S().ev==EV_PARTNER); in.partner=2; OK(S().ev==EV_PARTNER&&h.mate.sig==2); OK(S().ev==EV_NONE); }
 // vinculo comeca mais alto com quem ja namora ha tempo; com varias, cai mais devagar
 { Bond g; g.Reset(); BondInput q={}; q.ms=1000; q.girlfriend=true; q.progress=100; q.girlfriends=6; g.Step(q); OK(g.s.value==60); g.Reset(); q.progress=0; g.Step(q); OK(g.s.value==20); g.Reset(); q.progress=999; g.Step(q); OK(g.s.value==60);
   for(int k=0;k<24*3+1;k++) { q.ms+=250; q.clockMin=(q.clockMin+60)%1440; g.Step(q); } OK(g.s.value>59&&g.s.value<59.5f); }
 // lista
 { Menu m; m.Reset(); int ids[3]={0,2,5}; m.Press(Menu::OK,1,0); OK(m.chosen==-1); m.Open(ids,3,2,1000); OK(m.open&&m.sel==1); m.Press(Menu::DOWN,0,1100); OK(m.sel==2); m.Press(Menu::DOWN,0,1200); OK(m.sel==0); m.Press(Menu::UP,0,1300); OK(m.sel==2);
   m.Press(Menu::OK,0,1400); OK(m.chosen==5&&!m.open); m.Open(ids,3,9,1000); OK(m.sel==0&&m.chosen==-1); m.Press(0,2,1100); OK(m.chosen==2&&!m.open); m.Open(ids,3,0,1000); m.Press(0,4,1100); OK(m.open&&m.chosen==-1);
   m.Press(Menu::CLOSE,0,1200); OK(!m.open&&m.chosen==-1); m.Open(ids,3,0,1000); m.Tick(9000,true); OK(m.open); m.Tick(9250,true); OK(!m.open); m.Open(ids,3,0,1000); m.Tick(1100,false); OK(!m.open); }
 // save com as seis: o arquivo antigo continua valendo, e o novo guarda todas
 { fresh(); Bond all[GIRLS]; for(int i=0;i<GIRLS;i++){ all[i].Reset(); all[i].s.known=1; all[i].s.value=10.f*i+7; } SaveFile f; h.Store(f.heat,5000,60); f.extra.Fill(h,all[0],5000,60); f.others.Fill(all,5000,60);
   OK(f.extra.Valid(f.heat)&&f.others.Valid(f.heat)&&f.extra.bond.value==7); for(int i=1;i<GIRLS;i++) OK(f.others.bond[i-1].value==10.f*i+7);
   f.others.bond[2].value=3; OK(!f.others.Valid(f.heat)&&f.extra.Valid(f.heat)); memset((void*)&f.others,0,sizeof f.others); OK(!f.others.Valid(f.heat)); }
 // hospital separado para cada uma
 { Call c; c.Reset(); c.hurt[2]=600; CallInput q={}; q.ms=9000; q.playing=q.outside=q.girlfriend=q.key=true; q.bond=60; c.who=2; OK(c.Step(q).msg==MSG_RESTING); c.who=3; OK(c.Step(q).act==ACT_PHONE); }
 // camera da troca
 // a passagem comeca onde a camera estava, termina exatamente na camera do jogo, mesmo com ela andando, e nunca da um salto
 for(float d:{1.5f,30.f,149.f}) for(float turn:{0.f,3.1f,-2.8f}){ Glide g; g.Reset(); Pose a={{0,0,12},1.f,-.1f,70}, live={{d,0,12},Turn(1.f+turn),-.2f,85}, o={}; float to[3]={d,0,11},sp=0; g.Start(a,to,5000); OK(g.on&&g.ms>=850&&g.ms<=1700&&(d>40||g.ms<1100));
   OK(g.Step(5000,live,o,sp)&&std::fabs(o.pos[0])<.001f&&std::fabs(o.yaw-a.yaw)<.001f&&o.fov==70&&std::fabs(sp-.45f)<.001f);
   Pose was=o; float high=0,maxStep=0; bool run=true,lit=false; for(uint32_t t=5016;run;t+=16){ live.pos[1]+=.2f; run=g.Step(t,live,o,sp); if(!run) o=live; float s=0; for(int i=0;i<3;i++) s+=(o.pos[i]-was.pos[i])*(o.pos[i]-was.pos[i]); s=std::sqrt(s); if(s>maxStep)maxStep=s;
     OK(std::fabs(Turn(o.yaw-was.yaw))<.16f); OK(g.glow>=0&&g.glow<=.6001f); if(g.glow>.55f)lit=true; OK(sp>=.449f&&sp<=1.0001f); if(o.pos[2]>high)high=o.pos[2]; was=o; OK(t<7000); }
   OK(sp==1&&was.pos[0]==d&&was.yaw==live.yaw); OK(lit&&g.glow==0); if(!(maxStep<.45f+d*.07f))printf("passo %f d %f\n",maxStep,d); OK(maxStep<.45f+d*.07f); OK(high>12.f+(d>100?25.f:.1f)&&(d>40||high<14.5f)); }
 { Glide g; g.Reset(); g.cfg.on=0; Pose a={{0,0,0},0,0,70},o; float to[3]={9,0,0},s; g.Start(a,to,0); OK(!g.Step(10,a,o,s)); g.cfg.on=1; g.cfg.time=2; g.Start(a,to,0); OK(g.ms>1700); }
 { float f[3]={.6f,-.7f,-.3872983f},p[3]={1,2,3},r[3],q[3],u[3]; Axes(PoseOf(f,p,70),1,r,q,u); OK(std::fabs(q[0]-f[0])+std::fabs(q[1]-f[1])+std::fabs(q[2]-f[2])<.001f); OK(std::fabs(r[0]*q[0]+r[1]*q[1]+r[2]*q[2])<.001f&&std::fabs(u[0]*q[0]+u[1]*q[1]+u[2]*q[2])<.001f&&u[2]>0);
   float x=q[1]*u[2]-q[2]*u[1]; OK(std::fabs(x-r[0])<.001f); }
 // camera do beijo: entra e sai sem salto, olhando para os dois
 { Shot s; s.Reset(); float m[3]={10,10,5}; Pose live={{4,10,6.5f},0,-.1f,70},o,was=live; s.Start(m,0,1,1000); OK(s.Step(1000,live,o)&&std::fabs(o.pos[0]-4)<.001f); uint32_t t=1000; bool run=true;
   while(run){ t+=16; if(t>7000)s.Leave(t); run=s.Step(t,live,o); if(!run)o=live; float d=0; for(int i=0;i<3;i++)d+=std::fabs(o.pos[i]-was.pos[i]); OK(d<.4f&&std::fabs(Turn(o.yaw-was.yaw))<.1f); was=o; OK(t<9000);
     if(t==5000){ float a=std::atan2(10-o.pos[1],10-o.pos[0]); OK(std::fabs(Turn(a-o.yaw))<.01f&&o.pos[1]<10); } } OK(t>7700); }
 // carinho: o que o botao faz em cada situacao
 { Love l; l.told=true; l.Reset(); LoveInput q={}; q.with=q.playing=q.outside=q.feet=q.clear=q.cj=true; q.dist=2;q.bond=60;q.door=-1;q.money=500;q.ms=1000; auto press=[&]{ q.ms+=250; q.key=true; LoveOut o=l.Step(q); q.key=false; return o; }; auto grab=[&]{ q.ms+=250; q.hold=true; LoveOut o=l.Step(q); q.hold=false; return o; }; auto wait=[&](int n){ LoveOut o={},r={}; while(n--){ q.ms+=250; o=l.Step(q); if(o.act||o.msg) r=o; } return r; };
   OK(press().act==LV_KISS&&!l.on); q.speed=1.5f; OK(press().act==LV_KISS&&!l.on); OK(grab().act==LV_TAKE&&l.on); OK(wait(40).act==LV_NONE&&l.on); OK(grab().act==LV_LET&&!l.on); q.speed=0; OK(grab().act==LV_TAKE&&l.on); OK(press().act==LV_KISS&&!l.on);
   q.speed=1.5f; for(int k=0;k<9;k++){ OK(grab().act==LV_TAKE); LoveInput keep=q; if(k==0)q.stars=1; if(k==1)q.armed=true; if(k==2)q.hurt=true; if(k==3)q.with=false; if(k==4)q.mission=true; if(k==5)q.dist=13; if(k==6)q.feet=false; if(k==7)q.sprint=true; if(k==8)q.playing=false; OK(wait(k==6?12:6).act==LV_LET&&!l.on); uint32_t t=q.ms; q=keep; q.ms=t; wait(2); }
   grab(); q.feet=false; wait(2); q.feet=true; wait(8); OK(l.on); grab();
   q.bond=40; q.speed=0; OK(grab().act==LV_TAKE); { LoveOut o=press(); OK(o.msg==LM_LOW&&o.need==50&&l.on); } OK(grab().act==LV_LET); q.bond=30; { LoveOut o=grab(); OK(o.msg==LM_LOW&&o.need==35); } l.cfg.hands=0; OK(grab().msg==LM_OFF); l.cfg.hands=1; q.stars=1; OK(grab().msg==LM_STARS); q.stars=0;
   q.door=3; OK(wait(1).msg==LM_DOOR); OK(wait(100).msg==LM_NONE); OK(press().act==LV_DINNER); q.money=10; OK(press().msg==LM_MONEY); q.money=500; q.cj=false; OK(press().msg==LM_ONLY_CJ); q.cj=true; q.bond=10; OK(press().msg==LM_LOW); q.bond=90; q.outside=false; OK(press().act==LV_KISS); q.outside=true;
   q.door=-1; q.stars=1; OK(press().msg==LM_STARS); q.stars=0; q.with=false; OK(press().msg==LM_CALL); q.with=true; q.dist=7; OK(press().msg==LM_FAR); q.dist=2; q.feet=false; OK(press().msg==LM_FOOT); q.feet=true; q.mission=true; OK(press().msg==LM_NOT_NOW); q.mission=false;
   l.told=false; l.Reset(); int hints=0; for(int i=0;i<400;i++) hints+=wait(1).msg==LM_HINT; OK(hints==1);
   OK(Love::KissKind(40)==1&&Love::KissKind(60)==2&&Love::KissKind(80)==3); OK(l.KissPoints(5000)==2&&l.KissPoints(100000)==0&&l.KissPoints(185001)==2); OK(l.DinnerPoints(5000)==8&&l.DinnerPoints(700000)==0&&l.DinnerPoints(725001)==8); }
 // de maos dadas: com passo diferente do dele, em linha reta, em curva e parando, ela fica ao lado
 for(float side:{-1.f,1.f}) for(float base:{1.25f,1.5f,1.8f}){ Walk w; w.Reset(); float me[3]={0,0,0}, it[3]={2,-2,0}, head=0, dir=0; float worst=0; const float dt=1/30.f, v=1.5f; int orders=0;
   for(int i=0;i<30*60;i++){ float t=i*dt, sp=t>40&&t<46?0:v; if(t>15&&t<20) head+=.3f*dt; if(t>25&&t<25.5f) head-=3.f*dt; me[0]+=-std::sin(head)*sp*dt; me[1]+=std::cos(head)*sp*dt;
     orders+=w.Step(dt,me,head,sp,it,side,.8f); float x=w.x-it[0],y=w.y-it[1],d=std::sqrt(x*x+y*y);
     if(w.mode!=Walk::STAND&&d>.05f){ float want=std::atan2(-x,y); float a=Turn(want-dir),m=6*dt; dir+=a>m?m:a<-m?-m:a; float s=(w.run||w.mode==Walk::FETCH?4.f:base*w.pace)*dt; it[0]+=-std::sin(dir)*s; it[1]+=std::cos(dir)*s; }
     float gx=it[0]-me[0],gy=it[1]-me[1],g=std::sqrt(gx*gx+gy*gy); bool calm=(t>8&&t<15)||(t>21&&t<25)||(t>30&&t<40)||(t>43&&t<46)||t>52; if(calm&&g>worst)worst=g; }
   if(!(worst<1.4f)) printf("maos: lado %.0f, passo %.2f, pior distancia %.2f, ordens %d\n",side,base,worst,orders);
   OK(worst<1.4f); OK(orders<20); }
 // restaurantes: cada porta e achada, e nenhuma fica em cima de outra
 { int n_=sizeof DOOR/sizeof*DOOR; for(int i=0;i<n_;i++){ OK(DoorNear(DOOR[i].x+3,DOOR[i].y,DOOR[i].z+1,6)==i); OK(DOOR[i].food<(int)(sizeof FOOD/sizeof*FOOD)); } OK(DoorNear(0,0,0,6)==-1); OK(FOOD[TRUCK].area==1&&FOOD[REST2].area==6&&FOOD[CHICKEN].area==9); }
 OK(SwapConfig().maxDist==150.f);
 { OK(StickAsArrow(0x80,-30000)==4&&StickAsArrow(0x80,30000)==8&&StickAsArrow(0x80,9000)==0&&StickAsArrow(0,30000)==0);
   int16_t g[24]={}; OK(GameButtons(g)==0); g[19]=255; g[11]=255; OK(GameButtons(g)==0x88); g[11]=0; g[2]=-120; OK(GameButtons(g)==0x84); g[19]=0; g[13]=255; g[10]=255; OK(GameButtons(g)==0x24); }
 for(float H:{720.f,1080.f,1440.f}){ Six x; float r,t,sz=14*H/448; x.Icons(H*16/9,H,sz,r,t); OK(r<H*16/9*.9828f-6*36.9f*H/1080&&r>H*1.3f&&t>0&&t+sz<H*.07f&&Short(1e9f)==32000&&Short(-5.f)==-5);
   uint8_t on=1; x.showing=&on; for(float k:{1.f,.7f,1.5f}){ x.scale=k; float u=H/1080; x.Room(sz,H); on=1; x.Room(sz,H); x.Icons(H*16/9,H,sz,r,t);
     float first=.0291f*H, star=first+24.4f*k*u, ammo=first+(24.4f+x.useGap)*k*u; OK(t>star&&t+sz<ammo&&r>H*16/9*.98f);
     on=0; x.Room(sz,H); x.Icons(H*16/9,H,sz,r,t); ammo=first+(x.useStart*H-first)*k; OK(t>=first-.01f&&t+sz<ammo&&x.useGap==14.2f); x.Room(0,1); OK(x.useStart==x.start&&x.useGap==x.gap); } }
 for(int h:{100,176}){ float star=h<101?102.f:114.f, t=IconsTop(114,1.21f,h); OK(t>star+22&&t<star+26); }
 // beneficios
 { Perks p; p.told=63; p.Reset(); PerkInput q={}; q.playing=true;q.girl=-1;q.health=50;q.maxHealth=100;q.carHealth=-1;q.bond=50; uint32_t t=100000;
   auto go=[&](int k){ int c[6]={}; for(int i=0;i<k;i++){t+=250;q.ms=t;PerkOut o=p.Step(q);q.health+=o.heal;c[o.act]++;if(o.act==PK_MONEY)OK(o.money==300);} return std::array<int,6>{c[0],c[1],c[2],c[3],c[4],c[5]}; };
   go(100); OK(q.health==50); q.girl=4; go(4); OK(q.health>51.9f&&q.health<52.1f); q.stars=1; go(4); q.stars=0; float h=q.health; go(39); OK(q.health==h); go(5); OK(q.health>h);
   q.health-=5; h=q.health; go(38); OK(q.health==h); go(300); OK(q.health==100);
   q.girl=1;q.inCar=true;q.carHealth=500;q.speed=20; OK(go(40)[PK_STOP]==1); q.speed=0; OK(go(8)[PK_FIX]==0); OK(go(8)[PK_FIX]==1); q.carHealth=1000; OK(go(40)[PK_FIX]==0);
   q.carHealth=240; OK(go(40)[PK_FIX]==0); q.carHealth=500; q.stars=2; OK(go(40)[PK_FIX]==0); q.stars=0; q.carHealth=-1; OK(go(40)[PK_FIX]==0);
   q.girl=2; OK(go(30)[PK_AMMO]==1); p.GaveAmmo(t); OK(go(30)[PK_AMMO]==0); q.girl=-1; go(2); q.girl=2; OK(go(30)[PK_AMMO]==0); q.girl=-1; go(24*240); q.girl=2; OK(go(30)[PK_AMMO]==1);
   q.girl=5; OK(go(1190)[PK_MONEY]==0); OK(go(20)[PK_MONEY]==1); q.stars=1; OK(go(2000)[PK_MONEY]==0); q.stars=0;
   p.told=0; q.girl=0; OK(go(36)[PK_HINT]==0); OK(go(100)[PK_HINT]==1); q.girl=-1; go(2); q.girl=0; OK(go(100)[PK_HINT]==0);
   p.cfg.on=0; q.girl=5; OK(go(3000)[PK_MONEY]==0); }
 { Heat a,b; a.Reset(); b.Reset(); a.AddZone(0,0,2); b.AddZone(0,0,2); Input q{}; q.playing=true;q.carRef=-1;q.copDist=-1; float l=a.z[0].left;
   for(int i=0;i<=60;i++){ q.ms=1000+i*1000;q.clockMin=i; q.cool=1;a.Step(q); q.cool=2;b.Step(q);} OK(l-a.z[0].left==60&&l-b.z[0].left==120); }
 // comentario do LibertyCity: a pintura limpa so o carro; zona, roupa, rosto, arma e cumplice continuam
 for(int fuga=0;fuga<2;fuga++){ Heat h; h.Reset(); Input q{}; q.ms=100000;q.clockMin=600;q.playing=true;q.carRef=5;q.carModel=400;q.c1=1;q.c2=2;q.copDist=8;q.sig[0]=11;q.sig[1]=22;q.sig[2]=33;q.partner=4;
   int ev[16]={}; auto S=[&](int k){while(k--){q.ms+=250;ev[h.Step(q).ev]++;}}; S(4); q.stars=3;q.carRef=-1;S(20);q.carRef=5;S(20); q.copDist=-1; if(!fuga){q.stars=0;S(80);OK(ev[EV_ZONE]==1);}
   q.blocked=true;S(4);q.c1=77; if(fuga==1)S(8); q.stars=0;S(8);q.blocked=false;S(8); int z=0,c=0; for(auto&i:h.z)z+=i.on; for(auto&i:h.c)c+=i.on;
   OK(z==1&&c==0&&h.k[0].on&&h.k[1].on&&h.k[2].on&&h.mate.on); OK(ev[EV_ZONE_PAINTED]==fuga&&ev[EV_CAR_CLEAN]>=1-fuga); q.copDist=8; S(80); OK(ev[EV_RECOGNISED_LOOK]>0); }
 { Heat h; h.Reset(); Input q{}; q.ms=100000;q.clockMin=600;q.playing=true;q.carRef=5;q.carModel=400;q.copDist=-1;q.sig[0]=11; int ev[16]={}; auto S=[&](int k){while(k--){q.ms+=250;ev[h.Step(q).ev]++;}};
   S(4);q.stars=1;S(4);q.copDist=30;S(4);q.copDist=-1;q.c1=77;S(4);q.stars=0;S(8); OK(!h.k[0].on&&ev[EV_CAR_MARKED]==1&&ev[EV_ZONE]==1&&ev[EV_ZONE_PAINTED]==0); } // ninguem viu a roupa: aviso normal
 { // o R3 no carro: nunca chega ao jogo num atalho, nem com a namorada
   auto T=[](Shock::Who w,bool car,int before,int with,int after,int rest){Shock s;s.Reset();unsigned t=5000;int n=0;
     for(int i=0;i<before;i+=16)n+=s.Step(t+=16,true,false,car,w);for(int i=0;i<with;i+=16)n+=s.Step(t+=16,true,true,car,w);for(int i=0;i<after;i+=16)n+=s.Step(t+=16,true,false,car,w);for(int i=0;i<rest;i+=16)n+=s.Step(t+=16,false,false,car,w);return n;};
   for(int w=0;w<3;w++)for(int b:{0,50,300,700,1200})for(int a:{0,50,900,3000})OK(T((Shock::Who)w,true,b,100,a,1000)==0);
   OK(T(Shock::ALONE,true,150,0,0,1000)>10&&T(Shock::ALONE,true,150,0,0,1000)<25); OK(T(Shock::ALONE,true,900,0,0,1000)==0); OK(T(Shock::ALONE,true,1700,0,0,0)>5);
   OK(T(Shock::COMPANY,true,150,0,0,1000)==0&&T(Shock::COMPANY,true,1700,0,0,0)>5); for(int b:{100,900,5000})OK(T(Shock::GIRL,true,b,0,0,1000)==0);
   OK(T(Shock::ALONE,false,200,0,0,500)==0&&T(Shock::GIRL,false,600,0,0,0)>10);
   Shock s;s.Reset();unsigned t=5000;int n=0;for(int i=0;i<9;i++)s.Step(t+=16,true,true,true,Shock::ALONE);for(int k=0;k<3;k++){for(int i=0;i<9;i++)n+=s.Step(t+=16,true,false,true,Shock::ALONE);for(int i=0;i<30;i++)n+=s.Step(t+=16,false,false,true,Shock::ALONE);}OK(n==0); } // apertos repetidos logo depois do atalho
 // esperar e voltar
 { Stay y; y.Reset(); StayInput q={}; q.ms=1000; q.with=q.can=q.feet=true; q.dist=3; q.toGoal=9;
   auto S=[&](int k){ q.ms+=250; q.key=k==1; q.call=k==2; return y.Step(q); };
   OK(S(0).act==ST_NONE); OK(S(1).act==ST_AWAY&&y.st==Stay::GOING); OK(S(0).act==ST_NONE); q.toGoal=1; OK(S(0).act==ST_STAND&&y.st==Stay::WAIT); OK(S(0).act==ST_NONE);
   OK(S(1).act==ST_COME&&y.st==Stay::FOLLOW); q.dist=30; { StayOut o=S(2); OK(o.act==ST_COME&&o.msg==SY_COME&&!y.st); } OK(S(1).act==ST_AWAY); OK(S(2).act==ST_COME&&!y.st);
   q.dist=3; q.toGoal=9; S(1); int i=0; while(y.st==Stay::GOING&&i<99){S(0);i++;} OK(i>=40&&i<=42&&y.st==Stay::WAIT); // preso no caminho: para onde esta
   q.dist=120; OK(S(0).act==ST_NONE&&y.st==Stay::WAIT); q.hurt=true; { StayOut o=S(0); OK(o.act==ST_COME&&o.msg==SY_HURT); } OK(S(0).act==ST_NONE); q.hurt=false;
   q.dist=2; q.inCar=true; q.feet=false; { StayOut o=S(1); OK(!o.act&&o.msg==SY_CAR&&!y.st); } OK(S(2).act==ST_COME); q.inCar=false; OK(S(1).msg==SY_NOT_NOW); q.feet=true;
   q.can=false; OK(S(1).msg==SY_NOT_NOW&&!y.st); q.can=true; S(1); q.can=false; OK(S(0).act==ST_NONE&&y.st); q.with=false; OK(S(1).act==ST_NONE&&!y.st); }
 { GetOff g; g.Reset(); uint32_t q=9000; auto G=[&](bool p,bool m,bool t){ q+=250; return g.Step(q,p,m,t); };
   for(int i=0;i<9;i++) OK(G(false,true,false)==GetOff::NONE); // a troca deixou cada um no seu lugar: fica
   OK(G(true,true,true)==GetOff::NONE); OK(G(false,true,false)==GetOff::NONE); OK(G(false,true,false)==GetOff::ORDER); int n2=0; for(int i=0;i<32;i++) n2+=G(false,true,false)==GetOff::ORDER; OK(n2==2);
   OK(G(false,false,false)==GetOff::OUT_); OK(G(false,false,false)==GetOff::NONE); OK(G(false,true,false)==GetOff::NONE);
   G(true,true,true); G(false,true,false); G(false,true,false); OK(g.on); OK(G(true,true,true)==GetOff::CANCEL&&!g.on);
   G(true,true,false); OK(!g.on); g.Reset(); g.Ask(q+250); OK(G(false,true,false)==GetOff::ORDER); } // chamado
 { Taps t={}; auto T=[&](uint32_t m,bool k){return t.Step(m,k);}; OK(T(1000,true)==0); OK(T(1100,false)==0); OK(T(1340,false)==0); OK(T(1360,false)==1); OK(T(1500,false)==0);
   OK(T(2000,true)==0); OK(T(2080,false)==0); OK(T(2250,true)==2); OK(T(2300,false)==0); OK(T(3000,false)==0); // dois toques nao viram tambem um
   OK(T(4000,true)==0); OK(T(4360,true)==1); OK(T(5000,true)==0); OK(T(5100,false)==0); }
 { Ride d={}; auto T=[&](uint32_t m,bool k,bool c){return d.Step(m,k,c);}; OK(T(1000,true,false)==Ride::PASS); OK(T(1100,false,false)==Ride::PASS);
   OK(T(2000,true,true)==Ride::HIDE); OK(T(2100,true,true)==Ride::HIDE); OK(T(2150,false,true)==Ride::TAP); OK(T(2200,false,true)==Ride::TAP); OK(T(2300,false,true)==Ride::PASS);
   OK(T(3000,true,true)==Ride::HIDE); OK(T(3460,true,true)==Ride::SEAT); OK(T(3600,true,true)==Ride::HIDE); OK(T(3700,true,false)==Ride::HIDE); OK(T(3800,false,false)==Ride::PASS); }
 { Fetch t; t.Reset(); t.Ask(9000); OK(t.Step(9000,true,30)==Fetch::GO); OK(t.Step(9250,true,12)==Fetch::NONE&&t.on); OK(t.Step(9500,true,7)==Fetch::NONE&&t.on); OK(t.Step(9750,true,2.8f)==Fetch::NEAR_&&!t.on);
   t.Ask(20000); t.Step(20000,true,30); OK(t.Step(41000,true,30)==Fetch::NEAR_); OK(t.Step(41250,true,30)==Fetch::NONE);
   t.Ask(50000); int go=0; for(uint32_t m=50000;m<90000;m+=250) go+=t.Step(m,true,100)==Fetch::GO; OK(go==8&&t.on); }
 { Press p={}; OK(p.Step(100,true,true)==Press::SHORT); OK(p.Step(2000,true,false)==Press::NONE); OK(p.Step(2100,false,false)==Press::NONE); // o toque que liga nao dispensa
   OK(p.Step(3000,true,false)==Press::NONE); OK(p.Step(3300,false,false)==Press::SHORT); OK(p.Step(3400,false,false)==Press::NONE);
   OK(p.Step(4000,true,false)==Press::NONE); OK(p.Step(6990,true,false)==Press::NONE); OK(p.Step(7000,true,false)==Press::LONG_); OK(p.Step(8500,true,false)==Press::NONE); OK(p.Step(8600,false,false)==Press::NONE); }
 { Love l; l.Reset(); LoveInput q={}; q.ms=9000;q.twice=q.with=q.playing=q.outside=q.cj=q.feet=q.clear=true;q.dist=2;q.door=0;q.money=500;q.bond=40;
   OK(l.Step(q).act==LV_FUN); q.bond=10; OK(l.Step(q).msg==LM_LOW); q.bond=40; q.stars=2; OK(l.Step(q).msg==LM_STARS); q.stars=0; l.on=true; OK(l.Step(q).act==LV_FUN&&!l.on); }
 OK(ParsePad("R3+L1")==0x180); OK(ParsePad("share+r2")==(0x20|PAD_RT));
{ Lost l; l.Reset(); uint32_t m=9000; auto T=[&](bool c,float d,float x,float z){return l.Step(m+=250,c,d,x,0,z,6);}; int k=0;
   while(!T(true,46,1583+(k%2)*3,13)&&k<99)k++; OK(k==24); l.Reset(); for(int i=0;i<200;i++)OK(!T(true,60,i*1.5f,6)); // presa, e andando de verdade
   l.Reset(); k=0; while(!T(true,60,k*1.5f,13)&&k<99)k++; OK(k==60); OK(!T(true,10,0,13)&&!l.on); T(true,60,0,6); OK(!T(false,60,0,6)&&!l.on); }
 { // pintou longe da zona: os icones somem, mas roupa, rosto e arma continuam guardados e voltam na zona
   fresh(); in.carRef=5;in.carModel=439;in.c1=1;in.sig[2]=31;in.stars=3;in.carRef=-1;in.copDist=8;S();in.carRef=5;S();in.copDist=-1;in.x=1100;S();in.c1=2;in.stars=0;OK(S().ev==EV_ZONE_PAINTED);
   for(int i=0;i<ICONS;i++)OK(!h.known[i]); OK(h.k[0].on&&h.k[1].on&&h.k[2].on&&!h.FindCar(5)); in.x=0;S(); OK(h.known[CLOTHES]&&h.known[FACE]&&h.known[WEAPON]&&!h.known[SEEN_CAR]); }
 { // com skin, cada mao fica do seu lado, mais longe da outra, e as duas a mesma distancia do meio
   float s[2][3]={{-.2f,0,.4f},{.2f,0,.4f}},m[2][3]={{0,0,0},{0,0,0}},b[2][2]={{.17f,.2f},{.28f,.22f}},a0[2][3],a1[2][3]; Clasp p,q; p.Reset(); q.Reset(); p.Step(.03f,s,m,b,a0); q.Step(.03f,s,m,b,a1,.035f);
   OK(std::fabs((a0[1][0]-a0[0][0])-.04f)<.001f); OK(std::fabs((a1[1][0]-a1[0][0])-.11f)<.001f); OK(std::fabs(a1[1][0]+a1[0][0])<.001f); }
 { // crime dentro de uma loja: a zona fica na porta, nao nas coordenadas do interior
   Street st; st.Reset(); OK(!st.Step(false,372,-133)); OK(st.Step(true,2100,-1800)&&st.x==2100&&st.y==-1800); OK(st.Step(false,372,-133)&&st.x==2100&&st.y==-1800); OK(st.Step(true,2105,-1801)&&st.x==2105); st.Reset(); OK(!st.known); }
 { // portas: quem estava perto passa junto; quem estava longe ou esperando fica
   Doors d; uint32_t ms=1000; d.Reset(); auto S=[&](bool mv,int a,int b,bool f,float r,int n=1){ int k=0; while(n--){ ms+=250; k+=d.Step(ms,mv,a,b,f,r); } return k; };
   OK(!S(false,0,0,true,3,4)); OK(!S(true,0,0,true,3,8)); OK(!S(false,1,0,true,900)==0); OK(S(false,1,0,true,900,8)==4); OK(!S(false,1,1,true,1,4)); // entrou; sem lugar livre, tenta de novo
   OK(!S(true,1,1,true,2,4)); OK(S(false,0,1,true,900)==1); OK(!S(false,0,0,true,1,9));                                                  // saiu
   S(false,0,0,true,80); OK(!S(true,0,0,true,80,4)&&!S(false,3,0,true,900,40)); OK(!S(false,0,0,true,60,4));                             // longe: espera na rua
   S(false,0,0,true,2); OK(!S(true,0,0,false,2,4)&&!S(false,3,0,false,900,9)); OK(!S(false,0,0,true,2,3));                              // mandada esperar
   OK(!S(true,0,0,true,2,3)); S(false,3,0,true,900); S(false,3,3,true,1); OK(!S(false,3,3,false,1,3)&&!S(true,3,3,false,1,3)&&!S(false,0,3,false,900,9)); OK(S(false,0,3,true,900,2)>0); // esperou dentro e foi chamada da rua
   S(false,5,5,true,2,3); S(true,5,5,true,2,3); OK(S(false,5,5,true,300)==1); OK(!S(false,5,5,true,1,5)); OK(!S(false,5,5,true,35,9)); }  // entre dois interiores com o mesmo numero
 { OK(ArmFits(.275f,.279f)&&ArmFits(.283f,.235f)&&ArmFits(.385f,.39f)&&ArmFits(.19f,.19f)); float z=0; for(float v:{0.f,.05f,.6f,9.f,z/z,1/z,-1.f}){OK(!ArmFits(v,.28f));OK(!ArmFits(.28f,v));} OK(!ArmFits(.45f,.45f));
   ArmGuard a; a.Reset(); a.Pair(0,195); for(uint32_t t=1000;t<9000;t+=33)OK(!a.Step(t,1)); OK(!a.Step(9000,-1)&&!a.Step(9400,-1)&&!a.off); OK(!a.Step(9450,1)); // um quadro ruim nao desliga
   int k=0,f=0; for(uint32_t t=10000;t<12000;t+=33)if(a.Step(t,-1)){k++;f=t;} OK(k==1&&a.off&&f>=10500&&f<10600); a.Pair(0,195); OK(a.off); a.Pair(290,195); OK(!a.off);
   k=0; for(uint32_t t=20000;t<26000;t+=33)if(a.Step(t,0)){k++;f=t;} OK(k==1&&f>=23000&&f<23100); }
 { // textos: mesmos campos na mesma ordem, mesmas cores fechadas, sem acento, sem chave repetida, e todo T("...") do codigo existe na tabela
   auto fields=[](const char* s){std::string f;for(;*s;s++)if(*s=='%'){f+=s[1];s++;}return f;}; auto tags=[](const char* s){std::string f;for(;*s;s++)if(*s=='~'){f+=s[1];s+=2;}return f;};
   int rows=0; for(auto&t:TEXTS){ rows++; for(int l=0;l<LANGS;l++){ OK(t[l]); OK(fields(t[l])==fields(t[0])); std::string a=tags(t[l]),b=tags(t[0]); std::sort(a.begin(),a.end()); std::sort(b.begin(),b.end()); OK(a==b);
       OK(strlen(t[l])<=strlen(t[0])+20&&strlen(t[l])<170); for(const char* p=t[l];*p;p++)OK((unsigned char)*p<127); }
     int same=0; for(auto&u:TEXTS)same+=!strcmp(u[0],t[0]); OK(same==1); for(int l=0;l<LANGS;l++){lang=l; OK(T(t[0])==t[l]);} lang=LANG_PT; OK(T(t[0])==t[0]); }
   std::string all; for(const char* f:{"HeatSA.cpp","romance.h","witness.h"}){std::ifstream i(f);OK(i.good());std::stringstream ss;ss<<i.rdbuf();all+=ss.str();}
   int uses=0; for(size_t p=0;(p=all.find("T(\"",p))!=std::string::npos;p+=3){ if(p&&(isalnum(all[p-1])||all[p-1]=='_'))continue; std::string k=all.substr(p+3,all.find('"',p+3)-p-3); bool in_=false; for(auto&t:TEXTS)in_|=k==t[0]; if(!in_)printf("sem traducao: %s\n",k.c_str()); OK(in_); uses++; }
   OK(uses>60); lang=LANG_ES; OK(!strcmp(PadName("R3+LEFT"),"R3+IZQUIERDA")); lang=LANG_EN; OK(!strcmp(PadName("R3+ARRIBA"),"R3+UP")); for(float v:{0.f,30.f,60.f,90.f})OK(strcmp(T(Bond::Level(v)),Bond::Level(v))); OK(!strcmp(T("xyz"),"xyz"));
   OK(!strcmp(PadName("R3+BAIXO"),"R3+DOWN")); OK(!strcmp(PadName("r3 + left"),"R3+LEFT")); OK(!strcmp(PadName("SHARE+CIMA"),"SHARE+UP")); OK(!strcmp(PadName(""),"")); OK(strlen(PadName("ESQUERDA+ESQUERDA+ESQUERDA+ESQUERDA+ESQUERDA+DIR"))<64);
   lang=LANG_PT; OK(!strcmp(PadName("R3+DOWN"),"R3+BAIXO")); OK(ParsePad("R3+DOWN")==ParsePad("R3+BAIXO")&&ParsePad("R3+LEFT")==0x84&&ParsePad("NO")==0&&ParsePad("up+right")==9);
   OK(ParseLang("PT",9)==LANG_PT&&ParseLang("en",0x16)==LANG_EN&&ParseLang("es",0x16)==LANG_ES&&ParseLang("AUTO",0x16)==LANG_PT&&ParseLang("AUTO",0x0A)==LANG_ES&&ParseLang("AUTO",9)==LANG_EN&&ParseLang("",0x19)==LANG_EN); }
 { // testemunhas
   WitnessConfig c; auto run=[&](Witness& w,float sec,bool pres=true,bool al=true,bool aim=false,bool hurt=false){ int m=0; for(float t=0;t<sec-.01f&&w.st;t+=.05f) m|=1<<w.Step(c,.05f,pres,al,aim,hurt); return m; };
   Witness w{}; w.st=Witness::FLEE; OK(run(w,2.9f)==1); OK(run(w,.3f)&1<<WA_CALL); OK(run(w,7.5f)==1); OK(run(w,1)&1<<WA_DONE&&!w.st);
   w=Witness{}; w.st=Witness::FLEE; run(w,5); OK(run(w,1,true,true,true)&1<<WA_AIM&&w.st); float t=w.t; OK(run(w,.05f)&1<<WA_RUN); OK(w.t==t); OK(run(w,2,true,true,true)&1<<WA_QUIET&&!w.st); // a mira para a ligacao
   w=Witness{}; w.st=Witness::FLEE; run(w,9); OK(w.t>5); w.Step(c,.05f,true,true,false,true); OK(w.t<.1f&&w.st==Witness::CALL); OK(w.Step(c,.05f,true,false,false,false)==WA_DOWN&&!w.st);
   w=Witness{}; w.st=Witness::FLEE; OK(run(w,20,false,false)&1<<WA_DONE);                                    // sumiu do mapa longe: a ligacao termina
   CrimeList l; l.Reset(); Crime* a=l.Add(4,7,1,2,3,false,1000); OK(a&&!l.Add(4,7,1,2,3,false,1100)); Crime* b=l.Add(6,8,1,2,3,false,1000); a->seen=1; b->seen=3; OK(l.Of(0)==3&&l.Of(1)==2); l.Leave(0); OK(!a->on&&b->on&&b->seen==2); l.Leave(1); OK(!b->on);
   for(int i=0;i<30;i++)l.Add(4,100+i,0,0,0,false,1); OK(!l.Add(4,500,0,0,0,false,1));
   OK(KindOf(3)==CRIME_PASS&&KindOf(1)==CRIME_PASS&&KindOf(4)==CRIME_SERIOUS&&KindOf(22)==CRIME_MINOR);
   // a policia so sabe o que a testemunha viu, e a zona fica no lugar do crime
   fresh(); in.x=900; Saw s{}; s.carModel=s.carRef=-1; s.sig[CLOTHES]=11; h.Told(s,1,100,50); in.stars=1; S(); OK(h.known[CLOTHES]&&!h.known[FACE]&&!h.known[SEEN_CAR]); in.stars=0; OK(S().ev==EV_ZONE); OK(h.z[0].x==100&&h.z[0].y==50&&h.k[CLOTHES].on&&!h.k[FACE].on);
   fresh(); s.sig[CLOTHES]=99; h.Told(s,1,0,0); in.stars=1; S(); OK(!h.k[CLOTHES].on);                         // trocou de roupa antes da ligacao
   fresh(); in.carRef=5; in.carModel=400; s=Saw{}; s.carRef=5; s.carModel=400; h.Told(s,1,0,0); in.stars=1; S(); OK(h.known[SEEN_CAR]&&!h.k[FACE].on&&!h.k[CLOTHES].on);
   fresh(); h.Told(s,1,100,50); S(); in.x=700; in.stars=2; S(); in.stars=0; S(); OK(h.z[0].x==700); }          // o aviso antigo nao vale para outro crime
 { // mandada esperar na rua: entrar numa loja e voltar nao a manda embora; andar para longe sem a ordem, sim
   Call c{}; c.Reset(); CallInput q={}; q.playing=q.exists=q.outside=q.girlfriend=true; q.ms=1000; c.SpawnResult(true,1000); auto go=[&](int ms){ int k=0; for(int i=0;i<ms;i+=250){ q.ms+=250; k+=c.Step(q).act==ACT_LEAVE; } return k; };
   q.dist=900; q.hold=true; q.outside=false; OK(!go(400000)&&c.st==Call::WITH); q.outside=true; OK(!go(60000)); q.hold=false; q.dist=3; OK(!go(1000)); q.dist=900; OK(!go(19000)&&go(2000)==1&&c.st==Call::OFF); }
  { // teclado ou controle: vale o ultimo usado
   auto D=[](bool there){ Device d; d.Step(1000,false,false,false,there); return d; };
   Device d=D(true); OK(d.pad); OK(d.Step(1040,true,false,true,true)&&!d.pad); OK(!d.Step(1400,false,false,false,true)&&!d.pad); OK(d.Step(1500,false,true,true,true)&&d.pad);
   OK(!d.Step(1540,true,true,true,true)&&d.pad); OK(d.Step(1580,true,false,true,true)&&!d.pad); OK(!d.Step(1620,true,true,true,true)&&!d.pad); // os dois juntos: fica como estava
   OK(!d.Step(3000,false,false,true,true)&&!d.pad);            // com XInput, so ele conta
   d=D(false); OK(!d.pad); OK(!d.Step(1040,true,false,true,false)); OK(!d.Step(1200,false,false,true,false)); OK(d.Step(1500,false,false,true,false)&&d.pad); // controle de PS4; a tecla que acabou de soltar nao conta
   int16_t st[4]={0,12000,0,0}; OK(!PadInUse(0,0,0,st)); st[1]=-32768; OK(PadInUse(0,0,0,st)); st[1]=0; OK(PadInUse(0x80,0,0,st)&&PadInUse(0,200,0,st)&&!PadInUse(0,30,30,st));
   int16_t g[24]={}; OK(!GameInUse(g)); g[5]=255; OK(!GameInUse(g)); g[8]=255; OK(GameInUse(g)); }
  { // obstaculos
   Detour d{}; d.Reset(); uint32_t ms=1000; float x=0; auto go=[&](bool task,float left=9){ ms+=250; return d.Step(ms,true,task,x,0,left,1000,0); };
   for(int i=0;i<20;i++){ x+=1; OK(go(false)==Detour::NONE); } int k=0; for(;k<20&&go(false)!=Detour::TRY;k++); OK(k<5&&d.tries==1); d.Begin(Detour::CLIMB,ms);
   for(int i=0;i<8;i++) OK(go(true)==Detour::NONE); OK(go(false)==Detour::AGAIN&&d.st==Detour::RUN); k=0; for(;k<20&&go(false)!=Detour::TRY;k++); OK(d.tries==2); d.Begin(Detour::ROUND,ms);
   OK(go(false,5)==Detour::NONE); OK(go(false,1)==Detour::AGAIN); x+=13; OK(go(false)==Detour::NONE&&d.tries==0); OK(!d.Tired()); for(int i=0;i<130;i++){ if(go(false)==Detour::TRY) d.Begin(Detour::NODES,ms); } OK(d.Tired());
   d.Reset(); { int jam=0,n=0; uint32_t t0=ms; for(int i=0;i<60&&n<6;i++) if(go(false)==Detour::TRY){ n++; jam+=d.Jammed(); d.Begin(n<3?Detour::ROUND:Detour::NODES,ms); } OK(n==6&&jam==3&&ms-t0<12000); x+=1; go(false); OK(d.still==0&&!d.Jammed()); } // sem sair do lugar
   d.Step(ms,false,false,0,0,0,0,0); OK(!d.on&&!d.Tired());
   { float y=0; d.Reset(); int n=0; for(;n<40;n++){ ms+=250; y+=.8f; if(d.Step(ms,true,false,0,y,9,100,0)==Detour::TRY) break; } OK(n>=15&&n<=18); d.Begin(Detour::NODES,ms); for(int i=0;i<70;i++){ ms+=250; y+=.8f; OK(d.Step(ms,true,false,0,y,9,100,0)==Detour::NONE); } } // raspando no muro; pelas calcadas, 20 s
   { auto H=[](bool car,float v,float dist,bool gone){ Hunt h{}; h.Reset(); HuntInput q{}; q.can=q.feet=true; q.player=car; q.speed=v; q.dist=dist; q.gone=gone; for(q.ms=10000;q.ms<15000;q.ms+=100) if(h.Step(q)==Hunt::FIND) return true; return false; };
     OK(!H(true,20,95,false)&&H(true,20,105,false)); OK(!H(false,3,190,false)&&H(false,3,205,false)); OK(!H(true,0,150,false)&&H(true,0,205,false)); OK(H(false,0,165,true)); } }
  { // atras de carro
   Hunt h{}; h.Reset(); HuntInput q={}; q.ms=1000; q.can=q.feet=q.player=true; q.speed=15; auto run=[&](int t){ Hunt::Act a=Hunt::NONE; for(int i=0;i<t&&!a;i+=250){ q.ms+=250; a=h.Step(q);} return a; };
   q.dist=30; OK(!run(9000)); q.dist=110; OK(run(3000)==Hunt::FIND); h.Found(false,q.ms); OK(run(1000)==Hunt::NONE&&run(3000)==Hunt::FIND); h.Found(true,q.ms); OK(!run(3000)&&h.st==Hunt::ENTER);
   q.feet=false; q.driver=true; OK(run(250)==Hunt::GO&&h.st==Hunt::DRIVE); int go=0; for(int i=0;i<40;i++){ q.ms+=250; q.x+=5; q.px+=5; Hunt::Act a=h.Step(q); OK(a==Hunt::NONE||a==Hunt::GO); go+=a==Hunt::GO; } OK(go>=3&&go<=6);
   go=0; for(int i=0;i<24;i++){ q.ms+=250; go+=h.Step(q)==Hunt::BACK; } OK(go==1); for(int i=0;i<60&&h.stuck<3;i++){ q.ms+=250; h.Step(q);} OK(h.stuck==3); q.seen=true; OK(run(250)!=Hunt::CLOSER); q.seen=false; OK(run(250)==Hunt::CLOSER);
   q.dist=10; q.speed=1; OK(run(2000)==Hunt::STOP); q.driver=false; q.feet=true; OK(run(500)==Hunt::DONE&&h.st==Hunt::OFF);
   q.dist=110; q.speed=15; Hunt::Act a=Hunt::NONE; for(int i=0;i<60&&a!=Hunt::FIND;i++) a=run(250); OK(a==Hunt::FIND); h.Found(true,q.ms); OK(run(20000)==Hunt::DONE); q.can=false; OK(!run(500));
   h.Found(true,q.ms); OK(run(250)==Hunt::DROP&&h.st==Hunt::OFF); OK(Hunt::Speed(100,40)==45&&Hunt::Speed(100,0)==24&&Hunt::Speed(10,0)==10&&Hunt::Speed(50,20)==26); }
 printf("%d verificacoes ok\n",n);
}
