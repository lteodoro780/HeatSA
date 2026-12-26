// Como o parceiro acompanha o jogador na rua: correr, escalar muros, dar a volta e ir atras de carro. As decisoes ficam em Detour e Hunt (logic.h)
static float MetersPerSecond(uint8_t* c); static bool FreeLine(const Vec& a, const Vec& b); static float Flat(const Vec& a, const Vec& b);
static Vec roundAt; static int huntCar = -1; static uint32_t stillAt; static Vec stillPos;

// O mod de assaltos manda nela durante o assalto; sem ele, vale a ordem de atirar (05E2) ou de mirar (0635) dada por outro script
static bool Ruled(int h) {
    if (HeistRules() == h) return true;
    for (int op : {0x05E2, 0x0635}) { Cmd s(0x062E); s.I(h).I(op).Out(0).Run(); int v = s.Get<int>(0); if (v == 0 || v == 1) return true; }
    return false;
}
// A partir de quantos metros ela larga o grupo e vem correndo. No grupo, o jogo a deixa para tras quando ha tiroteio ou o jogador dispara
static float Rush(uint32_t now, uint8_t* ped, uint8_t* c, float dist, int stars) {
    if (!chaseOn) return 40.f;
    Vec p = Pos(c); if (Dist(p, stillPos) > .8f || dist < 9.f || !stillAt) { stillPos = p; stillAt = now ? now : 1; }
    if (CarOf(ped)) return 40.f; // o jogo manda ela entrar no carro
    if (now - stillAt > 2500) return 9.f; // parada, longe do jogador
    return stars || MetersPerSecond(ped) > 5.5f ? 12.f : 25.f;
}
// 05D9 vem correndo; de longe ou com a policia atras, a mesma tarefa passa para a corrida mais rapida
static void Sprint(uint8_t* c) {
    uint8_t* mind = Mem<uint8_t*>((uintptr_t)c + 0x47C), *t = mind ? Mem<uint8_t*>((uintptr_t)mind + 4 + 3 * 4) : nullptr;
    if (t && Mem<uint32_t>((uintptr_t)t) == 0x859DF8) Mem<int>((uintptr_t)t + 0x44) = 7;
}
static bool GroundAt(const Vec& v, float down) { Vec low = {v.x, v.y, v.z - down}; return !LineOfSightClear(&v, &low, true, false, false, true, false, false, false); }
// O teste do proprio jogo: ha uma borda ao alcance das maos, logo a frente? E do outro lado precisa haver chao, para ela nao cair de um viaduto
static bool CanClimb(uint8_t* c) {
    Vec top = {}; float angle = 0; int surface = 0;
    if (!((void* (__cdecl*)(uint8_t*, Vec*, float*, int*, bool))0x6803A0)(c, &top, &angle, &surface, true)) return false;
    Vec me = Pos(c); float a = Mem<float>((uintptr_t)c + 0x558);
    for (float d : {1.2f, 2.f}) { Vec v = {me.x - std::sin(a) * d, me.y + std::cos(a) * d, top.z + 1.2f}; if (GroundAt(v, 6.f)) return true; }
    return false;
}
// Um ponto ao lado, ao alcance, de onde se ve o jogador; sem nenhum, o que mais se aproxima
static bool RoundPoint(const Vec& it, const Vec& goal, int tries, Vec& out) {
    float a = std::atan2(goal.y - it.y, goal.x - it.x), best = 1e9f, side = tries & 1 ? 1.f : -1.f; bool found = false;
    for (float turn : {.7f, 1.2f, 1.7f, 2.3f}) for (float s : {side, -side}) {
        float x = std::cos(a + turn * s), y = std::sin(a + turn * s), z = it.z;
        for (float d = 1.5f; d <= 12.f; d += 1.5f) {
            Cmd g(0x02CE); g.F(it.x + x * d).F(it.y + y * d).F(z + .5f).Out(0).Run(); float ground = g.Get<float>(0) + 1.f;
            if (std::fabs(ground - z) > .8f) break;
            z = ground; Vec to = {it.x + x * d, it.y + y * d, z}; if (!FreeLine({it.x, it.y, it.z + .2f}, {to.x, to.y, to.z + .2f})) break;
            if (d < 2.9f) continue;
            float cost = d + Dist(to, goal) + (FreeLine({to.x, to.y, to.z + .2f}, {goal.x, goal.y, goal.z + .2f}) ? 0 : 60.f);
            if (cost < best) { best = cost; out = to; found = true; }
        }
    }
    return found;
}
static int frozen = -1; static void HoldStill(int h, bool on);
// As tarefas em curso, da mais urgente para a menos: "1:tarefa>tarefa". A ordem do mod fica na vaga 3
static void Tasks(uint8_t* c, char* out, size_t size) {
    uint8_t* mind = Mem<uint8_t*>((uintptr_t)c + 0x47C); size_t n = 0; out[0] = 0;
    for (int slot = 0; mind && slot < 5; slot++) {
        void* t = Mem<void*>((uintptr_t)mind + 4 + slot * 4);
        for (int deep = 0; t && deep < 4 && n + 12 < size; deep++) {
            uintptr_t vt = Mem<uintptr_t>((uintptr_t)t); if (vt < 0x858000 || vt > 0x880000) break;
            int id = ((int (__thiscall*)(void*))Mem<uintptr_t>(vt + 0x10))(t);
            n += deep ? snprintf(out + n, size - n, ">%d", id) : snprintf(out + n, size - n, " %d:%d", slot, id);
            t = ((void* (__thiscall*)(void*))Mem<uintptr_t>(vt + 0x08))(t);
        }
    }
}
// Pedestres comuns encostados nela saem do caminho andando; devolve quantos ha em volta
static int MakeWay(uint8_t* c) {
    Pool* p = Mem<Pool*>(0xB74490); Vec it = Pos(c); int n = 0;
    for (int i = 0; p && i < p->size && n < 6; i++) {
        if (p->flags[i] & 0x80) continue;
        uint8_t* o = p->obj + i * 0x7C4; if (o == c || Mem<int>((uintptr_t)o + 0x598) == 6 || !Bystander(o)) continue;
        Vec at = Pos(o); float d = Flat(at, it); if (d > 2.5f || std::fabs(at.z - it.z) > 2.f) continue;
        n++; if (Doing(o, 1000)) continue; // brigando
        float x = d > .1f ? (at.x - it.x) / d : 1.f, y = d > .1f ? (at.y - it.y) / d : 0.f; Vec to = {at.x + x * 4.f, at.y + y * 4.f, at.z}; if (!FreeLine(at, to)) continue;
        Cmd(0x05D3).I((i << 8) | p->flags[i]).F(to.x).F(to.y).F(to.z).I(4).I(3000).Run();
    }
    return n;
}
static void TickDetour(uint32_t now, uint8_t* ped, int h, uint8_t* c, bool coming, float dist, int stars) {
    if (!chaseOn) return;
    coming = coming && frozen < 0;
    if (coming && (stars || dist > 15.f)) Sprint(c);
    Vec it = Pos(c), goal = Pos(CarOf(ped) ? CarOf(ped) : ped);
    switch (detour.Step(now, coming, Doing(c, 211), it.x, it.y, Flat(it, roundAt), goal.x, goal.y)) {
    case Detour::AGAIN: fetch_.at = now; Cmd(0x05D9).I(h).I(PedRef(ped)).I(20000).F(fetch_.asked && !CarOf(ped) ? 2 : 6).Run(); break;
    case Detour::TRY: {
        const char* how = "nada";
        if (detour.Jammed() && OnFeet(c)) {
            char what[160]; Tasks(c, what, sizeof what); int around = MakeWay(c); Cmd(0x0792).I(h).Run(); // solta a tarefa que segura ela; a ordem nova vem logo abaixo
            Log("t=%u nem um passo em %d ordens: %d pedestres em volta, tarefas%s", now, detour.still, around, what);
        }
        if (detour.tries <= 2 && OnFeet(c) && CanClimb(c)) { Cmd(0x078F).I(h).I(1).Run(); detour.Begin(Detour::CLIMB, now); how = "escala"; }
        else if (detour.tries <= 4 && dist < 45.f && RoundPoint(it, goal, detour.tries, roundAt)) { Cmd(0x05D3).I(h).F(roundAt.x).F(roundAt.y).F(roundAt.z).I(6).I(6000).Run(); detour.Begin(Detour::ROUND, now); how = "da a volta"; }
        else { Cmd(0x05F5).I(h).F(goal.x).F(goal.y).F(goal.z).I(6).I(dist > 45.f ? 20000 : 9000).Run(); detour.Begin(Detour::NODES, now); how = "vai pelas calcadas"; }
        Log("t=%u obstaculo %d, a %.0f m do jogador, em %.0f,%.0f,%.0f: %s", now, detour.tries, dist, it.x, it.y, it.z, how); break; }
    default: break;
    }
}

// De carro atras do jogador
static bool GoodCar(uint8_t* v, uint8_t* mine) {
    uintptr_t a = (uintptr_t)v; int type = Mem<int>(a + 0x594), model = Mem<uint16_t>(a + 0x22), by = Mem<uint8_t>(a + 0x4A4);
    if (v == mine || type != 0 || (by != 1 && by != 3) || Wrecked(v) || Mem<float>(a + 0x4C0) < 450.f || Mem<int>(a + 0x4F8) > 1 || MetersPerSecond(v) > 4.f) return false; // so do transito ou estacionado, nunca de missao
    for (int m : {407, 416, 427, 432, 441, 443, 464, 486, 490, 523, 524, 528, 530, 532, 544, 564, 594, 596, 597, 598, 599, 601}) if (model == m) return false; // policia, socorro, tanque, trator e de brinquedo
    return Mem<float>(Mem<uintptr_t>(a + 0x14) + 0x28) > .7f; // de rodas para baixo
}
static int FindCar(const Vec& it, uint8_t* mine) {
    Pool* p = Mem<Pool*>(0xB74494); float best = 35.f; int ref = -1;
    for (int i = 0; p && i < p->size; i++) {
        if (p->flags[i] & 0x80) continue;
        uint8_t* v = p->obj + i * 0xA18; if (!GoodCar(v, mine)) continue;
        Vec at = Pos(v); float d = Dist(at, it) + (Mem<uint8_t*>((uintptr_t)v + 0x460) ? 10.f : 0); // de preferencia vazio
        if (d < best && std::fabs(at.z - it.z) < 4.f) { best = d; ref = (i << 8) | p->flags[i]; }
    }
    return ref;
}
// Numa rua perto do jogador, fora da tela e sem nada em cima. De preferencia do lado de onde ela viria; com ele dirigindo, atras dele
static bool RoadNear(uint8_t* who, const Vec& from, bool driving, Vec& out, float& deg) {
    Vec me = Pos(who), f = Mem<Vec>(Mem<uintptr_t>((uintptr_t)who + 0x14) + 0x10);
    float back = std::atan2(-f.y, -f.x), hers = std::atan2(from.y - me.y, from.x - me.x), first = driving ? back : hers, second = driving ? hers : back;
    for (float a : {first, second, first + 1.f, first - 1.f}) for (float d : {120.f, 95.f, 70.f}) {
        Cmd n(0x03D3); n.F(me.x + std::cos(a) * d).F(me.y + std::sin(a) * d).F(me.z).Out(0).Out(1).Out(2).Out(3).Run(); Vec at = {n.Get<float>(0), n.Get<float>(1), n.Get<float>(2)}; float away = Dist(at, me);
        if (away < 45.f || away > 150.f || Cmd(0x00C2).F(at.x).F(at.y).F(at.z).F(5).Run()) continue;
        if (Cmd(0x0339).F(at.x - 4).F(at.y - 4).F(at.z - 1).F(at.x + 4).F(at.y + 4).F(at.z + 3).I(0).I(1).I(1).I(0).I(0).Run()) continue;
        out = at; deg = n.Get<float>(3); return true;
    }
    return false;
}
static bool huntHers; // o carro em que ela ja estava ao volante, depois de uma troca de personagem: nao mexer no dono
static void HuntDrop() { // o carro volta a ser do transito
    if (CarOfRef(huntCar) && !huntHers) Cmd(0x01C3).I(huntCar).Run();
    huntCar = -1; huntHers = false; hunt.Reset();
}
// Ao volante de outro carro e longe: vai dirigindo ate o jogador, em vez de descer
static bool DrivesAfter(uint8_t* c, uint8_t* mine, float dist) {
    uint8_t* its = CarOf(c); return chaseOn && chaseCar && its && its != mine && dist >= 25.f && Mem<uint8_t*>((uintptr_t)its + 0x460) == c && Mem<int>((uintptr_t)its + 0x594) == 0 && !Wrecked(its);
}
static void TickHunt(uint32_t now, uint8_t* ped, int h, uint8_t* c, bool can, float dist) {
    if (!chaseCar || !chaseOn) return;
    uint8_t *mine = CarOf(ped), *its = CarOf(c), *v = CarOfRef(huntCar); static uint32_t none; HuntInput in = {};
    in.ms = now; in.can = can && !AreaOf(ped) && !(mine && its == mine) && !(hunt.st >= Hunt::DRIVE && !v); in.feet = !its && OnFeet(c); in.driver = its && its == v && Mem<uint8_t*>((uintptr_t)its + 0x460) == c;
    if (hunt.st == Hunt::OFF && its) { // ja esta ao volante de um carro so dela: vai atras com ele, em vez de descer
        if (!in.can || !DrivesAfter(c, mine, dist)) return;
        huntCar = VehicleRef(its); huntHers = true; Cmd(0x06C9).I(h).Run(); fetch_.Reset(); hunt.Found(true, now); in.driver = true; v = its; Log("t=%u parceiro a %.0f m segue no carro em que esta", now, dist);
    }
    Vec p = Pos(mine ? mine : ped), it = Pos(its ? its : c); in.player = mine != nullptr; in.dist = dist; in.speed = MetersPerSecond(mine ? mine : ped); in.x = it.x; in.y = it.y; in.px = p.x; in.py = p.y;
    in.seen = Cmd(0x00C2).F(it.x).F(it.y).F(it.z).F(4).Run() && dist < 150.f;
    in.gone = dist > 150.f && !GroundAt(it, 4.f); if (hunt.st == Hunt::OFF && dist < 100.f) none = 0;
    switch (hunt.Step(in)) {
    case Hunt::FIND: {
        int car = FindCar(it, mine);
        if (car >= 0) { huntCar = car; Cmd(0x0763).I(car).Run(); Cmd(0x06C9).I(h).Run(); fetch_.Reset(); detour.Reset(); Cmd(0x05CB).I(h).I(car).I(13000).Run(); Vec a = Pos(CarOfRef(car));
            Log("t=%u parceiro a %.0f m pega um carro, modelo %d, a %.0f m dele", now, dist, Mem<uint16_t>((uintptr_t)CarOfRef(car) + 0x22), Dist(a, it)); hunt.Found(true, now); none = 0; break; }
        hunt.Found(false, now); if (!none) none = now ? now : 1;
        Vec at; float deg; if (now - none < (dist > 150.f ? 2500u : 6000u) || dist < 95.f || in.seen || !RoadNear(mine ? mine : ped, it, mine != nullptr, at, deg)) break; // nenhum por perto (a mais de 170 m o jogo apaga os do transito): arranja um fora da vista do jogador
        Cmd m(0x09B2); m.I(1).Out(0).Out(1).Run(); int model = m.Get<int>(0); if (model < 400 || model > 611 || !Loaded(model)) break;
        Cmd n(0x00A5); n.I(model).F(at.x).F(at.y).F(at.z).Out(0).Run(); huntCar = n.Get<int>(0); if (!CarOfRef(huntCar)) { huntCar = -1; break; }
        Cmd(0x0175).I(huntCar).F(deg).Run(); Cmd(0x06C9).I(h).Run(); fetch_.Reset(); detour.Reset(); if (frozen == h) HoldStill(h, false); Cmd(0x036A).I(h).I(huntCar).Run(); hunt.Found(true, now); none = 0;
        Log("t=%u parceiro a %.0f m aparece de carro, modelo %d, a %.0f m", now, dist, model, Dist(at, p)); break; }
    case Hunt::GO: { float s = Hunt::Speed(dist, in.speed); Cmd(0x05D1).I(h).I(huntCar).F(p.x).F(p.y).F(p.z).F(s).I(0).I(0).I(2).Run();
        static uint32_t told; if (now - told > 5000) { told = now; Log("t=%u parceiro dirige atras: a %.0f m, a %.0f, jogador a %.0f", now, dist, MetersPerSecond(its), in.speed); } break; }
    case Hunt::BACK: Cmd(0x06C7).I(h).I(huntCar).I(hunt.stuck & 1 ? 13 : 14).I(1800).Run(); Log("t=%u parceiro de re, %d", now, hunt.stuck); break;
    case Hunt::CLOSER: { Vec at; float deg; if (!v || !RoadNear(mine ? mine : ped, it, mine != nullptr, at, deg)) break;
        Cmd(0x00AB).I(huntCar).F(at.x).F(at.y).F(at.z).Run(); Cmd(0x0175).I(huntCar).F(deg).Run(); Log("t=%u carro do parceiro trazido para %.0f m", now, Dist(at, p)); break; }
    case Hunt::STOP: Cmd(0x0633).I(h).Run(); Log("t=%u parceiro alcancou, a %.0f m, e desce", now, dist); break;
    case Hunt::DONE: Log("t=%u parceiro largou o carro, a %.0f m", now, dist); HuntDrop(); if (!CarOf(c)) Cmd(0x0687).I(h).Run(); break;
    case Hunt::DROP: Log("t=%u perseguicao de carro interrompida", now); if (its && its == v && its != mine && !stay.st && !swap_.Active()) Cmd(0x0633).I(h).Run(); HuntDrop(); break;
    default: break;
    }
}
