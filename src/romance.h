// Carinho com a namorada: maos dadas, beijo e jantar. As decisoes ficam em logic.h (Love, Walk, Shot).
// Incluido por HeatSA.cpp depois das funcoes comuns; "parceiro" e quem o jogador nao controla.
static Walk walk; static Shot shot; static Clasp clasp;
enum SceneState { SC_NONE, SC_WALK, SC_TURN, SC_KISS, SC_FADE, SC_LOAD, SC_SHOW, SC_OUT };
struct SceneData { SceneState st; uint32_t since; int me, mate, kind, food; bool again, played; float dir, life, mateLife; const char *anim[2], *block; int gun[2], gift, step; }; // gift: o presente que o jogador ja tinha
enum { K_FLOWERS = 4, K_DANCE, K_TALK }; // kind de 1 a 3: beijo
static SceneData scene;
static bool InScene() { return scene.st != SC_NONE; }
static uint32_t handsAt, orderAt, handsLog, letGo; static int handsGun[2]; static float skinWide = .035f, turnLate, missed, handsSide = 1, handsLife[2], otherSide;
static int Mate() { return swap_.Active() ? cjPed : denise; }
static float Life(uint8_t* c) { return Mem<float>((uintptr_t)c + 0x540); }
// Arma na mao, ou 0. O soco-ingles fica no lugar dos punhos (0) e nao da para guardar, entao nao conta
static int GunOf(uint8_t* c) { int s = Mem<uint8_t>((uintptr_t)c + 0x718); return s > 0 && s < 13 ? Mem<int>((uintptr_t)c + 0x5A0 + s * 0x1C) : 0; }
static float Flat(const Vec& a, const Vec& b) { return std::sqrt((a.x - b.x) * (a.x - b.x) + (a.y - b.y) * (a.y - b.y)); }

// Bracos: o mesmo ajuste de braco que o jogo usa nos casais que passeiam na rua. arm: 0 = direito, 1 = esquerdo
static void PointArm(uint8_t* c, int arm, const Vec& at) {
    ((void (__thiscall*)(void*, const char*, int, void*, void*, int, const Vec*, float, int, float))0x618B60)((void*)0xC15448, "heatsa", arm, c, nullptr, -1, &at, .5f, 250, 30.f);
}
static void DropArms(uint8_t* c) {
    for (int arm = 0; arm < 2; arm++) if (((bool (__stdcall*)(int, void*))0x6182B0)(arm, c)) ((void (__stdcall*)(int, void*, int))0x6182F0)(arm, c, 250);
}
// O braco como o jogo acabou de calcular: ombro, mao e comprimento. Os numeros dos ossos: mao 24/34, antebraco 23/33, braco 22/32
struct Arm { Vec shoulder, hand; float up, fore; uint8_t *chain, *elbow; };
static void BoneLimit(uint8_t* chain, int bone, int axis, float low, float high) { ((void (__thiscall*)(void*, int, int, float, float))0x6185E0)(chain, bone, axis, low, high); }
static bool Finite(const Vec& v) { return std::fabs(v.x) < 1e6f && std::fabs(v.y) < 1e6f && std::fabs(v.z) < 1e6f; } // NaN tambem da falso
static bool moveArms = true; static ArmGuard guard; static void* bodies[2];
// O esqueleto do modelo, antes de mexer nele: 1 = serve, 0 = o jogo ainda nao calculou os ossos, -1 = falta osso ou o tamanho nao combina
static int Skeleton(uint8_t* c, float* size) {
    void* clump = Mem<void*>((uintptr_t)c + 0x18); if (!clump) return 0;
    uint8_t* h = ((uint8_t* (__cdecl*)(void*))0x734A40)(clump); if (!h) return -1;
    int n = Mem<int>((uintptr_t)h + 4); uint8_t *mats = Mem<uint8_t*>((uintptr_t)h + 8), *node = Mem<uint8_t*>((uintptr_t)h + 0x10); if (!mats || !node) return 0;
    static const int need[9] = {4, 21, 22, 23, 24, 31, 32, 33, 34}; Vec at[9]; Vec me = Pos(c);
    for (int k = 0; k < 9; k++) {
        int i = 0; while (i < n && Mem<int>((uintptr_t)node + i * 0x10) != need[k]) i++; if (i >= n) { size[0] = -need[k]; return -1; }
        at[k] = Mem<Vec>((uintptr_t)mats + i * 0x40 + 0x30);
    }
    for (const Vec& v : at) if (!Finite(v) || Dist(v, me) > 4.f) return 0;
    for (int k : {2, 6}) { size[0] = Dist(at[k], at[k + 1]); size[1] = Dist(at[k + 1], at[k + 2]); if (!ArmFits(size[0], size[1])) return -1; }
    return 1;
}
// 1 = lido, 0 = o jogo ainda nao comecou a mexer este braco (fora da tela, por exemplo), -1 = a conta deu um braco impossivel
static int ReadArm(uint8_t* c, int arm, Arm& a) {
    uint8_t* p = Mem<uint8_t*>((uintptr_t)c + 0x47C); if (!p) return 0;
    p = Mem<uint8_t*>((uintptr_t)p + 4 + 0x14 + 5 * 4); if (!p) return 0;     // tarefa que cuida dos ajustes de osso
    p = Mem<uint8_t*>((uintptr_t)p + 8 + (arm + 1) * 4); if (!p) return 0;    // a deste braco
    uint8_t* chain = Mem<uint8_t*>((uintptr_t)p + 0x10); if (!chain || Mem<int>((uintptr_t)chain + 0xC) != 4) return 0;
    uint8_t** bone = Mem<uint8_t**>((uintptr_t)chain + 0x10); int first = arm ? 30 : 20; if (!bone) return 0;
    for (int i = 0; i < 3; i++) if (Mem<int>((uintptr_t)bone[i] + 8) != first + 4 - i) return 0;
    Vec at[3]; for (int i = 0; i < 3; i++) at[i] = Mem<Vec>((uintptr_t)bone[i] + 0x6C);
    a.hand = at[0]; a.shoulder = at[2]; a.fore = Dist(at[0], at[1]); a.up = Dist(at[1], at[2]); a.chain = chain; a.elbow = bone[1];
    if (!Finite(at[0]) || !Finite(at[1]) || !Finite(at[2]) || !ArmFits(a.up, a.fore) || Dist(a.shoulder, Pos(c)) > 1.4f) return -1; // no primeiro quadro os ossos ainda nao foram calculados
    // O jogo quase nao deixa o braco descer nem ir para tras, e as maos passavam uma da outra. Os limites mudam so neste braco, enquanto dura
    float s = arm ? 1.f : -1.f; BoneLimit(chain, first + 2, 0, s * 5.4f - 30, s * 5.4f + 30); BoneLimit(chain, first + 2, 1, arm ? -69.4f : -75.f, arm ? 75.6f : 70.f); BoneLimit(chain, first + 2, 2, -103, 62);
    return 1;
}
static void BendArm(const Arm& a, float degrees) { // o cotovelo so tem um eixo, e nele a dobra e negativa
    float half = -degrees / 57.29578f / 2, *turn = &Mem<float>((uintptr_t)a.elbow + 0x10); turn[0] = turn[1] = 0; turn[2] = std::sin(half); turn[3] = std::cos(half);
    BoneLimit(a.chain, Mem<int>((uintptr_t)a.elbow + 8), 2, -degrees, -degrees);
}
// A tarefa "va ate o ponto" que esta em andamento, para mudar o destino sem recomecar o passo
static uint8_t* GoingTo(uint8_t* c) {
    uint8_t* brain = Mem<uint8_t*>((uintptr_t)c + 0x47C); uint8_t* t = brain ? Mem<uint8_t*>((uintptr_t)brain + 4 + 3 * 4) : nullptr; if (!t) return nullptr;
    uintptr_t kind = Mem<uintptr_t>((uintptr_t)t);
    if (kind == 0x86FDA8 || kind == 0x86FDD4) { t = Mem<uint8_t*>((uintptr_t)t + 8); if (!t) return nullptr; kind = Mem<uintptr_t>((uintptr_t)t); }
    return kind == 0x86FD50 ? t : nullptr;
}
static void StepPace(uint8_t* c, float pace) {
    void* clump = Mem<void*>((uintptr_t)c + 0x18); uint8_t* a = clump ? ((uint8_t* (__cdecl*)(void*, int))0x4D68B0)(clump, 0) : nullptr; // 0 = andar; 0x4D6870 e a mesma busca, mas pelo nome
    if (a) { Mem<float>((uintptr_t)a + 0x24) = pace; Mem<uint32_t>((uintptr_t)c + 0x478) |= 0x10000; } // o jogo limpa a marca sozinho a cada quadro
}
static void NoFist(uint8_t* c) { if (c && Mem<void*>((uintptr_t)c + 0x4F4) && !Mem<uint8_t>((uintptr_t)c + 0x718)) ((void (__thiscall*)(void*, int))0x5E3990)(c, -1); }
static void HandsHide(uint8_t* c, bool on) { if (!c) return; Cmd(0x06AB).I(PedRef(c)).I(on).Run(); if (on) NoFist(c); } // esse comando troca a arma pelos punhos, e ali o soco-ingles aparece
static void HandsStop(const char* why) {
    love.on = false; if (walk.mode == Walk::NONE && !handsAt) return;
    uint8_t *ped = FindPlayerPed(-1), *c = PedOf(Mate()); Log("t=%u maos dadas: fim, %s", Mem<uint32_t>(0xB7CB84), why);
    HandsHide(ped, false); HandsHide(c, false);
    if (ped && Life(ped) > 0.f) { DropArms(ped); if (!CarOf(ped) && handsGun[0] > 0 && !GunOf(ped)) Cmd(0x01B9).I(PedRef(ped)).I(handsGun[0]).Run(); }
    if (c && Life(c) > 0.f) { DropArms(c); if (!CarOf(c)) { Cmd(0x0687).I(Mate()).Run(); if (handsGun[1] > 0) Cmd(0x01B9).I(Mate()).I(handsGun[1]).Run(); } } // volta para o grupo no proximo segundo
    walk.Reset(); clasp.Reset(); handsAt = 0;
}
static float HandsSide() { return handsSide; }
static void HandsAgain(uint32_t now) { // depois de uma porta: recomeca o passo do outro lado, ainda de maos dadas
    walk.Reset(); clasp.Reset(); otherSide = turnLate = missed = 0; orderAt = 0; letGo = now;
}
static void HandsStart(uint8_t* ped, uint32_t now) {
    int h = Mate(); uint8_t* c = PedOf(h); if (!c) { love.on = false; return; }
    Vec me = Pos(ped), it = Pos(c); float a = Heading(ped) / 57.29578f, across = (it.x - me.x) * std::cos(a) + (it.y - me.y) * std::sin(a);
    handsSide = across < -.3f ? -1.f : 1.f; // fica do lado em que ja esta; na duvida, a direita
    handsGun[0] = GunOf(ped); handsGun[1] = GunOf(c); handsLife[0] = Life(ped); handsLife[1] = Life(c); guard.Pair(ModelOf(ped), ModelOf(c)); bodies[0] = bodies[1] = nullptr;
    Cmd(0x06C9).I(h).Run(); Unarm(PedRef(ped)); Unarm(h); HandsHide(ped, true); HandsHide(c, true);
    walk.Reset(); clasp.Reset(); otherSide = turnLate = missed = 0; letGo = now - 1000; love.on = true; handsAt = now ? now : 1; orderAt = 0; Log("t=%u maos dadas: comeco, lado %.0f, dist %.1f", now, handsSide, Dist(me, it));
}
static void HandsFrame(uint8_t* ped, uint32_t now, float dt) {
    int h = Mate(); uint8_t* c = PedOf(h); if (!love.on || !handsAt) return;
    if (!c || Life(c) <= 0.f || Life(ped) <= 0.f || CarOf(ped) || CarOf(c)) { HandsStop("alguem saiu"); return; }
    uint8_t* data = Mem<uint8_t*>((uintptr_t)ped + 0x480); // de maos dadas o jogador so anda
    if (data && Mem<float>((uintptr_t)data + 0x14) > 1.f) Mem<float>((uintptr_t)data + 0x14) = 1.f;
    Vec me = Pos(ped), it = Pos(c), v = Mem<Vec>((uintptr_t)ped + 0x44), w = Mem<Vec>((uintptr_t)c + 0x44);
    float a = Mem<float>((uintptr_t)ped + 0x558), speed = std::sqrt(v.x * v.x + v.y * v.y) * 50.f;
    // Se ela ficou do outro lado (meia-volta, parede), as maos trocam em vez de esperar ela dar a volta
    float across = ((it.x - me.x) * std::cos(a) + (it.y - me.y) * std::sin(a)) * handsSide; otherSide = across < -.35f && Flat(me, it) < 1.6f ? otherSide + dt : 0;
    if (otherSide > .7f) { handsSide = -handsSide; otherSide = 0; clasp.Reset(); DropArms(ped); DropArms(c); Log("t=%u maos: trocaram de lado, agora %.0f", now, handsSide); }
    bool order = walk.Step(dt, &me.x, a, speed, &it.x, handsSide, .8f); uint8_t* go = walk.mode == Walk::WALK ? GoingTo(c) : nullptr; Vec to = {walk.x, walk.y, me.z};
    if (order || (walk.mode == Walk::WALK && !go && now - orderAt > 400)) {
        orderAt = now;
        switch (walk.mode) {
        case Walk::WALK:  Cmd(0x05D3).I(h).F(to.x).F(to.y).F(to.z).I(4).I(-1).Run(); break;
        case Walk::STAND: Cmd(0x05BA).I(h).I(600000).Run(); break;
        case Walk::FETCH: Cmd(0x05D9).I(h).I(PedRef(ped)).I(20000).F(1.5f).Run(); break;
        default: break;
        }
    }
    if (go) { ((void (__thiscall*)(void*, const Vec*, float, bool))0x645700)(go, &to, .3f, false); Mem<int>((uintptr_t)go + 8) = walk.run ? 6 : 4; if (!walk.run) StepPace(c, walk.pace); }
    if (walk.mode == Walk::STAND) Mem<float>((uintptr_t)c + 0x55C) = a; // olha para o mesmo lado
    // Parada, as vezes ela continua virada para onde andava; o ombro fica longe e os bracos entortam. Se nao girar sozinha, gira aqui, sem tranco
    float late = Turn(a - Mem<float>((uintptr_t)c + 0x558)); turnLate = walk.mode == Walk::STAND && std::fabs(late) > .12f ? turnLate + dt : 0;
    if (turnLate > .3f) { float most = 3.5f * (dt < .1f ? dt : .1f), by = late > most ? most : late < -most ? -most : late; Cmd(0x0173).I(h).F((Mem<float>((uintptr_t)c + 0x558) + by) * 57.29578f).Run(); }
    // As duas maos vao para o mesmo ponto, ja contando com o quanto os dois andam ate o proximo quadro
    float d = Flat(me, it), step = Mem<float>(0xB7CB5C), beside = ((it.x - me.x) * std::cos(a) + (it.y - me.y) * std::sin(a)) * handsSide; NoFist(ped); NoFist(c);
    if (walk.mode == Walk::FETCH || d < .35f || d > (clasp.on ? 1.15f : .95f) || (!clasp.on && (int)(now - letGo) < 500) || beside < d * (clasp.on ? .5f : .75f) || std::fabs(me.z - it.z) > (clasp.on ? .35f : .28f)) { // longe, em degraus, ou um na frente do outro: os bracos ficariam torcidos
        if (now - handsLog > 3000) { handsLog = now; Log("t=%u maos: soltas por enquanto, modo %d, corpos a %.2f, de lado %.2f, passo %.2f, velocidade %.1f", now, walk.mode, d, beside, walk.pace, speed); }
        if (clasp.on) letGo = now;
        clasp.Reset(); DropArms(ped); DropArms(c); return;
    }
    if (guard.off || !moveArms) return; // andam lado a lado, sem mexer os bracos
    uint8_t* who[2] = {ped, c}; float size[2][2] = {{0, 0}, {0, 0}}; int fit = 1; Arm r[2]; const int arm[2] = {handsSide > 0 ? 0 : 1, handsSide > 0 ? 1 : 0};
    for (int i = 0; i < 2; i++) {
        void* body = Mem<void*>((uintptr_t)who[i] + 0x18); if (bodies[i] != body) { if (bodies[i]) { DropBones(who[i]); clasp.Reset(); Log("t=%u maos: o corpo mudou, modelo %d", now, ModelOf(who[i])); } bodies[i] = body; }
        int k = Skeleton(who[i], size[i]); if (k < fit) fit = k;
    }
    bool ready = fit > 0; int got[2] = {0, 0};
    if (ready) for (int i = 0; i < 2; i++) { got[i] = ReadArm(who[i], arm[i], r[i]); if (got[i] < 0) fit = -1; }
    if (guard.Step(now, fit)) {
        Log("t=%u maos: bracos desligados, modelos %d e %d, medidas %.2f/%.2f e %.2f/%.2f, leitura %d e %d", now, ModelOf(ped), ModelOf(c), size[0][0], size[0][1], size[1][0], size[1][1], got[0], got[1]);
        Say(T("Os bracos desta ~y~skin~w~ nao permitem dar as maos. Voces andam lado a lado."));
    }
    if (!ready || guard.off) { if (clasp.on || guard.off) { DropBones(ped); DropBones(c); } clasp.Reset(); return; }
    bool seen = got[0] > 0 && got[1] > 0;
    Vec mid = {(me.x + it.x) / 2, (me.y + it.y) / 2, (me.z + it.z) / 2}, next = {mid.x + (v.x + w.x) * step / 2, mid.y + (v.y + w.y) * step / 2, mid.z}; float aim[2][3] = {{0, 0, 0}, {0, 0, 0}};
    if (seen) {
        float s[2][3], m[2][3], len[2][2]; for (int i = 0; i < 2; i++) {
            s[i][0] = r[i].shoulder.x - mid.x; s[i][1] = r[i].shoulder.y - mid.y; s[i][2] = r[i].shoulder.z - mid.z; m[i][0] = r[i].hand.x - mid.x; m[i][1] = r[i].hand.y - mid.y; m[i][2] = r[i].hand.z - mid.z; len[i][0] = r[i].up; len[i][1] = r[i].fore; }
        clasp.Step(dt, s, m, len, aim, (swap_.Active() ? cjModel : ModelOf(ped)) ? skinWide : 0); // as skins costumam ter mangas largas, e a mao entrava no braco do outro for (int i = 0; i < 2; i++) BendArm(r[i], clasp.bend[i]);
        // As maos nao se encontram ha um tempo: melhor soltar e tentar de novo do que deixar um braco torto no ar
        missed = clasp.age > 1.f && Dist(r[0].hand, r[1].hand) > .2f + 2 * skinWide ? missed + dt : 0;
        if (missed > .8f) {
            Log("t=%u maos: nao se encontraram, pulsos a %.2f, corpos a %.2f, ela virada %.2f, soltas por 2 s", now, Dist(r[0].hand, r[1].hand), d, late);
            missed = 0; letGo = now + 1500; clasp.Reset(); DropArms(ped); DropArms(c); return;
        }
        if (now - handsLog > 3000) { // para conferir no log: distancia entre os pulsos; cruzado positivo = um passou do outro
            handsLog = now; float ux = s[1][0] - s[0][0], uy = s[1][1] - s[0][1], n = std::sqrt(ux * ux + uy * uy) + .001f;
            Log("t=%u maos: corpos a %.2f, pulsos a %.2f, cruzado %.2f, altura %.2f, modo %d, ela virada %.2f, velocidade %.1f", now, d, Dist(r[0].hand, r[1].hand), ((m[0][0] - m[1][0]) * ux + (m[0][1] - m[1][1]) * uy) / n, m[0][2], walk.mode, late, speed);
        }
    }
    for (int i = 0; i < 2; i++) PointArm(i ? c : ped, arm[i], {next.x + aim[i][0], next.y + aim[i][1], next.z + aim[i][2]});
}

static void Bars(bool on) { Cmd(0x02A3).I(on).Run(); }
static void Control(bool on) { Cmd(0x01B4).I(0).I(on).Run(); Cmd(0x03BF).I(0).I(!on).Run(); }
static void HideGuns(bool hide) { HandsHide(PedOf(scene.me), hide); HandsHide(PedOf(scene.mate), hide); }
static void Go(SceneState s, uint32_t now) { scene.st = s; scene.since = now; }
static void Gain(float points) { // so o vinculo do mod; o progresso original do jogo nao muda
    if (!AnyBond() || points <= 0) return;
    Bond& b = bonds[callD.who]; float was = b.s.value; b.Add(points); if (b.s.value <= was) return;
    char t[120]; snprintf(t, sizeof t, T("Vinculo com a %s: ~g~%d~w~ de 100 (+%d)."), Name(), (int)(b.s.value + .5f), (int)(points + .5f)); Say(t);
}
// Nomes das animacoes do proprio jogo. O primeiro e o de quem o jogador controla
static void PickAnims(bool girl, uint32_t now) {
    static const char* const kiss[2][3] = {{"PLAYA_KISS_01", "PLAYA_KISS_02", "PLAYA_KISS_03"}, {"GRLFRD_KISS_01", "GRLFRD_KISS_02", "GRLFRD_KISS_03"}};
    static const char* const dance[4] = {"DNCE_M_A", "DNCE_M_B", "DNCE_M_C", "DNCE_M_D"};
    scene.block = scene.kind == K_DANCE ? "DANCING" : "KISSING";
    switch (scene.kind) {
    case K_FLOWERS: scene.anim[0] = "GIFT_GIVE"; scene.anim[1] = "GIFT_GET"; break;
    case K_DANCE:   scene.anim[0] = dance[now / 7 % 4]; scene.anim[1] = dance[(now / 7 + 1 + now / 31 % 3) % 4]; break;
    case K_TALK:    scene.anim[0] = scene.anim[1] = "IDLE_CHAT"; break;
    default:        scene.anim[0] = kiss[girl][scene.kind - 1]; scene.anim[1] = kiss[!girl][scene.kind - 1]; break;
    }
}
// Falas gravadas do jogo: 240 CJ cumprimenta a namorada; as dela vem da voz de cada uma. O corpo do jogador so tem a voz do CJ
static void Speak(int who, int line) { if (!swap_.Active() && PedOf(who)) Cmd(0x0947).I(who).I(line).Out(0).Run(); }
static const int FLOWERS = 14, FLOWERS_MODEL = 325;
static void Hold(int h, int gun) { Cmd(0x01B2).I(h).I(gun).I(1).Run(); Cmd(0x01B9).I(h).I(gun).Run(); }
static void FunStep(uint8_t* ped, uint32_t t) { // o que acontece no meio de cada interacao
    static const int talk[3] = {273, 312, 292}; // uma historia, gosta do lugar, quer sair de novo
    if (scene.kind == K_FLOWERS) {
        if (scene.step == 0 && t >= 1500) { scene.step = 1; Hold(scene.me, FLOWERS); }                                    // tira do bolso
        else if (scene.step == 1 && t >= 4100) { scene.step = 2; Cmd(0x0555).I(scene.me).I(FLOWERS).Run(); Unarm(scene.me); Hold(scene.mate, FLOWERS); Speak(scene.mate, 303); } // as maos se encontram
        if (scene.step == 0) { NoFist(ped); NoFist(PedOf(scene.mate)); }
    } else if (scene.kind == K_DANCE) { if (scene.step == 0) { scene.step = 1; Speak(scene.mate, 279); } }
    else if (scene.kind == K_TALK) {
        if (scene.step == 0) { scene.step = 1; Speak(scene.me, 240); }
        else if (scene.step == 1 && t >= 1700) { scene.step = 2; int line = talk[scene.since / 13 % 3]; Speak(scene.mate, line == 312 && callD.who == 5 ? 273 : line); } // a Millie nao tem essa
    }
}
static void FlowersOff() { // os dois voltam a ter o que tinham
    for (int i = 0; i < 2; i++) {
        int h = i ? scene.mate : scene.me; uint8_t* c = PedOf(h); if (!c || Life(c) <= 0.f) continue;
        Cmd(0x0555).I(h).I(FLOWERS).Run(); if (!i && scene.gift > 0) Cmd(0x01B2).I(h).I(scene.gift).I(1).Run();
        Cmd(0x01B9).I(h).I(scene.gun[i]).Run();
    }
    Cmd(0x0249).I(FLOWERS_MODEL).Run();
}
static bool FreeLine(const Vec& a, const Vec& b) { return LineOfSightClear(&a, &b, true, true, false, true, false, false, false); }
static void KissStart(uint8_t* ped, uint32_t now, bool again, int fun = 0) {
    int h = Mate(); uint8_t* c = PedOf(h); Vec me = Pos(ped), it = Pos(c);
    scene = SceneData(); scene.me = PedRef(ped); scene.mate = h; scene.again = again; scene.kind = fun ? fun : AnyBond() ? Love::KissKind(bonds[callD.who].s.value) : 3; PickAnims(swap_.Active(), now);
    scene.dir = Flat(me, it) > .05f ? std::atan2(it.y - me.y, it.x - me.x) : Heading(ped) / 57.29578f + 1.5707963f; scene.life = Life(ped); scene.mateLife = Life(c);
    float x = std::cos(scene.dir), y = std::sin(scene.dir);
    Cmd(0x06C9).I(h).Run(); Control(false); Cmd(0x04ED).S(scene.block).Run();
    if (scene.kind == K_FLOWERS) { scene.gun[0] = GunOf(ped); scene.gun[1] = GunOf(c); scene.gift = Mem<int>((uintptr_t)ped + 0x5A0 + 10 * 0x1C); NeedWeapon(FLOWERS); Unarm(scene.me); Unarm(h); }
    else HideGuns(true);
    Cmd(0x0639).I(scene.me).I(h).Run();
    if (Flat(me, it) > 1.3f) { Cmd(0x05D3).I(h).F(me.x + x * .65f).F(me.y + y * .65f).F(me.z).I(4).I(-1).Run(); Go(SC_WALK, now); }
    else { Cmd(0x0639).I(h).I(scene.me).Run(); Go(SC_TURN, now); }
    // A camera vai para o lado que estiver livre; sem lugar, fica como esta
    float mid[3] = {me.x + x * .5f, me.y + y * .5f, me.z}; shot.Reset();
    const float* f = &Mem<float>(0xB6F028 + 0x984); float cross = std::cos(scene.dir) * f[1] - std::sin(scene.dir) * f[0], first = cross > 0 ? 1.f : -1.f; // primeiro o lado em que a camera ja esta
    for (float side : {first, -first}) {
        shot.Start(mid, scene.dir, side, RealMs()); Pose p = shot.At(0), q = shot.At(1); Vec m = {mid[0], mid[1], mid[2] + .3f};
        if (FreeLine(m, {p.pos[0], p.pos[1], p.pos[2]}) && FreeLine(m, {q.pos[0], q.pos[1], q.pos[2]})) break;
        shot.Reset();
    }
    Log("t=%u beijo: comeco, tipo %d (4 flores, 5 danca, 6 conversa), dist %.1f, camera %d", now, scene.kind, Flat(me, it), shot.on);
}
static void KissEnd(uint8_t* ped, uint32_t now, const char* why) {
    uint8_t* c = PedOf(scene.mate); bool ok = scene.st == SC_KISS && scene.played, again = scene.again;
    Log("t=%u beijo: %s, %.1f s", now, why, (now - scene.since) / 1000.f);
    Cmd(0x0619).I(scene.me).I(1).Run(); if (c) Cmd(0x0619).I(scene.mate).I(1).Run();
    if (Life(ped) > 0.f) Cmd(0x0687).I(scene.me).Run();
    if (c && Life(c) > 0.f) Cmd(0x0687).I(scene.mate).Run();
    if (scene.kind == K_FLOWERS) FlowersOff(); else HideGuns(false);
    Control(true); Cmd(0x04EF).S(scene.block).Run(); shot.Leave(RealMs()); scene.st = SC_NONE;
    if (ok) Gain(love.KissPoints(now));
    if (ok && again && c) HandsStart(ped, now);
}
static bool Facing(uint8_t* c, float dir) { return std::fabs(Turn(Mem<float>((uintptr_t)c + 0x558) + 1.5707963f - dir)) < .35f; }
static void KissFrame(uint8_t* ped, uint32_t now) {
    uint8_t* c = PedOf(scene.mate); uint32_t t = now - scene.since; uint8_t* wanted = FindPlayerWanted(-1);
    if (!c || Life(c) <= 0.f || Life(ped) <= 0.f || Life(c) < scene.mateLife - .5f || Life(ped) < scene.life - .5f || (wanted && Mem<int>((uintptr_t)wanted + 0x2C)) || IsOnMission()) { KissEnd(ped, now, "interrompido"); return; }
    if (Mem<int16_t>(0xB73458 + 4) > 60 || Mem<int16_t>(0xB73458 + 4) < -60) shot.Leave(RealMs()); // mexeu na camera: ela volta para o jogador
    Vec me = Pos(ped), it = Pos(c);
    switch (scene.st) {
    case SC_WALK:
        if (Flat(me, it) > 1.25f && t < 3500) break;
        Cmd(0x0639).I(scene.mate).I(scene.me).Run(); Go(SC_TURN, now); break;
    case SC_TURN: {
        bool ready = Cmd(0x04EE).S(scene.block).Run() && (scene.kind != K_FLOWERS || Loaded(FLOWERS_MODEL));
        if (!ready && t > 6000) { KissEnd(ped, now, "ERRO: a animacao nao carregou"); break; }
        if (!ready || t < 250 || (!(Facing(ped, scene.dir) && Facing(c, scene.dir + 3.14159265f)) && t < 2000)) break;
        // Os dois na posicao exata que as animacoes pedem: um metro, de frente
        float apart = scene.kind >= K_DANCE ? 1.25f : 1.f, x = me.x + std::cos(scene.dir) * apart, y = me.y + std::sin(scene.dir) * apart, a = scene.dir * 57.29578f - 90.f; if (a < 0) a += 360.f;
        Cmd g(0x02CE); g.F(x).F(y).F(me.z + .5f).Out(0).Run(); float z = g.Get<float>(0); if (std::fabs(z - (me.z - 1.f)) > .5f) z = me.z - 1.f;
        Cmd(0x0619).I(scene.me).I(0).Run(); Cmd(0x0619).I(scene.mate).I(0).Run();
        { SaveCars keep({x, y, z}); Cmd(0x00A1).I(scene.mate).F(x).F(y).F(z).Run(); } Cmd(0x0173).I(scene.me).F(a).Run(); Cmd(0x0173).I(scene.mate).F(a >= 180.f ? a - 180.f : a + 180.f).Run();
        Cmd(0x0619).I(scene.me).I(1).Run(); Cmd(0x0619).I(scene.mate).I(1).Run();
        const char* file = scene.kind == K_TALK ? "PED" : scene.block; bool loop = scene.kind >= K_DANCE;
        for (int i = 0; i < 2; i++) Cmd(0x0605).I(i ? scene.mate : scene.me).S(scene.anim[i]).S(file).F(4).I(loop).I(0).I(0).I(0).I(loop ? 6000 : 0).Run();
        Go(SC_KISS, now); break; }
    case SC_KISS: {
        bool playing = Cmd(0x0611).I(scene.me).S(scene.anim[0]).Run(); if (playing) scene.played = true;
        if (scene.played) FunStep(ped, t);
        if (scene.kind == K_TALK && scene.played && t < 6000) break; // no jogo a animacao parou antes, no meio da fala
        if (playing && t < (scene.kind >= K_DANCE ? 6000u : 9000u)) break;
        if (!scene.played && t < 1500) break;
        KissEnd(ped, now, scene.played ? "fim" : "ERRO: a animacao nao comecou"); break; }
    default: break;
    }
}

// Jantar: a cena de encontro do proprio jogo, com a namorada certa e o interior do restaurante mais perto
static const char* const CUT_GIRL[GIRLS] = {"GANGRL3", "MECGRL3", "GUNGRL3", "COPGRL3", "NURGRL3", "CROGRL3"};
static void Freeze(bool on) { Cmd(0x04D7).I(scene.me).I(on).Run(); if (PedOf(scene.mate)) Cmd(0x04D7).I(scene.mate).I(on).Run(); }
static void DinnerStart(uint8_t* ped, uint32_t now, int door) {
    scene = SceneData(); scene.me = PedRef(ped); scene.mate = Mate(); scene.food = DOOR[door].food; shot.Reset(); glide.on = false;
    Cmd(0x06C9).I(scene.mate).Run(); Control(false); Cmd(0x016A).I(500).I(0).Run(); Go(SC_FADE, now);
    Log("t=%u jantar: comeco, porta %d, cena %s", now, door, FOOD[scene.food].scene);
}
static void DinnerBack(uint8_t* ped, uint32_t now, bool ok) { // com a tela escura, tudo volta ao que era; os dois nunca sairam da porta
    Vec p = Pos(ped); uint8_t* c = PedOf(scene.mate);
    Cmd(0x02EA).Run(); Cmd(0x04FA).I(0).Run(); Cmd(0x04BB).I(0).Run(); Cmd(0x0860).I(scene.me).I(0).Run(); if (c) Cmd(0x0860).I(scene.mate).I(0).Run();
    Cmd(0x04E4).F(p.x).F(p.y).Run(); Cmd(0x03CB).F(p.x).F(p.y).F(p.z).Run();
    Freeze(false); Cmd(0x0687).I(scene.me).Run(); if (c) Cmd(0x0687).I(scene.mate).Run();
    HideGuns(false); Bars(false); Cmd(0x0581).I(1).Run(); Cmd(0x0373).Run(); Cmd(0x02EB).Run(); Control(true); Cmd(0x03AD).I(1).Run(); Cmd(0x016A).I(500).I(1).Run();
    scene.st = SC_NONE; Log("t=%u jantar: %s", now, ok ? "fim" : "ERRO: a cena nao abriu");
    if (!ok) { Say(T("O restaurante nao abriu agora. Tente de novo mais tarde.")); return; }
    Cmd(0x0109).I(0).I(-love.cfg.price).Run(); float points = love.DinnerPoints(now);
    if (points > 0 && AnyBond()) Gain(points); else Say(T("O jantar foi otimo."));
}
static void DinnerFrame(uint8_t* ped, uint32_t now) {
    uint32_t t = now - scene.since; const Food& f = FOOD[scene.food]; bool fading = false;
    if (scene.st == SC_FADE || scene.st == SC_OUT) fading = t < 200 || (Cmd(0x016B).Run() && t < 3000);
    switch (scene.st) {
    case SC_FADE:
        if (fading) break;
        Cmd(0x03EF).I(0).Run(); HideGuns(true); Freeze(true);
        Cmd(0x08F0).S(CUT_GIRL[callD.who]).S("GFRIEND").Run();
        if (f.a) { Cmd(0x08F0).S(f.a).S("GFPIZ1").Run(); Cmd(0x08F0).S(f.b).S("GFPIZ2").Run(); }
        Cmd(0x04F9).I(4).I(0).Run(); Cmd(0x04BB).I(f.area).Run(); Cmd(0x03CB).F(f.x).F(f.y).F(f.z).Run(); Cmd(0x02E4).S(f.scene).Run();
        Go(SC_LOAD, now); break;
    case SC_LOAD:
        if (Cmd(0x06B9).Run()) {
            Cmd(0x0244).F(f.x).F(f.y).F(f.z).Run(); Cmd(0x016A).I(1000).I(1).Run(); Cmd(0x03AD).I(0).Run(); Cmd(0x02E7).Run(); scene.played = true; Go(SC_SHOW, now);
        } else if (t > 20000) DinnerBack(ped, now, false);
        break;
    case SC_SHOW:
        if (t < 500 || (!Cmd(0x02E9).Run() && t < 180000)) break;
        Cmd(0x016A).I(800).I(0).Run(); Go(SC_OUT, now); break;
    case SC_OUT: if (!fading) DinnerBack(ped, now, true); break;
    default: break;
    }
}

static void ForgetLove() { love.Reset(); walk.Reset(); clasp.Reset(); shot.Reset(); scene = SceneData(); handsAt = 0; loveKey.hit = handsKey.hit = loveTwice = false; }
static void TickLove(uint32_t now, uint8_t* ped, bool playing, bool mission, int stars) {
    bool key = loveKey.hit, hold = handsKey.hit, two = loveTwice; loveKey.hit = handsKey.hit = loveTwice = false; if (InScene()) return;
    uint8_t* c = PedOf(Mate()); LoveInput in = {}; bool own = pilot.mode != PI_NONE || npcGun || fetch_.on || fire.Active();
    in.ms = now; in.key = key && !glide.on; in.hold = hold && !glide.on; in.twice = two && !glide.on; in.with = callD.st == Call::WITH && c && Life(c) > 0.f && !own; in.playing = playing; in.mission = mission; in.date = (Mem<int>(SCRIPT + 390 * 4) & 0x22) != 0;
    in.outside = Mem<int>(0xB72914) == 0; in.cj = !swap_.Active(); in.stars = stars; in.bond = AnyBond() ? bonds[callD.who].s.value : 100.f; in.money = Mem<int>(0xB7CE50); in.door = -1; in.dist = 999;
    if (c) {
        Vec me = Pos(ped), it = Pos(c); in.feet = OnFeet(ped) && OnFeet(c); in.dist = Dist(me, it); in.speed = MetersPerSecond(ped); in.sprint = Mem<int16_t>(0xB73458 + 0x20) != 0;
        in.clear = in.dist < 6.f && FreeLine({me.x, me.y, me.z + .4f}, {it.x, it.y, it.z + .4f});
        if (in.outside) in.door = DoorNear(me.x, me.y, me.z, 6.f);
        if (love.on) { in.armed = now - handsAt > 500 && GunOf(ped) > 0; in.hurt = Life(ped) < handsLife[0] - .5f || Life(c) < handsLife[1] - .5f; handsLife[0] = Life(ped); handsLife[1] = Life(c); }
    }
    if (in.hold && !love.on && love.cfg.hands && in.with && in.feet && !in.stars && playing && !mission && !in.date && !in.clear && in.dist <= 6.f && in.bond >= love.cfg.minHands) {
        in.hold = false; handsWant = now ? now : 1; stay.Reset(); char t[80]; snprintf(t, sizeof t, T("%s%s esta vindo."), swap_.Active() ? T("O ") : T("A "), swap_.Active() ? "CJ" : Name()); Say(t);
        Cmd(0x06C9).I(Mate()).Run(); Cmd(0x05D9).I(Mate()).I(PedRef(ped)).I(8000).F(1.3f).Run(); Log("t=%u maos dadas: algo no caminho, da a volta, dist %.1f", now, in.dist);
    }
    if (handsWant) {
        if (stay.st || fetch_.on || off.on) handsWant = 0; // outra ordem ja vale
        else if (in.key || in.twice || !in.with || !in.feet || in.stars || !playing || mission || now - handsWant > 8000) { handsWant = 0; if (c && Life(c) > 0.f && !CarOf(c)) Cmd(0x0687).I(Mate()).Run(); }
        else if (in.clear && in.dist < 2.5f) { handsWant = 0; in.hold = true; }
    }
    if (love.on && playing && AnyBond()) { static uint32_t last; uint32_t dt = now - last; last = now; if (dt < 1000) bonds[callD.who].Add(love.cfg.perMinute * dt / 60000.f); }
    bool held = love.on; LoveOut o = love.Step(in); char b[200]; const char *who = swap_.Active() ? T("O CJ") : Name();
    if (o.act == LV_TAKE || o.act == LV_KISS || o.act == LV_DINNER || o.act == LV_FUN) stay.Reset(); // ela deixa de esperar
    switch (o.act) {
    case LV_TAKE:   HandsStart(ped, now); break;
    case LV_LET:    if (!in.hold) Log("t=%u maos: dist %.1f, chao %d, missao %d, encontro %d, no controle %d", now, in.dist, in.feet, mission, in.date, playing);
        HandsStop(in.hold ? "soltou" : in.stars ? "policia" : in.hurt ? "machucado" : in.armed ? "arma na mao" : in.sprint ? "correu" : !in.with ? "ela nao esta livre" : !in.feet ? "fora do chao" : "separados"); break;
    case LV_KISS:   if (held) HandsStop("beijo"); KissStart(ped, now, held); break;
    case LV_FUN: {
        static int last = K_TALK; last = K_FLOWERS + (last - K_FLOWERS + 1 + (int)(now / 17 % 2)) % 3; // nunca a mesma duas vezes seguidas
        if (held) HandsStop("interacao"); KissStart(ped, now, held, last); break; }
    case LV_DINNER: if (held) HandsStop("jantar"); DinnerStart(ped, now, in.door); break;
    default: break;
    }
    if (o.msg == LM_NONE) return;
    char k[50], m[50]; snprintf(k, sizeof k, "%s", loveKey.Label()); snprintf(m, sizeof m, "%s", handsKey.Label());
    switch (o.msg) {
    case LM_TAKEN:   { static bool once; if (once) return; once = true; snprintf(b, sizeof b, T("~y~%s~w~ de novo solta as maos."), m); break; }
    case LM_HINT:    snprintf(b, sizeof b, T("~y~%s~w~: beijo; dois toques, surpresa. ~y~%s~w~: maos dadas."), k, m); break;
    case LM_DOOR:    snprintf(b, sizeof b, T("~y~%s~w~: jantar com a %s por ~g~$%d~w~."), k, Name(), love.cfg.price); break;
    case LM_CALL:    if (callD.st == Call::WITH && c) { if (swap_.Active()) snprintf(b, sizeof b, T("O CJ esta longe ou ocupado agora.")); else snprintf(b, sizeof b, T("A %s esta longe ou ocupada agora. ~y~%s~w~ chama."), Name(), handsKey.Label()); }
        else if (Dating(callD.who)) snprintf(b, sizeof b, T("Chame uma namorada primeiro, com ~y~%s~w~."), handsKey.Label()); else snprintf(b, sizeof b, T("Voce ainda nao tem namorada para chamar.")); break;
    case LM_STARS:   snprintf(b, sizeof b, T("Com a policia atras, agora nao.")); break;
    case LM_FOOT:    snprintf(b, sizeof b, T("Os dois precisam estar a pe.")); break;
    case LM_FAR:     if (in.dist <= 6.f) snprintf(b, sizeof b, T("Tem algo entre voces.")); else snprintf(b, sizeof b, T("%s esta longe demais."), who);
        break;
    case LM_LOW:     snprintf(b, sizeof b, T("A %s ainda nao quer. Vinculo: ~r~%d~w~, precisa de %d."), Name(), (int)(in.bond + .5f), o.need); break;
    case LM_MONEY:   snprintf(b, sizeof b, T("O jantar custa ~r~$%d~w~."), o.need); break;
    case LM_ONLY_CJ: snprintf(b, sizeof b, T("Para jantar, volte para o CJ.")); break;
    default:         snprintf(b, sizeof b, T("Agora nao da.")); break;
    }
    Say(b);
}
// Todo quadro: o passo ao lado, os bracos e as cenas
static void LoveFrame() {
    uint8_t* ped = FindPlayerPed(-1); static uint32_t last; uint32_t now = Mem<uint32_t>(0xB7CB84), dt = now - last; last = now;
    if (!ped || !dt || pendingLoad) return; // jogo pausado
    if (scene.st >= SC_FADE) DinnerFrame(ped, now); else if (InScene()) KissFrame(ped, now); else HandsFrame(ped, now, dt / 1000.f);
}
