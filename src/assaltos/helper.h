// Quem ficou la fora ajuda com a habilidade dela
#pragma once
#include "roof.h"
enum { G_BARBARA = 190, G_HELENA, G_MICHELLE, G_KATIE, G_MILLIE, G_DENISE };
static struct { int on = 1, barbaraAlarm = 10000, barbaraCall = 20000, millie = 150, car = 560, armour = 50, cover = 40000, denise = 30, helena = 50, roof = 1, far_ = 120, shots = 40; } hcfg;
struct Helper { int ref = -1, model = 0; uint32_t left = 0; Vec spot = {}; uint32_t seen = 0; bool gave = false, healed = false, carDone = false, covering = false; int gun = 0, before = 0, cop = -1, carM = -1, rate = 0, aim = 0, ammo = 0, shots = 0; uint32_t askedAt = 0, firedAt = 0, street = 0; bool freed = false, seated = false, up = false, mine = false, armed = false; int tool = 0; uint32_t called = 0, walkAt = 0; RoofPick nest; };
static Helper helper; static int askedCar, askedTool; static int getaway = -1, blip = -1; static uint32_t carAt, coverAsk;

static uint8_t* CarOf(int ref) { Pool* p = Mem<Pool*>(0xB74494); int i = ref >> 8; return ref >= 0 && p && i < p->size && p->flags[i] == (ref & 0xFF) ? p->obj + i * 0xA18 : nullptr; }
static const char* HelperName() { static const char* const n[] = {"Barbara", "Helena", "Michelle", "Katie", "Millie", "Denise"}; return helper.model ? n[helper.model - 190] : ""; }
static void FindHelper(const Vec& street) { // na rua, perto da porta por onde o jogador entrou
    helper = Helper(); Pool* p = Mem<Pool*>(0xB74490); if (!hcfg.on || !p) return;
    for (int i = 0; i < p->size; i++) {
        if (p->flags[i] & 0x80) continue;
        uint8_t* c = p->obj + i * 0x7C4; int m = ModelOf(c);
        if (m < 190 || m > 195 || Mem<uint8_t>((uintptr_t)c + 0x484) != 2 || !Alive(c) || Mem<uint8_t>((uintptr_t)c + 0x2F) || Dist(Pos(c), street) > 60.f) continue;
        helper.ref = (i << 8) | p->flags[i]; helper.model = m; helper.spot = Pos(c); return;
    }
}
static int ToolModel(int gun) { return gun == 34 ? 358 : gun == 33 ? 357 : 372; } // sniper, rifle ou TEC-9
static int ToolOf() { return helper.model != G_HELENA ? 32 : helper.nest.ok ? 34 : 33; }

// O telhado da Helena. E escolhido quando o jogador entra na loja, com o mapa da rua ainda na memoria, e so usado se houver assalto
struct GameWorld {
    int rays = 0;
    bool Top(float x, float y, float hi, float lo, float& z) {
        Vec o = {x, y, hi}; float hit[11] = {}; void* e = nullptr;
        if (!((bool (__cdecl*)(const Vec*, float, void*, void**, bool, bool, bool, bool, bool, bool, void*))0x5674E0)(&o, lo, hit, &e, true, false, false, true, false, false, nullptr)) return false;
        z = hit[2]; return true;
    }
    bool Clear(const Vec& a, const Vec& b) { return ((bool (__cdecl*)(const Vec*, const Vec*, bool, bool, bool, bool, bool, bool, bool))0x56A490)(&a, &b, true, false, false, true, false, false, false); }
    bool Road(const Vec& p) { Cmd n(0x03D3); n.F(p.x).F(p.y).F(p.z).Out(0).Out(1).Out(2).Out(3).Run(); float x = n.LocalF(0) - p.x, y = n.LocalF(1) - p.y, z = n.LocalF(2) - p.z; return x * x + y * y < 49.f && z < 2.5f && z > -2.5f; }
};
static RoofPick nest; static Vec nestDoor, nestAim;
static void LookForRoof(uint32_t now, uint8_t* ped) { // chamada uma vez, no comeco da passagem pela porta
    nest = RoofPick(); FindHelper(Pos(ped)); bool hers = helper.model == G_HELENA; helper = Helper(); if (!hcfg.roof || !hers) return;
    uintptr_t e = Mem<uintptr_t>(0x96A7D4); Vec out = Mem<Vec>(e + 0x20); float deg = Mem<float>(e + 0x2C); // onde e para que lado se sai por esta porta
    if (Dist(out, Pos(ped)) > 15.f) return;
    LARGE_INTEGER a, b, f; QueryPerformanceFrequency(&f); QueryPerformanceCounter(&a);
    GameWorld w; nest = FindRoof(w, out, deg); if (!nest.ok) { RoofRules wide; wide.minD = 62.f; wide.maxD = 84.f; nest = FindRoof(w, out, deg, wide); }
    QueryPerformanceCounter(&b); float s = deg / 57.29578f; nestDoor = Pos(ped); nestAim = {out.x - __builtin_sinf(s) * 6.f, out.y + __builtin_cosf(s) * 6.f, out.z + 1.f};
    if (nest.ok) Log("t=%u telhado: %.0f,%.0f,%.1f, altura %.0f, a %.0f m da porta, visto de %d em 6, %d raios, %d ms", now, nest.at.x, nest.at.y, nest.at.z, nest.height, nest.dist, nest.seen, w.rays, (int)((b.QuadPart - a.QuadPart) * 1000 / f.QuadPart));
    else Log("t=%u telhado: nenhum serve perto desta porta, %d raios", now, w.rays);
}
static int CoverGun(uint8_t* c) { // a que ela usa na cobertura, se ja tiver. A HeatSA da uma Uzi a todas; para a Helena, so serve rifle
    if (helper.model != G_HELENA) return GunIn(c, false);
    int w = Mem<int>((uintptr_t)c + 0x5A0 + 6 * 0x1C); return IsGun(w) && (!helper.nest.ok || w == 34) && Mem<int>((uintptr_t)c + 0x5AC + 6 * 0x1C) > 0 ? w : 0;
}
static void HelperStart(uint32_t now) {
    if (helper.model == G_HELENA && nest.ok && Dist(nestDoor, door) < 15.f) helper.nest = nest;
    if (helper.model == G_MICHELLE && ((bool (__cdecl*)(int))0x4C5AA0)(hcfg.car)) { askedCar = hcfg.car; Cmd(0x0247).I(askedCar).Run(); }
    if (helper.model == G_DENISE || helper.model == G_HELENA) { uint8_t* c = PedOf(helper.ref); if (c && !CoverGun(c)) { askedTool = ToolModel(ToolOf()); Cmd(0x0247).I(askedTool).Run(); } }
    Log("t=%u ajuda de fora: %s", now, helper.model ? HelperName() : "ninguem");
}
static const char* HelperText() {
    switch (helper.model) {
    case G_BARBARA:  return T("A ~g~Barbara~w~ segura a policia: o alarme demora mais.");
    case G_HELENA:   return helper.nest.ok ? T("A ~g~Helena~w~ sobe num telhado com a sniper.") : T("A ~g~Helena~w~ cobre a saida de longe.");
    case G_MICHELLE: return T("A ~g~Michelle~w~ vai esperar no carro de fuga.");
    case G_KATIE:    return T("A ~g~Katie~w~ espera la fora para cuidar de voce.");
    case G_MILLIE:   return T("A ~g~Millie~w~ sabe onde fica o dinheiro: rende mais.");
    case G_DENISE:   return T("A ~g~Denise~w~ segura a porta.");
    default:         return T("Saia antes do alarme.");
    }
}
static const char* HelperExit() { // junto com a sirene
    switch (helper.model) {
    case G_HELENA: if (helper.nest.ok) return T(" esta no telhado."); return T(" cobre a saida.");
    case G_DENISE: return T(" cobre a saida.");
    case G_MICHELLE: return T(" espera no carro.");
    case G_KATIE:    return T(" espera para cuidar de voce.");
    default:         return nullptr;
    }
}
static void DropCar() { if (blip >= 0) Cmd(0x0164).I(blip).Run(); if (CarOf(getaway)) Cmd(0x01C3).I(getaway).Run(); getaway = blip = -1; }
static bool InGroup(int ref) { Cmd g(0x07AF); g.I(0).Out(0).Run(); return Cmd(0x06EE).I(ref).I(g.Local(0)).Run(); }
static uint8_t* CarIn(uint8_t* p) { return InCar(p) ? Mem<uint8_t*>((uintptr_t)p + 0x58C) : nullptr; }
// Na rua mais proxima, num espaco vazio, com ela ja no banco do passageiro. last: a porta terminou, e a ultima chance; antes disso, so com a tela
// preta e com o chao da rua carregado, para ninguem ver o carro e ela aparecerem
static bool PlaceCar(uint32_t now, const Vec& me, bool last) {
    if (!Cmd(0x0248).I(askedCar).Run()) return false;
    Cmd n(0x03D3); n.F(me.x).F(me.y).F(me.z).Out(0).Out(1).Out(2).Out(3).Run(); Vec at = {n.LocalF(0), n.LocalF(1), n.LocalF(2)}; float deg = n.LocalF(3), a = deg / 57.29578f;
    if (Dist(at, me) > 70.f) { if (last) Log("t=%u carro de fuga: rua longe demais, %.0f m", now, Dist(at, me)); return last; }
    for (float d : {0.f, 7.f, -7.f, 14.f, -14.f, 21.f, -21.f}) {
        Vec v = {at.x - __builtin_sinf(a) * d, at.y + __builtin_cosf(a) * d, at.z}; if (Dist(v, me) < 5.f) continue;
        if (!last) { Cmd g(0x02CE); g.F(v.x).F(v.y).F(v.z + 2.f).Out(0).Run(); float up = g.LocalF(0) - v.z; if (up < -2.f || up > 2.f) continue; }
        if (Cmd(0x0339).F(v.x - 3).F(v.y - 3).F(v.z - 1).F(v.x + 3).F(v.y + 3).F(v.z + 3).I(0).I(1).I(1).I(0).I(0).Run()) continue;
        Cmd c(0x00A5); c.I(askedCar).F(v.x).F(v.y).F(v.z).Out(0).Run(); getaway = c.Local(0); if (!CarOf(getaway)) { getaway = -1; Log("ERRO: carro de fuga nao nasceu"); return true; }
        Cmd(0x0175).I(getaway).F(deg).Run(); Cmd(0x0918).I(getaway).I(1).Run();
        Cmd b(0x0186); b.I(getaway).Out(0).Run(); blip = b.Local(0); carAt = now;
        uint8_t* she = PedOf(helper.ref);
        if (she && Alive(she) && !InCar(she) && Cmd(0x0431).I(getaway).I(0).Run()) {
            if (InGroup(helper.ref)) Cmd(0x06C9).I(helper.ref).Run(); // no grupo, ela desceria para seguir o jogador a pe
            Cmd(0x0430).I(helper.ref).I(getaway).I(0).Run(); helper.seated = CarIn(she) == CarOf(getaway);
        }
        helper.carM = (int)Dist(v, me); Log("t=%u carro de fuga em %.0f,%.0f, a %d m, %s, Michelle %s", now, v.x, v.y, helper.carM, last ? "depois da porta" : "com a tela preta", helper.seated ? "no banco do passageiro" : "fora do carro"); return true;
    }
    if (last) Log("t=%u carro de fuga: sem espaco na rua", now);
    return last;
}
static uint8_t* NearestCop(const Vec& from, float range) {
    Pool* p = Mem<Pool*>(0xB74490); uint8_t* best = nullptr;
    for (int i = 0; p && i < p->size; i++) {
        if (p->flags[i] & 0x80) continue;
        uint8_t* c = p->obj + i * 0x7C4; if (Mem<int>((uintptr_t)c + 0x598) != 6 || !Alive(c) || Mem<uint8_t>((uintptr_t)c + 0x2F)) continue;
        float d = Dist(Pos(c), from); if (d < range) { range = d; best = c; }
    }
    return best;
}
static bool Frozen(uint8_t* c) { return Mem<uint8_t>((uintptr_t)c + 0x41) & 0x20; } // 04D7: a HeatSA prende quem espera ate o chao da rua carregar
static int AmmoOf(uint8_t* c) { int n = 0; for (int s = 2; s <= 7; s++) n += Mem<int>((uintptr_t)c + 0x5AC + s * 0x1C); return n; }
static void GoDown(uint32_t now, uint8_t* c) { // de volta a porta; sem chao na memoria ali, para a rua mais proxima dela
    GameWorld w; Vec s = helper.spot; float z; helper.up = false;
    if (!w.Top(s.x, s.y, s.z + 1.f, s.z - 4.f, z)) {
        Vec p = Pos(c); Cmd n(0x03D3); n.F(p.x).F(p.y).F(p.z).Out(0).Out(1).Out(2).Out(3).Run(); s = {n.LocalF(0), n.LocalF(1), n.LocalF(2)};
        if (Dist(s, p) > 80.f || !w.Top(s.x, s.y, s.z + 2.f, s.z - 3.f, z)) z = helper.spot.z - 1.f, s = helper.spot; // fora da memoria, a HeatSA a segura no lugar
    }
    Cmd(0x00A1).I(helper.ref).F(s.x).F(s.y).F(z).Run(); Log("t=%u Helena desceu do telhado", now);
}
static void CoverStops(uint32_t now) { // quem manda nela depois e a HeatSA, que a chama para perto do jogador
    uint8_t* c = PedOf(helper.ref); if (helper.up && c && Alive(c) && ModelOf(c) == helper.model) GoDown(now, c);
    if (helper.covering && c && Alive(c) && ModelOf(c) == helper.model) {
        if (!InGroup(helper.ref)) Cmd(0x0687).I(helper.ref).Run();
        if (helper.gave) Cmd(0x0555).I(helper.ref).I(helper.gun).Run();
        if (helper.before && helper.before != helper.gun) Cmd(0x01B9).I(helper.ref).I(helper.before).Run(); // volta a arma que estava na mao
        Cmd(0x07DD).I(helper.ref).I(helper.rate).Run(); Cmd(0x02E2).I(helper.ref).I(helper.aim).Run();
        Log("t=%u cobertura acabou, %d tiros, vida %.0f", now, helper.shots, Life(c));
    }
    helper.covering = helper.gave = false;
}
static bool Armed(uint8_t* c) { // de arma na mao assim que ele sai
    int gun = CoverGun(c); if (!helper.covering && !helper.gave) helper.before = GunIn(c, true);
    if (!gun) {
        gun = ToolOf(); int m = ToolModel(gun); if (askedTool != m) { if (askedTool) Cmd(0x0249).I(askedTool).Run(); askedTool = m; Cmd(0x0247).I(m).Run(); }
        if (!Cmd(0x0248).I(m).Run()) return false;
        Cmd(0x01B2).I(helper.ref).I(gun).I(helper.model == G_HELENA ? 40 : 200).Run(); helper.gave = true;
    }
    helper.gun = gun; if (GunIn(c, true) != gun) Cmd(0x01B9).I(helper.ref).I(gun).Run();
    return true;
}
static void CoverBegins(uint32_t now, uint8_t* c) {
    if (helper.covering) return;
    bool far_ = helper.model == G_HELENA; helper.covering = true; helper.ammo = AmmoOf(c); helper.rate = Mem<uint8_t>((uintptr_t)c + 0x719); helper.aim = Mem<uint8_t>((uintptr_t)c + 0x71A);
    Cmd(0x02E2).I(helper.ref).I(far_ ? 90 : 60).Run(); Cmd(0x07DD).I(helper.ref).I(far_ ? 60 : 90).Run();
    if (helper.up) Say(T("A ~g~Helena~w~ esta no telhado com a sniper. Ela so desce quando voce estiver longe.")); else Say(T("A ~g~%s~w~ esta segurando a policia. Fuja!"), HelperName());
    Log("t=%u %s cobre a saida, arma %d%s", now, HelperName(), helper.gun, helper.up ? ", no telhado" : "");
}
// Sobe com a tela preta, se o telhado ja estiver na memoria; last: a porta terminou, e ainda da para tentar
static void GoUp(uint32_t now, uint8_t* c, bool last) {
    GameWorld w; const Vec& p = helper.nest.at; float z; if (InCar(c) || !w.Top(p.x, p.y, p.z + 2.f, p.z - 2.f, z)) return;
    if (InGroup(helper.ref)) Cmd(0x06C9).I(helper.ref).Run();
    Cmd(0x00A1).I(helper.ref).F(p.x).F(p.y).F(z).Run(); Cmd(0x0173).I(helper.ref).F(__builtin_atan2f(p.x - nestAim.x, nestAim.y - p.y) * 57.29578f).Run(); helper.up = true;
    if (Armed(c)) Cmd(0x0667).I(helper.ref).F(nestAim.x).F(nestAim.y).F(nestAim.z).I(60000).Run();
    Log("t=%u Helena no telhado, %s", now, last ? "depois da porta" : "com a tela preta");
}
static uint8_t* CopInSight(const Vec& eye, float range) {
    Pool* p = Mem<Pool*>(0xB74490); uint8_t* best = nullptr; GameWorld w;
    for (int i = 0; p && i < p->size; i++) {
        if (p->flags[i] & 0x80) continue;
        uint8_t* c = p->obj + i * 0x7C4; if (Mem<int>((uintptr_t)c + 0x598) != 6 || !Alive(c) || Mem<uint8_t>((uintptr_t)c + 0x2F)) continue;
        float d = Dist(Pos(c), eye); if (d < range && w.Clear(eye, Pos(c))) { range = d; best = c; }
    }
    return best;
}
static void CountShots(uint32_t now, uint8_t* c) {
    int ammo = AmmoOf(c); if (ammo < helper.ammo) { if (!helper.shots) Log("t=%u %s atirou", now, HelperName()); helper.shots += helper.ammo - ammo; helper.firedAt = now; } helper.ammo = ammo;
}
static void CoverUp(uint32_t now, uint8_t* c) { // parada la em cima: so atira de onde esta, e mira a frente da loja quando nao ve policia
    if (now - coverAsk < 500 || (Frozen(c) && now - helper.left < 8000)) return;
    coverAsk = now; Vec p = Pos(c); const Vec& n = helper.nest.at; float x = p.x - n.x, y = p.y - n.y;
    if (p.z < n.z - 1.f) { helper.up = false; Log("t=%u Helena caiu do telhado", now); return; } // segue cobrindo do chao
    if (!Armed(c)) return;
    CoverBegins(now, c); CountShots(now, c);
    if (x * x + y * y <= 2.25f) helper.walkAt = 0; else if (!helper.walkAt) helper.walkAt = now; else if (now - helper.walkAt > 8000) { helper.nest.at = {p.x, p.y, p.z - 1.f}; helper.walkAt = 0; return; } // nao conseguiu voltar: vale o lugar em que esta
    if (helper.walkAt) { if (TaskStatus(helper.ref, 0x05D3) == 7) Cmd(0x05D3).I(helper.ref).F(n.x).F(n.y).F(n.z + 1.f).I(4).I(3000).Run(); helper.cop = -1; return; }
    Vec eye = {p.x, p.y, p.z + .6f}; GameWorld w; uint8_t* cop = PedOf(helper.cop);
    if (!cop || !Alive(cop) || Dist(Pos(cop), p) > 110.f || !w.Clear(eye, Pos(cop))) cop = CopInSight(eye, 100.f);
    if (!cop) { helper.cop = -1; if (TaskStatus(helper.ref, 0x0667) == 7) Cmd(0x0667).I(helper.ref).F(nestAim.x).F(nestAim.y).F(nestAim.z).I(60000).Run(); return; }
    int ref = PedRef(cop); if (ref == helper.cop && TaskStatus(helper.ref, 0x074D) != 7) return;
    helper.cop = ref; Cmd(0x074D).I(helper.ref).I(ref).I(4000).Run();
    Log("t=%u Helena do telhado contra policial a %.0f m, vida dele %.0f, tiros %d", now, Dist(Pos(cop), p), Life(cop), helper.shots);
}
static void Cover(uint32_t now, uint8_t* c) {
    if (now - coverAsk < 500 || (Frozen(c) && now - helper.left < 8000)) return;
    coverAsk = now; bool far_ = helper.model == G_HELENA;
    if (!Armed(c)) return;
    CoverBegins(now, c); CountShots(now, c);
    uint8_t* cop = PedOf(helper.cop); float range = (float)(far_ ? hcfg.helena : hcfg.denise);
    if (!cop || !Alive(cop) || Dist(Pos(cop), Pos(c)) > range * 1.3f) { cop = NearestCop(Pos(c), range); helper.cop = -1; }
    if (!cop) return;
    int ref = PedRef(cop); bool fresh = ref != helper.cop, chase = TaskStatus(helper.ref, 0x05E2) != 7, shoot = TaskStatus(helper.ref, 0x074D) != 7;
    if (fresh) { helper.cop = ref; helper.askedAt = helper.firedAt = now; }
    // 05E2 procura posicao e atira. Se em 2,5 s nenhum tiro saiu, 074D atira de onde ela esta
    if (!fresh && !shoot && (int32_t)(now - helper.firedAt) > 2500) { Cmd(0x074D).I(helper.ref).I(ref).I(4000).Run(); helper.askedAt = now; helper.firedAt = now + 6000; Log("t=%u %s nao atirou, ordem direta", now, HelperName()); } // 4 s atirando, e depois tenta 05E2 de novo
    else if (fresh || (!chase && !shoot && now - helper.askedAt > 1000)) { Cmd(0x05E2).I(helper.ref).I(ref).Run(); helper.askedAt = now; }
    else return;
    Log("t=%u %s contra policial a %.0f m, vida dele %.0f, tiros %d", now, HelperName(), Dist(Pos(cop), Pos(c)), Life(cop), helper.shots);
}
static void EndHelp(uint32_t now) {
    CoverStops(now); if (askedCar) Cmd(0x0249).I(askedCar).Run(); if (askedTool) Cmd(0x0249).I(askedTool).Run();
    askedCar = askedTool = 0; helper = Helper();
}
// Com o jogador la dentro, algo do jogo pode tirar a namorada do lugar. Anota onde ela foi parar e, na saida, devolve ao ponto em que esperava
static void HelperWatch(uint32_t now) {
    uint8_t* c = PedOf(helper.ref); if (!helper.model || now - helper.seen < 3000) return;
    helper.seen = now;
    if (!c) { Log("t=%u %s nao esta mais na rua", now, HelperName()); return; }
    Vec p = Pos(c); if (Dist(p, helper.spot) > 5.f) Log("t=%u %s saiu do lugar: %.0f m, em %.0f,%.0f,%.0f, no carro %d, vida %.0f", now, HelperName(), Dist(p, helper.spot), p.x, p.y, p.z, InCar(c), Life(c));
}
static void HelperBack(uint32_t now) {
    uint8_t* c = PedOf(helper.ref); if (!c || !Alive(c) || Dist(Pos(c), helper.spot) < 15.f) return;
    const Vec& s = helper.spot; Cmd(InCar(c) ? 0x0362 : 0x00A1).I(helper.ref).F(s.x).F(s.y).F(s.z - 1.f).Run(); // o jogo soma 1 metro
    Log("t=%u %s voltou para a porta", now, HelperName());
}
// A troca de personagem da HeatSA apaga a Helena e poe o jogador no lugar dela, so com uma Uzi. No telhado, ele recebe a sniper.
// Na volta a HeatSA devolve as armas do CJ e cria outra Helena onde o jogador estava: ela retoma a cobertura
static bool OnRoof(const Vec& p) { const Vec& n = helper.nest.at; float x = p.x - n.x, y = p.y - n.y; return x * x + y * y < 625.f && p.z > n.z - .5f && p.z < n.z + 3.f; }
static bool PlayerIsHer(uint32_t now, uint8_t* ped) { // verdadeiro enquanto o jogador for ela
    if (!helper.mine) {
        if (!helper.up || PedOf(helper.ref) || ModelOf(ped) != helper.model || !OnRoof(Pos(ped))) return false;
        helper.mine = true; helper.armed = helper.covering = helper.gave = false; helper.cop = -1; Log("t=%u jogador no lugar da Helena, no telhado", now);
    }
    if (ModelOf(ped) == helper.model) {
        if (helper.armed) return true;
        int m = ToolModel(34), me = PedRef(ped); if (askedTool != m) { if (askedTool) Cmd(0x0249).I(askedTool).Run(); askedTool = m; Cmd(0x0247).I(m).Run(); }
        if (!Cmd(0x0248).I(m).Run()) return true;
        Cmd(0x01B2).I(me).I(34).I(hcfg.shots).Run(); Cmd(0x01B9).I(me).I(34).Run(); helper.armed = true; Log("t=%u jogador recebeu a sniper, %d balas", now, hcfg.shots); return true;
    }
    helper.mine = false; Pool* p = Mem<Pool*>(0xB74490); helper.ref = -1;
    for (int i = 0; p && i < p->size; i++) {
        if (p->flags[i] & 0x80) continue;
        uint8_t* c = p->obj + i * 0x7C4; if (c == ped || ModelOf(c) != helper.model || Mem<uint8_t>((uintptr_t)c + 0x484) != 2 || !Alive(c) || InCar(c) || !OnRoof(Pos(c))) continue;
        helper.ref = (i << 8) | p->flags[i]; if (InGroup(helper.ref)) Cmd(0x06C9).I(helper.ref).Run(); // a HeatSA a cria ja no grupo
        helper.street = now; helper.called = 0; coverAsk = 0; Log("t=%u Helena de volta a cobertura", now); return false;
    }
    helper.up = false; Log("t=%u jogador voltou ao CJ, Helena fora do telhado", now); return false;
}
static void HelperTick(uint32_t now, uint8_t* ped, bool playing, bool mission, bool chased) { // chased: com estrelas ou com a ligacao a caminho
    if (getaway >= 0) {
        uint8_t* car = CarOf(getaway); bool in = car && InCar(ped) && Mem<uint8_t*>((uintptr_t)ped + 0x58C) == car;
        if (!car || in || mission || now - carAt > 180000 || Dist(Pos(car), Pos(ped)) > 250.f) { if (in) Log("t=%u jogador entrou no carro de fuga", now); DropCar(); }
    }
    if (!helper.left) return;
    if (helper.model == G_HELENA && playing && !mission && PlayerIsHer(now, ped)) return;
    if (helper.model == G_MICHELLE && askedCar && !helper.carDone && !InCar(ped) && !mission && !Mem<int>(0xB72914)) { // B6FC24: quanto a tela esta escura
        bool door_ = Mem<void*>(0x96A7D4); if (!door_ || Mem<float>(0xB6FC24) >= 254.f) helper.carDone = PlaceCar(now, door_ ? door : Pos(ped), !door_);
    }
    uint8_t* c = PedOf(helper.ref); uint32_t t = now - helper.left; bool guard = helper.model == G_DENISE || helper.model == G_HELENA, over = !playing || mission || (!helper.up && t > (uint32_t)hcfg.cover);
    if (helper.nest.ok && !helper.up && c && Alive(c) && !Mem<int>(0xB72914) && !helper.covering && (!helper.street || now - helper.street < 3000)) { bool door_ = Mem<void*>(0x96A7D4); if (!door_ || Mem<float>(0xB6FC24) >= 254.f) GoUp(now, c, !door_); }
    if (guard && (!c || !Alive(c) || ModelOf(c) != helper.model)) over = true; // caiu, ou o jogador trocou de personagem
    if (helper.up && helper.street && !over) { // la em cima, so sai com ele longe, ou chamada por ele: ai espera um instante para nao sumir na frente dele
        if (Mem<int>(0xB72914) || Dist(Pos(c), Pos(ped)) > (float)hcfg.far_) over = true;
        else if (now - helper.street > 1000 && InGroup(helper.ref)) { if (!helper.called) helper.called = now; over = now - helper.called > 1200 || !Cmd(0x02CB).I(helper.ref).Run(); }
    } else
    if (guard && c && helper.street && ((!chased && now - helper.street > 3000) || Dist(Pos(c), Pos(ped)) > 60.f || (now - helper.street > 1000 && InGroup(helper.ref)))) over = true; // sem policia, longe, ou chamada pelo jogador
    // street: so mede a distancia depois da porta. Com a tela preta, o jogador ainda esta nas coordenadas da loja
    if (helper.seated) { // espera sentada ate ele entrar. Se ela desceu ou o carro acabou, a HeatSA cuida dela
        uint8_t* car = c ? CarIn(c) : nullptr; const char* why = !playing || mission ? "missao" : !c || !Alive(c) || !car ? "ela saiu do carro" : CarIn(ped) == car ? "ele entrou" : helper.street && Dist(Pos(car), Pos(ped)) > 80.f ? "ele foi embora" : t > 90000 ? "demorou" : nullptr;
        over = why; if (why) Log("t=%u Michelle parou de esperar: %s", now, why); else if (InGroup(helper.ref)) Cmd(0x06C9).I(helper.ref).Run();
    }
    if (!over && !Mem<void*>(0x96A7D4)) { // a porta ja terminou de passar
        if (!helper.street) helper.street = now ? now : 1;
        if (!guard && now - helper.street > 1000 && !helper.seated && (helper.model != G_MICHELLE || helper.carDone || now - helper.street > 5000)) helper.freed = true; // ja fez a parte dela na rua
        if (helper.carM >= 0) { // com a tela ja clara
            if (helper.seated) Say(T("A ~g~Michelle~w~ espera no carro ligado, a %d metros. Siga a marca no mapa."), helper.carM); else Say(T("A ~g~Michelle~w~ deixou um carro ligado na rua, a %d metros. Siga a marca no mapa."), helper.carM);
            helper.carM = -1;
        }
        if (helper.model == G_KATIE && !helper.healed && c && Alive(c) && Dist(Pos(c), Pos(ped)) < 5.f) {
            float& hp = Mem<float>((uintptr_t)ped + 0x540); float top = Mem<float>((uintptr_t)ped + 0x544); if (top > hp) hp = top;
            if (hcfg.armour) Cmd(0x035F).I(PedRef(ped)).I(hcfg.armour).Run();
            helper.healed = true; Say(T("A ~g~Katie~w~ cuidou dos ferimentos e trouxe um colete.")); Log("t=%u Katie curou, vida %.0f", now, hp);
        }
        if (guard && c && Alive(c) && !InCar(c) && !over) { if (helper.up) { if (!helper.called) CoverUp(now, c); } else if (!helper.nest.ok || helper.covering || now - helper.street >= 3000) Cover(now, c); }
    }
    if (over) EndHelp(now);
}
static void ForgetHelper() { helper = Helper(); askedCar = askedTool = 0; getaway = blip = -1; coverAsk = carAt = 0; }
