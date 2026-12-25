#include <array>
#include "logic.h"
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
 den(); si.dist=300; OK(hit().act==SW_FADE); W(); OK(W().act==SW_HERE);
 den(); si.otherOk=false; hit(); W(); { SwapOut o{}; int j=0; for(;j<20&&!o.act;j++)o=W(); OK(o.act==SW_HERE&&j<14); }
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
 { GlideConfig c; float a[3]={0,0,10},b1[3]={30,0,10},f[3]={0,1,0},v[3]={0,0,0}; GlidePlan p=PlanGlide(c,a,b1,f,v,false); OK(p.pos[0]==30&&p.pos[1]<-3&&p.pos[2]>11&&p.look[2]>10.5f&&p.ms>250&&p.ms<400);
   b1[0]=500; OK(PlanGlide(c,a,b1,f,v,false).ms<=540); c.slow=1; b1[0]=0; v[1]=20; p=PlanGlide(c,a,b1,f,v,true); OK(p.ms==450&&p.look[1]>8.9f&&p.look[1]<9.1f&&p.pos[1]<2.1f); }
 OK(SwapConfig().maxDist==150.f);
 { OK(StickAsArrow(0x80,-30000)==4&&StickAsArrow(0x80,30000)==8&&StickAsArrow(0x80,9000)==0&&StickAsArrow(0,30000)==0);
   int16_t g[24]={}; OK(GameButtons(g)==0); g[19]=255; g[11]=255; OK(GameButtons(g)==0x88); g[11]=0; g[2]=-120; OK(GameButtons(g)==0x84); g[19]=0; g[13]=255; g[10]=255; OK(GameButtons(g)==0x24); }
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
 printf("%d verificacoes ok\n",n);
}
