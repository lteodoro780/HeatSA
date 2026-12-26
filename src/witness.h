// Testemunhas: quem ve um crime sem policia por perto foge, liga, e so entao vem a estrela
static WitnessConfig witCfg;
struct SeenCrime { int type; uint32_t id; Vec at; bool care; };
static struct Witnesses {
    static const int MAX = 3;
    Witness w[MAX]; float hp[MAX]; Vec pos[MAX]; uint32_t lookAt[MAX], fleeAt[MAX]; bool phone[MAX], near_[MAX];
    CrimeList crimes; SeenCrime queue[16]; int waiting; int quiet[16], quietN; uint32_t last, said; uint8_t* ped; bool asked;
    void Reset() { for (auto& i : w) i = Witness(); crimes.Reset(); waiting = 0; for (int& i : quiet) i = -1; quietN = 0; }
    int Count() const { int n = 0; for (auto& i : w) n += i.st != Witness::FREE; return n; }
} wit;
static uintptr_t prevCrime; static int lastPartner;
static const int PHONE_MODEL = 330;

// So passa por aqui o crime que nenhum policial perto viu; os outros continuam valendo na hora
static bool __attribute__((thiscall)) OnCrime(void* wanted, int type, uint32_t id, const Vec* at, bool done, bool care) {
    if (wanted == FindPlayerWanted(-1) && !done && KindOf(type) != CRIME_PASS && wit.waiting < 16) { wit.queue[wit.waiting++] = {type, id, *at, care}; return false; }
    return ((bool (__thiscall*)(void*, int, uint32_t, const Vec*, bool, bool))prevCrime)(wanted, type, id, at, done, care);
}
static void ToGame(int type, uint32_t id, const Vec& at, bool care) {
    ((bool (__thiscall*)(void*, int, uint32_t, const Vec*, bool, bool))prevCrime)(FindPlayerWanted(-1), type, id, &at, false, care);
}
static bool IsPed(uint8_t* c) {
    Pool* p = Mem<Pool*>(0xB74490); if (!p || c < p->obj) return false;
    size_t o = c - p->obj; return o % 0x7C4 == 0 && o / 0x7C4 < (size_t)p->size && !(p->flags[o / 0x7C4] & 0x80);
}
// Gente comum da rua, a pe e viva. Personagens de missao, policia, gangues e quem esta com o jogador ficam de fora
static bool CanTell(uint8_t* c) {
    uintptr_t a = (uintptr_t)c; int type = Mem<int>(a + 0x598), st = Mem<int>(a + 0x530);
    if (type != 4 && type != 5 && type != 18 && type != 19 && type != 22) return false;
    return Mem<uint8_t>(a + 0x484) == 1 && Life(c) > 0.f && st != 54 && st != 55 && !CarOf(c) && Mem<void*>(a + 0x14);
}
static bool Sees(uint8_t* c, uint8_t* player, bool turned) { // turned: basta nao ter parede no meio
    Vec me = Pos(player), e = Pos(c); me.z += .6f; e.z += .7f;
    float d = Dist(e, me); if (d > witCfg.range) return false;
    uintptr_t m = (uintptr_t)Mem<uint8_t*>((uintptr_t)c + 0x14); float dx = me.x - e.x, dy = me.y - e.y;
    if (!turned && d > 3.f && dx * Mem<float>(m + 0x10) + dy * Mem<float>(m + 0x14) < .4f * d) return false;
    return LineOfSightClear(&e, &me, true, false, false, false, false, true, false);
}
static void Remember(Saw& s, uint8_t* player, float d) { // o que da para ver desta distancia; o que ja viu fica
    const Config& c = heat.cfg; uint32_t sig[CLUES]; ReadLook(player, sig); if (swap_.Active()) sig[CLOTHES] = sig[FACE] = Model();
    uint8_t* car = CarOf(player);
    for (int i = 0; i < CLUES; i++) if (sig[i] && d <= (i == CLOTHES ? witCfg.range : c.clueRange[i]) && !(car && (i == WEAPON || d > c.inCarRange))) s.sig[i] = sig[i];
    if (car) { uintptr_t v = (uintptr_t)car; Vec p = Pos(car); s.carRef = VehicleRef(car); s.carModel = Mem<uint16_t>(v + 0x22); s.c1 = Mem<uint8_t>(v + 0x434); s.c2 = Mem<uint8_t>(v + 0x435); s.carX = p.x; s.carY = p.y; }
    if (lastPartner) s.partner = lastPartner;
}
static void RunAway(int i, uint8_t* player) { Cmd(0x05DD).I(wit.w[i].ref).I(PedRef(player)).F(60.f).I(60000).Run(); wit.near_[i] = true; }
static void HangUp(int i) { if (wit.phone[i] && PedOf(wit.w[i].ref)) Cmd(0x0729).I(wit.w[i].ref).I(0).Run(); wit.phone[i] = false; }

// Procura quem viu: a propria vitima, se ficou viva, e quem olhava para o jogador. Devolve quais testemunhas viram
static int Look(uint8_t* player, uint8_t* victim, uint32_t now, bool recruit, int skip = -1) {
    Pool* p = Mem<Pool*>(0xB74490); int seen = 0, rays = 0; if (!p) return 0;
    struct { uint8_t* c; float d; } best[8]; int n = 0; Vec me = Pos(player);
    for (int i = 0; i < p->size; i++) {
        if (p->flags[i] & 0x80) continue;
        uint8_t* c = p->obj + i * 0x7C4; if (c == player || !CanTell(c)) continue;
        int ref = PedRef(c); if (ref == skip) continue;
        bool shut = false; for (int q : wit.quiet) shut = shut || q == ref; if (shut) continue;
        float d = Dist(Pos(c), me); if (d > witCfg.range) continue;
        if (n == 8 && best[7].d <= d) continue; // os 8 mais perto, em ordem
        int k = n < 8 ? n++ : 7;
        for (; k > 0 && best[k - 1].d > d; k--) best[k] = best[k - 1];
        best[k] = {c, d};
    }
    for (int k = 0; k < n && rays < 8; k++) {
        uint8_t* c = best[k].c; int ref = PedRef(c), at = -1, room = -1, busy = 0;
        for (int i = 0; i < Witnesses::MAX; i++) { if (wit.w[i].st) { busy++; if (wit.w[i].ref == ref) at = i; } else if (room < 0) room = i; }
        if (at < 0 && recruit && (room < 0 || busy >= witCfg.most)) continue;
        rays++; if (!Sees(c, player, c == victim)) continue;
        if (!recruit) return 1; // so interessa saber se alguem viu
        if (at < 0) {
            at = room; Witness& w = wit.w[at]; w = Witness(); w.st = Witness::FLEE; w.ref = ref; w.saw.carRef = w.saw.carModel = -1;
            wit.hp[at] = Life(c); wit.pos[at] = Pos(c); wit.phone[at] = false; wit.lookAt[at] = wit.fleeAt[at] = now;
            Cmd(0x0247).I(PHONE_MODEL).Run(); RunAway(at, player);
            Log("t=%u testemunha %d: viu a %.0f m%s", now, at, best[k].d, c == victim ? ", e a vitima" : "");
        }
        Remember(wit.w[at].saw, player, best[k].d); seen |= 1 << at;
    }
    return seen;
}
static void Unseen(const Crime& c, uint32_t now) { // ninguem viu
    Log("t=%u crime %d sem testemunha%s", now, c.type, witCfg.unseen ? "" : ": nenhuma estrela");
    if (witCfg.unseen) ToGame(c.type, c.id, {c.x, c.y, c.z}, witCfg.unseen == 1 || c.care);
}
static void DropWitnesses(const char* why, uint32_t now) {
    if (wit.Count()) Log("t=%u testemunhas: fim, %s", now, why);
    for (int i = 0; i < Witnesses::MAX; i++) if (wit.w[i].st) HangUp(i);
    int keep = wit.waiting; wit.Reset(); wit.waiting = keep; // o que acabou de acontecer ainda sera visto
}
static void Reported(int i, uint32_t now) {
    HangUp(i); Saw s = wit.w[i].saw; void* wanted = FindPlayerWanted(-1); int m = wit.crimes.Of(i); Crime all[CrimeList::MAX]; memcpy((void*)all, wit.crimes.c, sizeof all);
    uint8_t* player = FindPlayerPed(-1); Vec me = Pos(player); float x = me.x, y = me.y; uint32_t first = 0;
    for (int k = 0; k < CrimeList::MAX; k++) if (m >> k & 1) { if (!first || all[k].ms < first) { first = all[k].ms; x = all[k].x; y = all[k].y; } }
    DropWitnesses("a ligacao terminou", now); // os outros nao precisam mais ligar
    for (int k = 0; k < CrimeList::MAX; k++) if (m >> k & 1) { Vec at = {all[k].x, all[k].y, all[k].z}; ((void (__thiscall*)(void*, int, const Vec*, bool))0x562120)(wanted, all[k].type, &at, all[k].care); }
    SetWantedNoDrop(wanted, 1);
    heat.Told(s, Mem<int>((uintptr_t)wanted + 0x2C), x, y);
    const char* what[4]; int n = 0; if (s.sig[FACE]) what[n++] = T("rosto"); if (s.sig[CLOTHES]) what[n++] = T("roupa"); if (s.carModel >= 0) what[n++] = T("carro"); if (s.sig[WEAPON]) what[n++] = T("arma");
    char list[80] = "", b[190]; for (int k = 0; k < n; k++) { size_t l = strlen(list); snprintf(list + l, sizeof list - l, "%s%s", !k ? "" : k == n - 1 ? T(" e ") : ", ", what[k]); }
    if (n) snprintf(b, sizeof b, T("A testemunha ~r~ligou~w~ para a policia. Ela viu: ~y~%s~w~."), list); else snprintf(b, sizeof b, T("A testemunha ~r~ligou~w~ para a policia, mas nao viu voce direito."));
    Say(b); Log("t=%u testemunha %d ligou: rosto=%d roupa=%d carro=%d arma=%d, estrelas=%d, lugar %.0f,%.0f", now, i, s.sig[FACE] != 0, s.sig[CLOTHES] != 0, s.carModel, (int)s.sig[WEAPON], Mem<int>((uintptr_t)wanted + 0x2C), x, y);
}
static bool GunOut(uint8_t* ped) { uint32_t slot = Mem<uint8_t>((uintptr_t)ped + 0x718), w = slot < 13 ? Mem<uint32_t>((uintptr_t)ped + 0x5A0 + slot * 0x1C) : 0; return w >= 22 && w <= 38; }
static void TickWitness() { // a cada quadro
    if (!witCfg.on) return;
    uint8_t* ped = FindPlayerPed(-1); uint8_t* wanted = ped ? FindPlayerWanted(-1) : nullptr; uint32_t now = Mem<uint32_t>(0xB7CB84);
    if (!ped || !wanted || ped != wit.ped || now < wit.last) { wit.Reset(); wit.ped = ped; wit.last = now; return; } // outro save
    float dt = (now - wit.last) / 1000.f; wit.last = now; if (dt <= 0) return; if (dt > .1f) dt = .1f;
    if (!wit.waiting && !wit.Count()) { bool any = false; for (auto& c : wit.crimes.c) any = any || c.on; if (!any) return; }
    int stars = Mem<int>((uintptr_t)wanted + 0x2C); bool mission = IsOnMission() || Mem<uint8_t>(0xB5F851), playing = Mem<uint8_t>(0xB7CD98 + 0xDC) == 0 && Life(ped) > 0.f;
    static bool girl; if (girl != swap_.Active()) { girl = swap_.Active(); DropWitnesses("trocou de personagem", now); }
    if (stars > 0) { // um policial viu, ou a policia ja vinha: o jogo cuida
        for (auto& c : wit.crimes.c) if (c.on && c.seen) ToGame(c.type, c.id, {c.x, c.y, c.z}, c.care);
        DropWitnesses("a policia ja vem", now);
    } else if (mission || !playing) DropWitnesses(mission ? "missao" : "o jogador caiu", now);
    // Fora disto, tudo como no jogo: missao, dentro de interiores, guerra de gangues e codigos que tiram a policia
    bool can = !stars && !mission && playing && !Mem<int>(0xB72914) && !(Mem<uint8_t>((uintptr_t)wanted + 0x1E) & 7) && !Mem<uint8_t>(0x969171) && Mem<int>(0x8CDEE4) > 0 && !((bool (__cdecl*)())0x443AC0)();
    for (int i = 0; i < wit.waiting; i++) {
        SeenCrime q = wit.queue[i];
        if (!can || (q.care && KindOf(q.type) == CRIME_SERIOUS) || NearestCop(ped) >= 0) { ToGame(q.type, q.id, q.at, q.care); continue; } // care: briga de gangue, que a policia quase ignora
        if (KindOf(q.type) == CRIME_MINOR) { if (witCfg.unseen == 2 || Look(ped, nullptr, now, false)) ToGame(q.type, q.id, q.at, q.care); continue; }
        wit.crimes.Add(q.type, q.id, q.at.x, q.at.y, q.at.z, q.care, now);
    }
    wit.waiting = 0; if (!can && !wit.Count()) { wit.crimes.Reset(); return; }
    int before = wit.Count();
    for (auto& c : wit.crimes.c) if (c.on && now - c.ms <= CrimeList::Open(c.type) && now >= c.look) {
        uint8_t* victim = (uint8_t*)(uintptr_t)c.id; if (!IsPed(victim)) victim = nullptr;
        c.look = now + 400; c.seen |= Look(ped, victim, now, true);
    }
    for (auto& c : wit.crimes.c) if (c.on && !c.seen && now - c.ms > CrimeList::Open(c.type)) { Unseen(c, now); c.on = false; }
    if (!before && wit.Count()) {
        bool gun = GunOut(ped); static int hints;
        if (hints < 4) { hints++; Say(gun ? T("Alguem viu o crime e vai ~r~ligar~w~ para a policia. Mire na testemunha para ela ficar quieta.") : T("Alguem viu o crime e vai ~r~ligar~w~ para a policia. Impeca a ligacao ou fuja.")); }
        else Say(T("Uma testemunha vai ~r~ligar~w~ para a policia!"));
    }
    bool silenced = false, gun = GunOut(ped);
    for (int i = 0; i < Witnesses::MAX; i++) {
        Witness& w = wit.w[i]; if (!w.st) continue;
        uint8_t* c = PedOf(w.ref); float d = c ? Dist(Pos(c), Pos(ped)) : 999.f, hp = c ? Life(c) : 0; bool hurt = c && hp < wit.hp[i] - .5f; if (c) { wit.hp[i] = hp; wit.pos[i] = Pos(c); }
        int state = c ? Mem<int>((uintptr_t)c + 0x530) : 0; bool alive = c && hp > 0.f && state != 54 && state != 55;
        bool aim = alive && gun && d < 45.f && Cmd(0x0457).I(0).I(w.ref).Run();
        if (alive && now >= wit.lookAt[i]) { wit.lookAt[i] = now + 500; if (Sees(c, ped, true)) Remember(w.saw, ped, d); }
        if (hurt) HangUp(i);
        int st = w.st; WitnessAct act = w.Step(witCfg, dt, c != nullptr, alive, aim, hurt);
        if (w.st == Witness::CALL && alive && !w.aimed) {
            if (!wit.phone[i] && w.t > .2f && Loaded(PHONE_MODEL)) { Cmd(0x0729).I(w.ref).I(1).Run(); wit.phone[i] = true; }
            if (now - wit.fleeAt[i] > 1500) { // longe, para e fala; perto do jogador, corre falando
                if (d < 10.f && !wit.near_[i]) { RunAway(i, ped); wit.fleeAt[i] = now; } else if (d > 16.f && wit.near_[i]) { Cmd(0x05BA).I(w.ref).I(30000).Run(); wit.near_[i] = false; wit.fleeAt[i] = now; }
            }
        }
        switch (act) {
        case WA_CALL: Log("t=%u testemunha %d comecou a ligar, a %.0f m", now, i, d); break;
        case WA_AIM:  HangUp(i); Cmd(0x05C4).I(w.ref).I(10000).Run(); break;
        case WA_RUN:  RunAway(i, ped); break;
        case WA_DONE: Reported(i, now); return;
        case WA_QUIET: { // quem viu a ameaca tambem pode contar
            wit.quiet[wit.quietN++ % 16] = w.ref; int more = 0; w.st = st; more = Look(ped, nullptr, now, true, w.ref); w.st = Witness::FREE;
            for (auto& k : wit.crimes.c) if (k.on && (k.seen >> i & 1)) k.seen |= more & ~(1 << i);
            Log("t=%u testemunha %d intimidada a %.0f m, outras %d", now, i, d, more); RunAway(i, ped); wit.crimes.Leave(i); silenced = true; break; }
        case WA_DOWN: Log("t=%u testemunha %d derrubada", now, i); wit.phone[i] = false; wit.crimes.Leave(i); silenced = true; break;
        default: break;
        }
    }
    if (silenced && !wit.Count()) Say(T("Ninguem mais vai contar: a policia ~g~nao foi chamada~w~."));
}

// Telefone branco com borda preta; a cor vem na hora de desenhar
static void PhonePixel(int px, int py, uint8_t* q) {
    float x = std::fabs(px + .5f - 32.f), y = py + .5f; auto box = [](float dx, float dy, float w, float h, float r) { float a = dx - w + r, b = dy - h + r; a = a > 0 ? a : 0; b = b > 0 ? b : 0; return std::sqrt(a * a + b * b) - r; };
    float d = box(x, std::fabs(y - 35.f), 13.f, 25.f, 5.f), ant = box(std::fabs(px + .5f - 41.f), std::fabs(y - 8.f), 3.f, 7.f, 2.f); if (ant < d) d = ant;
    bool hole = box(x, std::fabs(y - 23.f), 9.f, 7.f, 1.5f) < 0; for (int r = 0; r < 3; r++) hole = hole || (std::fabs(y - (38.f + r * 7.f)) < 2.f && (x < 2.f || std::fabs(x - 7.f) < 2.f));
    float out = 3.f - d; q[0] = d < 0 && !hole ? 255 : 0; q[1] = out <= 0 ? 0 : out >= 1 ? 255 : (uint8_t)(255 * out);
}
