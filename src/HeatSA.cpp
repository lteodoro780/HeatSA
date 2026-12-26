// HeatSA v1.2 - zona quente, Heat do veiculo e do personagem para GTA SA 1.0 US
#include <windows.h>
#include <cstdio>
#include <cstdarg>
#include <cstring>
#include <initializer_list>
#include "logic.h"
#include "device.h"
#include "icons.h"
#include "texts.h"

template <class T> static T& Mem(uintptr_t a) { return *reinterpret_cast<T*>(a); }
struct Vec { float x, y, z; };
struct GRect { float minX, maxY, maxX, minY; }; // ordem usada pelos territorios em 0x586707
struct Pool { uint8_t* obj; uint8_t* flags; int size; };

static auto FindPlayerPed     = (uint8_t* (__cdecl*)(int))0x56E210;
static auto FindPlayerWanted  = (uint8_t* (__cdecl*)(int))0x56E230;
static auto DrawAreaOnRadar   = (void (__cdecl*)(const GRect*, const uint8_t*, bool))0x5853D0;
static auto DrawRect          = (void (__cdecl*)(const float*, const uint8_t*))0x727B60;
static auto SetHelpMessage    = (void (__cdecl*)(const char*, bool, bool, bool))0x588BE0;
static auto IsOnMission       = (bool (__cdecl*)())0x464D50;
static auto LineOfSightClear  = (bool (__cdecl*)(const Vec*, const Vec*, bool, bool, bool, bool, bool, bool, bool))0x56A490;
static auto SetWantedNoDrop   = (void (__thiscall*)(void*, int))0x562570;

static auto IsBalaclava       = (bool (__thiscall*)(void*))0x5A7950;

static Heat heat; static Bond bonds[GIRLS]; static Call callD; static Menu menu;
static char iniPath[MAX_PATH], logPath[MAX_PATH], modDir[MAX_PATH]; static bool saveFailed, showDot = true;
static SaveFile loaded; static char notice[160]; static uint32_t noticeAt; static int pendingLoad; // 1 = save sem Heat, 2 = com Heat em 'loaded'
static uint32_t lastStep; static bool visible; static uint8_t* lastPed;

static void Log(const char* f, ...) {
    if (FILE* h = fopen(logPath, "a")) { va_list v; va_start(v, f); vfprintf(h, f, v); va_end(v); fputc('\n', h); fclose(h); }
}
static Vec Pos(uint8_t* e) { uint8_t* m = Mem<uint8_t*>((uintptr_t)e + 0x14); return m ? *(Vec*)(m + 0x30) : *(Vec*)(e + 4); }
static uint8_t* CarOf(uint8_t* ped) { return (Mem<uint32_t>((uintptr_t)ped + 0x46C) & 0x100) ? Mem<uint8_t*>((uintptr_t)ped + 0x58C) : nullptr; }
static int VehicleRef(uint8_t* v) {
    Pool* p = Mem<Pool*>(0xB74494); int i = (int)((v - p->obj) / 0xA18);
    return i >= 0 && i < p->size && !(p->flags[i] & 0x80) ? (i << 8) | p->flags[i] : -1; // 0x80: vaga livre, o carro ja foi apagado
}

// Distancia do policial mais proximo que esta vendo o CJ, ou -1
static float NearestCop(uint8_t* player) {
    Pool* p = Mem<Pool*>(0xB74490); float best = -1.f; if (!p) return best;
    Vec me = Pos(player); me.z += 0.6f; int rays = 0; float r = heat.cfg.sightRange;
    for (int i = 0; i < p->size && rays < 8; i++) {
        if (p->flags[i] & 0x80) continue;
        uint8_t* c = p->obj + i * 0x7C4; uintptr_t a = (uintptr_t)c;
        if (c == player || Mem<int>(a + 0x598) != 6 || Mem<float>(a + 0x540) <= 0.f) continue;
        int st = Mem<int>(a + 0x530); if (st == 54 || st == 55) continue;
        uint8_t* body = CarOf(c); if (!body) body = c;
        uint8_t* m = Mem<uint8_t*>((uintptr_t)body + 0x14); if (!m) continue;
        Vec e = Pos(body); e.z += 0.7f; float dx = me.x - e.x, dy = me.y - e.y, dz = me.z - e.z;
        float d2 = dx * dx + dy * dy + dz * dz; if (d2 > r * r) continue;
        float d = std::sqrt(d2); if (best >= 0 && d >= best) continue;
        float fx = Mem<float>((uintptr_t)m + 0x10), fy = Mem<float>((uintptr_t)m + 0x14);
        if (d2 > 9.f && dx * fx + dy * fy < 0.4f * d) continue; // cone de ~130 graus
        rays++;
        if (LineOfSightClear(&e, &me, true, false, false, false, false, true, false)) best = d;
    }
    return best;
}

// Resumo do visual atual. As pecas sao comparadas pelos codigos de modelo e textura do jogo.
static uint32_t Hash(uint32_t h, uint32_t v) { return (h ^ v) * 16777619u; }
static void ReadLook(uint8_t* ped, uint32_t* sig) {
    uint8_t* data = Mem<uint8_t*>((uintptr_t)ped + 0x480);
    uint32_t* d = data ? Mem<uint32_t*>((uintptr_t)data + 4) : nullptr;
    sig[CLOTHES] = sig[FACE] = sig[WEAPON] = 0;
    if (d) {
        const uint32_t *model = d, *tex = d + 10; bool mask = IsBalaclava(d);
        uint32_t c = 2166136261u; c = Hash(c, model[0]); c = Hash(c, tex[0]); c = Hash(c, model[3]); c = Hash(c, tex[2]);
        if (!mask) { c = Hash(c, model[9]); c = Hash(c, tex[17]); } // roupa de corpo inteiro
        uint32_t f = 2166136261u; f = Hash(f, model[1]); f = Hash(f, tex[1]); f = Hash(f, model[7]); f = Hash(f, tex[15]); f = Hash(f, model[8]); f = Hash(f, tex[16]);
        sig[CLOTHES] = c | 1; sig[FACE] = mask ? 0 : f | 1;
    }
    uint32_t slot = Mem<uint8_t>((uintptr_t)ped + 0x718);
    if (slot < 13) {
        uint32_t w = Mem<uint32_t>((uintptr_t)ped + 0x5A0 + slot * 0x1C);
        if ((w >= 16 && w <= 18) || (w >= 22 && w <= 39)) sig[WEAPON] = w; // armas de fogo e explosivos
    }
}

static const int MODEL[GIRLS] = {195, 192, 191, 190, 193, 194};
static const char* const NAME[GIRLS] = {"Denise", "Michelle", "Helena", "Barbara", "Katie", "Millie"};
static int GirlOf(int model) { for (int i = 0; i < GIRLS; i++) if (MODEL[i] == model) return i; return -1; }
static int ModelOf(uint8_t* c) { return Mem<uint16_t>((uintptr_t)c + 0x22); }
static int denise = -1, deniseModel = -1; // o modelo com que ela nasceu: outro mod pode trocar por uma variacao
static bool AnyBond() { return bonds[0].cfg.on; }

// Namoradas criadas pelos scripts do jogo ou pelo mod, vivas e a ate 15 m do CJ: bit n = namorada n
static const uintptr_t SCRIPT = 0xA49960; // variaveis globais do main.scm, que o jogo ja guarda no save
static int GirlsNear(uint8_t* player) {
    Pool* p = Mem<Pool*>(0xB74490); int found = 0; if (!p) return 0;
    uint8_t* mine = CarOf(player); Vec me = Pos(player);
    for (int i = 0; i < p->size; i++) {
        if (p->flags[i] & 0x80) continue;
        uint8_t* c = p->obj + i * 0x7C4; uintptr_t a = (uintptr_t)c;
        int g = denise >= 0 && c == p->obj + (denise >> 8) * 0x7C4 && p->flags[denise >> 8] == (denise & 0xFF) ? callD.who : GirlOf(Mem<uint16_t>(a + 0x22)); if (c == player || g < 0 || Mem<uint8_t>(a + 0x484) != 2 || Mem<float>(a + 0x540) <= 0.f) continue;
        uint8_t* car = CarOf(c); if (car && car == mine) { found |= 1 << g; continue; }
        Vec e = Pos(car ? car : c); float dx = me.x - e.x, dy = me.y - e.y, dz = me.z - e.z;
        if (dx * dx + dy * dy + dz * dz <= 15.f * 15.f) found |= 1 << g;
    }
    return found;
}

static void FixFxsFuncs();
static int Clock() { return Mem<uint8_t>(0xB70153) * 60 + Mem<uint8_t>(0xB70152); }
// O jogo descarta qualquer ajuda enquanto mostra o texto da oficina ou um titulo grande: o aviso espera a vez
static char held[200]; static uint32_t heldAt;
static bool HelpFree() { return !Mem<uint8_t>(0x96C014) && !Mem<uint8_t>(0xBAAEC0); }
// Nos textos, o nome de um atalho vai como um sinal (ver HotKey::Label) e so vira tecla ou botao na hora de mostrar
static void WithKeys(const char* t, char (&out)[256]);
static char shown[256], shownRaw[200];
static void ShowHelp(const char* t) { char b[256]; WithKeys(t, b); size_t n = 0; while (t[n] && n < sizeof shownRaw - 1) { shownRaw[n] = t[n]; n++; } shownRaw[n] = 0; memcpy(shown, b, sizeof shown); SetHelpMessage(b, true, false, false); }
static void Help(const char* t) {
    held[0] = 0; if (HelpFree()) { ShowHelp(t); return; }
    snprintf(held, sizeof held, "%s", t); heldAt = Mem<uint32_t>(0xB7CB84);
}
static void HelpHeld(uint32_t now) {
    if (!held[0]) return;
    if (now - heldAt > 15000) { held[0] = 0; return; } // ja nao interessa, ou outro save foi carregado
    if (HelpFree()) { Log("t=%u aviso que esperava: %.40s", now, held); ShowHelp(held); held[0] = 0; }
}
static void Say(const char* t) { if (heat.cfg.showMessages) Help(t); }

// Avisos do vinculo esperam as ajudas do proprio jogo sairem da tela
static void Notice(uint32_t now, const char* f, ...) { va_list v; va_start(v, f); vsnprintf(notice, sizeof notice, f, v); va_end(v); noticeAt = now; }
static int Progress(int g) { return Mem<int>(SCRIPT + (359 + g) * 4); }
static bool Dating(int g) { return (Mem<int>(SCRIPT + 406 * 4) >> g & 1) && Progress(g) > -99; }
static void Names(int mask, char* out, size_t n) { // "Denise, Katie e Millie"
    out[0] = 0; int left = 0; for (int i = 0; i < GIRLS; i++) left += mask >> i & 1;
    for (int i = 0, k = 0; i < GIRLS; i++) if (mask >> i & 1) { size_t l = strlen(out); snprintf(out + l, n - l, "%s%s", !k ? "" : k == left - 1 ? T(" e ") : ", ", NAME[i]); k++; }
}
static void TickBond(uint32_t now, int near_, bool mission) { // near_: bit n = a namorada n esta junto
    if (!AnyBond()) return;
    static int missing, dropped; int met = 0, many = 0; if (!notice[0]) missing = dropped = 0;
    for (int g = 0; g < GIRLS; g++) many += Dating(g);
    for (int g = 0; g < GIRLS; g++) {
        Bond& bond = bonds[g];
        BondInput in = {now, Clock(), Dating(g), (near_ >> g & 1) != 0, mission, Mem<int>(0xB79000 + (188 - 120) * 4), Progress(g), many};
        BondEvent e = bond.Step(in); int v = (int)(bond.s.value + .5f);
        static const char* const names[] = {"", "comecou", "separaram", "aviso", "queda"};
        if (e) Log("t=%u vinculo %s %s: %d, sem ver ha %.0f min, progresso original %d", now, NAME[g], names[e], v, bond.s.absent, Progress(g));
        int left = (int)((bond.cfg.dropDays * 1440.f - bond.s.absent) / 60.f + .99f); char who[64];
        switch (e) {
        case BOND_MET:
            met++;
            if (met == 1) Notice(now, T("Vinculo com a %s: ~g~%d~w~ de 100. Passe tempo com ela para aumentar."), NAME[g], v);
            else Notice(now, T("Agora cada namorada tem o seu ~g~vinculo~w~ e pode ser chamada pela lista."));
            break;
        case BOND_LEFT: Notice(now, T("Vinculo com a %s: ~g~%d~w~ de 100 (%s)."), NAME[g], v, T(Bond::Level(bond.s.value))); break;
        case BOND_WARN:
            missing |= 1 << g; Names(missing, who, sizeof who);
            if (missing == 1 << g) Notice(now, T("A %s sente a sua falta. Saia com ela em ate ~r~%d horas~w~ ou o vinculo vai cair."), who, left > 1 ? left : 1);
            else Notice(now, T("%s sentem a sua falta. Saia com elas ou o vinculo ~r~vai cair~w~."), who);
            break;
        case BOND_DROP:
            dropped |= 1 << g; Names(dropped, who, sizeof who);
            if (dropped == 1 << g) Notice(now, T("O vinculo com a %s caiu para ~r~%d~w~. Faz tempo que voces nao saem."), who, v);
            else Notice(now, T("O vinculo ~r~caiu~w~ com %s. Faz tempo que voces nao saem."), who);
            break;
        default: break;
        }
    }
    if (!notice[0] || mission) return;
    if (now - noticeAt > 120000) { notice[0] = 0; return; }
    if (now - noticeAt >= 1000 && !Mem<int>(0xBAA474)) { Say(notice); notice[0] = 0; }
}

// Comandos do proprio jogo, os mesmos do main.scm: monta um comando, executa e le o resultado
struct Cmd {
    uint8_t code[96]; int n = 0; alignas(4) uint8_t thread[0x400];
    explicit Cmd(uint16_t op) { memcpy(code, &op, 2); n = 2; }
    Cmd& I(int v)   { code[n++] = 1; memcpy(code + n, &v, 4); n += 4; return *this; }
    Cmd& F(float v) { code[n++] = 6; memcpy(code + n, &v, 4); n += 4; return *this; }
    Cmd& S(const char* t) { int l = (int)strlen(t); if (l < 8) { code[n++] = 9; memset(code + n, 0, 8); memcpy(code + n, t, l); n += 8; } else { code[n++] = 0x0E; code[n++] = (uint8_t)l; memcpy(code + n, t, l); n += l; } return *this; } // texto curto ou com tamanho
    Cmd& Out(uint16_t slot) { code[n++] = 3; memcpy(code + n, &slot, 2); n += 2; return *this; }
    bool Run() {
        memset(thread, 0, sizeof thread); memcpy(thread + 8, "heatsa", 7);
        *(uint8_t**)(thread + 0x10) = *(uint8_t**)(thread + 0x14) = code; thread[0xC4] = 1;
        ((char (__thiscall*)(void*))0x469EB0)(thread); return thread[0xC5] != 0;
    }
    template <class T> T Get(int slot) { return *(T*)(thread + 0x3C + slot * 4); }
};
static const int UZI = 28, UZI_MODEL = 352;
// denise: a namorada que esta com o CJ, seja qual for; quem ela e fica em callD.who
static int Model() { return MODEL[callD.who]; }
static const char* Name() { return NAME[callD.who]; }
struct HotKey { int key, pad; char name[48]; bool down, hit; int pad2; char name2[48]; char mark[2];
    const char* Label() const { return mark; } // um sinal, que WithKeys troca
    const char* Shown(bool usePad) const { static char k[2]; k[0] = (char)key; return usePad && pad ? PadName(name) : k; } };
static HotKey callKey = {'J', 0x84, "R3+ESQUERDA", false, false, 0, "NAO", "\1"}, swapKey = {'K', 0x88, "R3+DIREITA", false, false, 0, "NAO", "\2"},
    loveKey = {'L', 0x81, "R3+CIMA", false, false, 0, "NAO", "\3"}, handsKey = {'O', 0x82, "R3+BAIXO", false, false, 0, "NAO", "\4"};
static bool callHold, loveTwice; static Press callPress; static Taps loveTaps; // segurar o botao de afastar: vai embora
static Ride ride; static bool rideCan, rideAsk; // com a namorada: segurar o botao de entrar, perto do carro do CJ
static uint8_t* PedOf(int h) { Pool* p = Mem<Pool*>(0xB74490); return p && h >= 0 && (h >> 8) < p->size && p->flags[h >> 8] == (h & 0xFF) ? p->obj + (h >> 8) * 0x7C4 : nullptr; }
static int PedRef(uint8_t* c) { Pool* p = Mem<Pool*>(0xB74490); int i = (int)((c - p->obj) / 0x7C4); return (i << 8) | p->flags[i]; }
static float Dist(const Vec& a, const Vec& b) { float x = a.x - b.x, y = a.y - b.y, z = a.z - b.z; return std::sqrt(x * x + y * y + z * z); }
static bool Loaded(int model) { return Cmd(0x0248).I(model).Run(); }

static float Heading(uint8_t* c) { return Mem<float>((uintptr_t)c + 0x558) * 57.29578f; }
// Onde alguem esta: num veiculo (seat -1 = motorista) ou no chao
struct Place { uint8_t* car; int seat; Vec pos; float heading; };
static Place PlaceOf(uint8_t* c) {
    Place p = {CarOf(c), -1, Pos(c), Heading(c)};
    if (p.car && Mem<uint8_t*>((uintptr_t)p.car + 0x460) != c) for (int i = 0; i < 8; i++) if (Mem<uint8_t*>((uintptr_t)p.car + 0x464 + i * 4) == c) p.seat = i;
    return p;
}
// Por um pedestre num lugar apaga os carros encostados nele, menos os de missao. Numa troca, era o carro de onde o CJ tinha acabado de sair
struct SaveCars {
    uint8_t* car[64]; uint8_t was[64]; int n = 0;
    explicit SaveCars(const Vec& at) {
        Pool* p = Mem<Pool*>(0xB74494);
        for (int i = 0; p && i < p->size && n < 64; i++) {
            if (p->flags[i] & 0x80) continue;
            uint8_t* v = p->obj + i * 0xA18; uint8_t& by = Mem<uint8_t>((uintptr_t)v + 0x4A4); if (by == 2 || Dist(Pos(v), at) > 25.f) continue;
            car[n] = v; was[n++] = by; by = 2; // so durante o comando: a contagem de carros do jogo nao muda
        }
    }
    ~SaveCars() { for (int i = 0; i < n; i++) Mem<uint8_t>((uintptr_t)car[i] + 0x4A4) = was[i]; }
};
static Place Ground(const Vec& at, float heading) { return {nullptr, -1, at, heading}; }
// Cria um parceiro com os mesmos ajustes que o jogo usa para os da Grove nas missoes
static int MakePed(int type, int model, Place at, int weapon, int health) {
    int h; if (at.car && VehicleRef(at.car) < 0) { Log("ERRO: o carro sumiu durante a troca"); at.car = nullptr; }
    if (at.car && at.seat < 0) { Cmd c(0x0129); c.I(VehicleRef(at.car)).I(type).I(model).Out(0).Run(); h = c.Get<int>(0); }
    else if (at.car) { Cmd c(0x01C8); c.I(VehicleRef(at.car)).I(type).I(model).I(at.seat).Out(0).Run(); h = c.Get<int>(0); }
    else { SaveCars keep(at.pos); Cmd c(0x009A); c.I(type).I(model).F(at.pos.x).F(at.pos.y).F(at.pos.z - 1.f).Out(0).Run(); h = c.Get<int>(0); } // o jogo soma 1 metro
    if (!PedOf(h)) return -1;
    if (!at.car) Cmd(0x0173).I(h).F(at.heading).Run();
    Cmd(0x060B).I(h).I(65542).Run();
    if (weapon) Cmd(0x01B2).I(h).I(weapon).I(30000).Run();
    Cmd(0x02E2).I(h).I(70).Run();
    Cmd(0x08AF).I(h).I(300).Run(); Cmd(0x0223).I(h).I(health).Run();
    Cmd(0x02AB).I(h).I(0).I(0).I(0).I(1).I(0).Run(); // um atropelamento matava na hora
    Cmd(0x0588).I(h).I(1).Run(); // longe do jogador, o chao dele continua carregado
    Cmd(0x0568).I(h).I(1).Run(); Cmd(0x0446).I(h).I(0).Run();
    return h;
}
static bool OnFeet(uint8_t* c);
// Um pedestre comum da rua, vivo e a pe
static bool Bystander(uint8_t* c) {
    uintptr_t a = (uintptr_t)c; int st = Mem<int>(a + 0x530);
    return Mem<uint8_t>(a + 0x484) == 1 && Mem<float>(a + 0x540) > 0.f && st != 54 && st != 55 && !CarOf(c) && Mem<void*>(a + 0x14);
}
// Os pontos de calcada sao os mesmos em que grupos de pedestres param para conversar: no meio deles, ela nao saia do lugar
static bool Crowded(const Vec& v) {
    Pool* p = Mem<Pool*>(0xB74490);
    for (int i = 0; p && i < p->size; i++) if (!(p->flags[i] & 0x80)) { uint8_t* c = p->obj + i * 0x7C4; if (Bystander(c) && Dist(Pos(c), {v.x, v.y, v.z + 1.f}) < 3.f) return true; }
    return false;
}
static bool SpawnDenise(uint8_t* ped) {
    if (!Loaded(Model()) || !Loaded(UZI_MODEL)) return false;
    Vec me = Pos(ped), at = {0, 0, 0}; bool found = false;
    // Quanto mais demora, menos exigente: calcada fora da tela, qualquer calcada, rua por perto e, por ultimo, logo atras do jogador
    uint32_t late = Mem<uint32_t>(0xB7CB84) - callD.since; int last = late < 12000 ? 2 : late < 16000 ? 4 : 5; const char* where = "calcada";
    for (int pass = 0; pass < last && pass < 4 && !found; pass++) for (int i = 0; i < 8 && !found; i++) {
        float a = i * 0.7853982f, ring = pass < 2 ? 32.f : 60.f, top = pass < 2 ? 50.f : 90.f, step = pass < 2 ? 8.f : 20.f;
        Cmd c(pass < 3 ? 0x02C0 : 0x02C1); c.F(me.x + ring * std::cos(a)).F(me.y + ring * std::sin(a)).F(me.z).Out(0).Out(1).Out(2);
        if (!c.Run() && pass < 3) continue;
        Vec v = {c.Get<float>(0), c.Get<float>(1), c.Get<float>(2)}; float d = Dist(v, me);
        if (d < 15 || d > top || std::fabs(v.z - me.z) > step) continue;
        if (!pass && Cmd(0x00C2).F(v.x).F(v.y).F(v.z + 1).F(2).Run()) continue;
        if (pass < 3 && Crowded(v)) continue;
        at = v; found = true; if (pass == 3) where = "rua";
    }
    if (!found && last == 5 && OnFeet(ped)) { float a = Heading(ped) / 57.29578f; at = {me.x + std::sin(a) * 2.f, me.y - std::cos(a) * 2.f, me.z - 1.f}; found = true; where = "atras do jogador"; }
    if (!found) return false;
    at.z += 1.f; denise = MakePed(5, Model(), Ground(at, 0), UZI, 300);
    if (denise < 0) return false;
    deniseModel = ModelOf(PedOf(denise));
    Log("t=%u %s chegou a %.0f m, %s", Mem<uint32_t>(0xB7CB84), Name(), Dist(at, me), where);
    return true;
}
static void ReleaseModels() { Cmd(0x0249).I(Model()).Run(); Cmd(0x0249).I(UZI_MODEL).Run(); }
static void Join(int who) {
    Cmd g(0x07AF); g.I(0).Out(0).Run(); int group = g.Get<int>(0);
    if (Cmd(0x06EE).I(who).I(group).Run()) return;
    Cmd(0x0940).I(group).I(1).Run(); Cmd(0x0631).I(group).I(who).Run();
}
static int HeistRules();
static void DeniseJoin() { Join(denise); }
static void HandsStop(const char* why); static void HandsAgain(uint32_t now); static float HandsSide();
static void DeniseLeave(bool now) {
    HandsStop("ela foi embora");
    uint8_t* d = PedOf(denise); if (!d) { denise = -1; return; }
    Cmd(0x06C9).I(denise).Run();
    if (now) Cmd(0x009B).I(denise).Run();
    else if (CarOf(d)) { Cmd(0x0633).I(denise).Run(); Cmd(0x01C2).I(denise).Run(); }
    else Cmd(0x034F).I(denise).Run();
    denise = -1;
}
struct PadState { DWORD packet; WORD buttons; BYTE lt, rt; SHORT stick[4]; }; // XINPUT_STATE
static DWORD (WINAPI* PadGet)(DWORD, PadState*); static bool padTried;
static int padIndex = -1; static DWORD padScan; static bool padUsed; // padUsed: o jogo recebeu algo que so um controle manda
static bool HasPad() { return padIndex >= 0 || padUsed; }
static Device device; static bool padActive; // device: o que esta em uso agora, para os avisos
static bool UsingPad() { return device.pad; }
static void WithKeys(const char* t, char (&out)[256]) {
    size_t n = 0;
    for (; *t && n < sizeof out - 1; t++) {
        if (*t < 1 || *t > 4) { out[n++] = *t; continue; }
        const HotKey* all[] = {&callKey, &swapKey, &loveKey, &handsKey};
        for (const char* k = all[*t - 1]->Shown(UsingPad()); *k && n < sizeof out - 1; ) out[n++] = *k++;
    }
    out[n] = 0;
}
static void WatchDevice(bool front) { // logo depois de ler o controle
    static DWORD at; static bool key; DWORD t = GetTickCount(); if (!front) return;
    if (!at || t - at >= 40) { at = t ? t : 1; key = KeyInUse(); }
    const int16_t* g = (const int16_t*)0xB73458; if (!key && !device.keyed && ((GameButtons(g) & 0xC0) || g[2] || g[3])) padUsed = true;
    static bool first = true; bool changed = device.Step(t, key, padActive, GameInUse(g), padIndex >= 0);
    static int told; if ((changed || first) && told < 40) { told++; Log("em uso: %s", device.pad ? "controle" : "teclado"); }
    first = false; if (!changed) return;
    char b[256]; WithKeys(shownRaw, b); if (ReplaceHelp(shown, b)) memcpy(shown, b, sizeof shown);
}

static int PadButtons() {
    if (!callKey.pad && !swapKey.pad && !loveKey.pad && !handsKey.pad && !callKey.pad2 && !swapKey.pad2 && !loveKey.pad2 && !handsKey.pad2) return 0;
    if (!PadGet && !padTried) {
        padTried = true; HMODULE m = nullptr;
        for (const char* n : {"xinput1_3.dll", "xinput1_4.dll", "xinput9_1_0.dll"}) if (!m) m = GetModuleHandleA(n); // a mesma que o GInput ja usa
        for (const char* n : {"xinput1_4.dll", "xinput1_3.dll", "xinput9_1_0.dll"}) if (!m) m = LoadLibraryA(n);
        if (m) PadGet = reinterpret_cast<decltype(PadGet)>(reinterpret_cast<void*>(GetProcAddress(m, "XInputGetState")));
        Log(PadGet ? "ok: controle, atalhos %s, %s, %s e %s" : "sem XInput, atalhos %s, %s, %s e %s so pelo jogo", callKey.name, swapKey.name, loveKey.name, handsKey.name);
    }
    int all = 0; static int loggedAs = -2; padActive = false;
    if (PadGet) { // soma os controles: com o Steam Link podem aparecer dois, e o primeiro pode ser o que esta parado
        static bool on[4]; DWORD t = GetTickCount(); bool scan = !padScan || t - padScan >= 3000; if (scan) padScan = t ? t : 1; // procurar controle desligado e lento
        int first = -1;
        for (int i = 0; i < 4; i++) {
            PadState p = {}; if (!on[i] && !scan) continue;
            on[i] = !PadGet(i, &p); if (!on[i]) continue;
            if (first < 0) first = i;
            if (PadInUse(p.buttons, p.lt, p.rt, p.stick)) padActive = true;
            all |= p.buttons | (p.lt > 100 ? PAD_LT : 0) | (p.rt > 100 ? PAD_RT : 0) | StickAsArrow(p.buttons, p.stick[2]);
        }
        padIndex = first;
    }
    // Controle de PS4 nao aparece no XInput: o GInput le direto e entrega ao jogo. Por isso valem tambem os botoes que o jogo recebeu
    const int16_t* g = (const int16_t*)0xB73458; all |= GameButtons(g);
    if (loggedAs != padIndex) { loggedAs = padIndex; Log(padIndex < 0 ? "controle: nenhum pelo XInput, valem os botoes que o jogo recebe" : "controle: XInput na posicao %d", padIndex); }
    return all;
}
static bool gunHit, exitHit, shockGave; static Shock shock; static Shock::Who company; // company: quem esta com o jogador
static void PollKey() {
    DWORD pid = 0; HWND w = GetForegroundWindow(); if (w) GetWindowThreadProcessId(w, &pid);
    bool front = pid == GetCurrentProcessId(); int pad = front ? PadButtons() : 0; WatchDevice(front);
    static int padWas; int hits = pad & ~padWas; padWas = pad;
    static int seen; if ((hits & 0xE0) && seen < 60) { seen++; Log("controle: apertou %03X, no jogo %03X", pad, GameButtons((const int16_t*)0xB73458)); } // para achar a causa se um atalho nao responder
    if (menu.open) {
        static bool was[GIRLS]; int keys = 0, digit = 0;
        if (!(pad & 0xA0)) keys = (hits & 1 ? Menu::UP : 0) | (hits & 2 ? Menu::DOWN : 0) | (hits & 0x1008 ? Menu::OK : 0) | (hits & 4 ? Menu::CLOSE : 0); // com R3 ou BACK apertado e atalho, nao lista
        for (int i = 0; i < GIRLS; i++) { bool d = front && (GetAsyncKeyState('1' + i) & 0x8000); if (d && !was[i]) digit = i + 1; was[i] = d; }
        menu.Press(keys, digit, Mem<uint32_t>(0xB7CB84));
        for (int o = 0x10; o <= 0x16; o += 2) Mem<int16_t>(0xB73458 + o) = 0; // as setas nao trocam o radio com a lista aberta
    }
    const uintptr_t game = 0xB73458; // comandos ja traduzidos pelo jogo, de teclado, mouse ou controle
    if (Mem<int16_t>(game + 0x08) || Mem<int16_t>(game + 0x0C) || Mem<int16_t>(game + 0x22)) gunHit = true;
    if (Mem<int16_t>(game + 0x1E)) exitHit = true;
    switch (ride.Step(GetTickCount(), front && Mem<int16_t>(game + 0x1E) != 0, rideCan)) {
    case Ride::SEAT: rideAsk = true; // sem break
    case Ride::HIDE: Mem<int16_t>(game + 0x1E) = 0; break;
    case Ride::TAP:  Mem<int16_t>(game + 0x1E) = 255; break;
    default: break;
    }
    // A pe, o R3 do jogo olha para tras e as setas dao ordens ao grupo. Num atalho nada disso acontece; o R3 sozinho so espera um instante.
    // A seta do atalho continua escondida do jogo ate ser solta, senao valeria como apertada de novo
    static int eaten; DWORD tick = GetTickCount(); uint8_t* me = FindPlayerPed(-1);
    if (pad & 0xA0) eaten |= pad & 0xF;
    eaten &= pad; if (HasPad()) for (int i = 0; i < 4; i++) if (eaten >> i & 1) Mem<int16_t>(game + 0x10 + i * 2) = 0;
    // O R3 so chega ao jogo quando nao e atalho (ver Shock)
    if (me && HasPad()) {
        bool r3 = pad & 0x80, inCar = CarOf(me) != nullptr, give = shock.Step(tick, r3, (pad & 0xF) != 0, inCar, company);
        if (r3 && !give) Mem<int16_t>(game + 0x26) = 0; else if (give && inCar) { if (!shockGave) Log("R3 entregue ao jogo no veiculo (bicos)"); Mem<int16_t>(game + 0x26) = 255; }
        shockGave = give && inCar;
    }
    for (HotKey* k : {&callKey, &swapKey, &loveKey, &handsKey}) {
        bool typed = front && (GetAsyncKeyState(k->key) & 0x8000), down = typed || (k->pad && (pad & k->pad) == k->pad) || (k->pad2 && (pad & k->pad2) == k->pad2);
        if ((k == &loveKey || k == &handsKey) && !typed && (pad & 0xC)) down = false; // seta na diagonal: vale o lado
        if (k == &callKey) { // com ela junto, o toque so vale ao soltar, porque segurar dispensa
            Press::Kind p = callPress.Step(tick, down, callD.st == Call::OFF);
            if (p == Press::SHORT) k->hit = true; else if (p == Press::LONG_) { callHold = true; Log("atalho de afastar segurado"); }
        }
        else if (k == &loveKey) { int n = loveTaps.Step(tick, down); if (n == 1) k->hit = true; else if (n == 2) { loveTwice = true; Log("dois toques"); } }
        if (down && !k->down) { if (k == &swapKey || k == &handsKey) k->hit = true; Log("atalho de %s pelo %s, botoes %03X", k == &callKey ? "afastar" : k == &swapKey ? "trocar" : k == &loveKey ? "carinho" : "maos dadas", typed ? "teclado" : "controle", pad); }
        k->down = down;
    }
}
static bool Wrecked(uint8_t* car) { return Mem<uint8_t>((uintptr_t)car + 0x36) >> 3 == 5; }
// Registro de quem machucou a Denise: arma, autor e distancia ate o CJ, para acertar a vida dela
static void LogDamage(uint32_t now, uint8_t* d, uint8_t* player, float dist, const char* name, int handle) {
    static int who = -1; static float last;
    float hp = Mem<float>((uintptr_t)d + 0x540);
    if (who == handle && hp < last - .5f) {
        uint8_t* by = Mem<uint8_t*>((uintptr_t)d + 0x764); int kind = by ? Mem<uint8_t>((uintptr_t)by + 0x36) & 7 : 0;
        uint8_t* car = CarOf(d); char where[48] = "a pe";
        if (car) snprintf(where, sizeof where, "no carro com vida %.0f%s", Mem<float>((uintptr_t)car + 0x4C0), Wrecked(car) ? ", ja explodido" : "");
        Log("t=%u %s: ferida, vida %.0f -> %.0f, arma %d, por %s, a %.0f m, %s", now, name, last, hp, Mem<uint8_t>((uintptr_t)d + 0x760),
            by == player ? "jogador" : kind == 3 ? "pedestre" : kind == 2 ? "veiculo" : "outro", dist, where);
    }
    who = handle; last = hp;
}
static bool Busy(); static void PickGirl(int g);
static int AreaOf(uint8_t* c) { return Mem<uint8_t>((uintptr_t)c + 0x2F); }
static bool SameArea(uint8_t* a, uint8_t* b) { return AreaOf(a) == AreaOf(b); }
static bool Held(uint32_t now, uint8_t* ped, uint8_t* c);
static void TickCall(uint32_t now, uint8_t* ped, bool playing, bool mission, int near_) {
    if (!callD.cfg.on) return;
    int date = Mem<int>(SCRIPT + 390 * 4); bool allowed = callD.st == Call::OFF && playing && !mission && !Mem<int>(0xB72914) && !(date & 0x22);
    menu.Tick(now, allowed);
    if (menu.chosen >= 0) { PickGirl(menu.chosen); menu.chosen = -1; callKey.hit = allowed; Log("t=%u lista: escolheu %s", now, Name()); }
    else if (callKey.hit && menu.open) { menu.open = false; callKey.hit = false; }
    else if (callKey.hit && allowed && now >= callD.freeAt) {
        int list[GIRLS], n = 0, some = -1;
        for (int g = 0; g < GIRLS; g++) {
            if (!Dating(g)) continue;
            if (some < 0 || g == callD.who) some = g;
            if (!callD.hurt[g] && !(near_ >> g & 1) && (!AnyBond() || bonds[g].s.value >= callD.cfg.minBond)) list[n++] = g;
        }
        if (n > 1) { menu.Open(list, n, callD.who, now); callKey.hit = false; Log("t=%u lista aberta: %d", now, n); }
        else if (n == 1) PickGirl(list[0]);
        else if (some >= 0) PickGirl(some); // ninguem pode vir: a mensagem explica por que
    }
    uint8_t* d = PedOf(denise);
    CallInput in = {}; in.ms = now; in.clockMin = Clock(); in.key = callD.st == Call::OFF ? callKey.hit : callHold; if (callD.st == Call::OFF) callKey.hit = false; callHold = false; // o toque curto com ela junto fica para TickStay
    in.girlfriend = Dating(callD.who); in.playing = playing; in.mission = mission;
    in.outside = Mem<int>(0xB72914) == 0; in.date = (date & 0x22) != 0; // bits 1 e 5: encontro em andamento
    in.bond = AnyBond() ? bonds[callD.who].s.value : 100.f; in.near_ = near_ >> callD.who & 1;
    in.exists = d && ModelOf(d) == deniseModel; int st = d ? Mem<int>((uintptr_t)d + 0x530) : 0;
    in.dead = in.exists && (Mem<float>((uintptr_t)d + 0x540) <= 0.f || st == 54 || st == 55);
    if (in.exists) { uint8_t *a = CarOf(d), *b = CarOf(ped); in.dist = a && a == b ? 0.f : Dist(Pos(a ? a : d), Pos(ped)); }
    in.hold = in.exists && Held(now, ped, d);
    if (in.exists) LogDamage(now, d, ped, in.dist, Name(), denise);
    if (callD.st == Call::COMING) in.ready = Loaded(Model()) && Loaded(UZI_MODEL);
    int was = callD.st; CallOut o = callD.Step(in); int me = PedRef(ped); bool onFoot = !CarOf(ped);
    switch (o.act) {
    case ACT_PHONE:  if (onFoot) Cmd(0x0729).I(me).I(1).Run(); Cmd(0x0247).I(Model()).Run(); Cmd(0x0247).I(UZI_MODEL).Run(); break;
    case ACT_HANGUP: if (onFoot && playing) Cmd(0x0729).I(me).I(0).Run(); if (callD.st == Call::OFF) ReleaseModels(); break;
    case ACT_SPAWN:  if (SpawnDenise(ped)) { callD.SpawnResult(true, now); ReleaseModels(); DeniseJoin(); } break;
    case ACT_JOIN:   if (in.dist < 45.f && !Busy() && HeistRules() != denise) DeniseJoin(); break; // no carro de fuga ou cobrindo de longe, por ordem do mod de assaltos: no grupo, ela largaria tudo para seguir o jogador
    case ACT_LEAVE:  DeniseLeave(false); break;
    case ACT_DELETE: DeniseLeave(true); break;
    case ACT_FORGET:
        if (was == Call::COMING) ReleaseModels();
        if (in.exists) Cmd(0x01C2).I(denise).Run(); // o corpo fica por conta do jogo
        denise = -1; break;
    default: break;
    }
    if (o.msg || (o.act && o.act != ACT_JOIN && (o.act != ACT_SPAWN || denise >= 0))) Log("t=%u chamada: estado %d -> %d, acao %d, aviso %d, dist %.0f", now, was, callD.st, o.act, o.msg, in.dist);
    if (!o.msg) return;
    char b[200]; const char *a = Name(), *k = callKey.Label(); int h = (callD.hurt[callD.who] + 59) / 60;
    switch (o.msg) {
    case MSG_COMING:   snprintf(b, sizeof b, T("%s: ~g~ja estou indo~w~! Espere por perto."), a); break;
    case MSG_WITH:     snprintf(b, sizeof b, T("A ~g~%s~w~ chegou. ~y~%s~w~: ela espera; segurando, vai embora."), a, k); break;
    case MSG_BYE:      snprintf(b, sizeof b, T("A %s foi embora."), a); break;
    case MSG_LOST:     snprintf(b, sizeof b, T("A %s ficou para tras e foi embora."), a); break;
    case MSG_MISSION:  snprintf(b, sizeof b, T("A %s foi embora por causa da missao."), a); break;
    case MSG_HURT:     snprintf(b, sizeof b, T("A %s foi parar no hospital. Ela volta a atender em ~r~%d horas~w~."), a, h); break;
    case MSG_NOT_YET:  snprintf(b, sizeof b, T("Voce ainda nao tem namorada para chamar.")); break;
    case MSG_LOW:      snprintf(b, sizeof b, T("A %s nao quer sair agora. Vinculo: ~r~%d~w~, precisa de %d."), a, (int)(in.bond + .5f), callD.cfg.minBond); break;
    case MSG_NO_PLACE: snprintf(b, sizeof b, T("A %s nao conseguiu chegar ate aqui. Ligue de um lugar com calcada."), a); break;
    case MSG_RESTING:  snprintf(b, sizeof b, T("A %s ainda esta se recuperando. Faltam ~r~%d horas~w~."), a, h); break;
    case MSG_BUSY:     snprintf(b, sizeof b, T("A %s ja esta com voce."), a); break;
    default:           snprintf(b, sizeof b, T("Nao da para ligar agora.")); break;
    }
    Say(b);
}

// Trocar de personagem. O jogo so conhece um jogador, entao o corpo do jogador recebe o modelo da
// Denise e vai para o lugar dela, e um pedestre com o modelo e a roupa do CJ fica no lugar dele.
static Swap swap_; static Heat otherHeat, girlHeat[GIRLS]; /* otherHeat: de quem o jogador nao controla agora */ static int cjPed = -1, cjPedModel, cjModel; /* cjModel: o modelo do jogador antes da troca, que muda com alguns mods de skin */ static uint8_t cjModelWas; static bool cjStays; /* o CJ espera ao volante */ static bool needBuild, savedAsDenise;
struct Loadout { int type[13], ammo[13], cur, group; float health, armour, npcHealth; };
static Loadout cj;
static uint8_t* rebuild;
static void PickGirl(int g) { // cada namorada tem o proprio Heat, que so existe enquanto o jogo esta aberto
    if (g == callD.who || swap_.Active()) return;
    girlHeat[callD.who] = otherHeat; otherHeat = girlHeat[g]; callD.who = g;
}
// Com o corpo da Denise, montar a roupa do CJ estragaria o modelo dela: fica para a volta
static void __cdecl OnRebuild(uint8_t* ped, int keepFat) {
    if (swap_.Active() && Mem<uint16_t>((uintptr_t)ped + 0x22) == Model()) { needBuild = true; return; }
    ((void (__cdecl*)(uint8_t*, int))rebuild)(ped, keepFat);
}
static bool HookRebuild() {
    const uintptr_t at = 0x5A82C0; static const uint8_t orig[5] = {0x56, 0x8B, 0x74, 0x24, 0x08}; // push esi; mov esi, [esp+8]
    if (memcmp((void*)at, orig, 5)) { Log("ERRO: a funcao da roupa ja foi alterada por outro mod; trocar de personagem desligado"); return false; }
    rebuild = (uint8_t*)VirtualAlloc(nullptr, 16, MEM_COMMIT | MEM_RESERVE, PAGE_EXECUTE_READWRITE); if (!rebuild) return false;
    memcpy(rebuild, orig, 5); rebuild[5] = 0xE9; Mem<int32_t>((uintptr_t)rebuild + 6) = (int32_t)(at + 5 - ((uintptr_t)rebuild + 10));
    DWORD old; if (!VirtualProtect((void*)at, 5, PAGE_EXECUTE_READWRITE, &old)) return false;
    Mem<uint8_t>(at) = 0xE9; Mem<int32_t>(at + 1) = (int32_t)((uintptr_t)OnRebuild - at - 5);
    VirtualProtect((void*)at, 5, old, &old); FlushInstructionCache(GetCurrentProcess(), (void*)at, 5);
    Log("ok: trocar de personagem"); return true;
}
static bool OnFeet(uint8_t* c) { return !CarOf(c) && (Mem<uint8_t>((uintptr_t)c + 0x46C) & 1); } // em pe no chao: nem pulando, nem nadando
// Carro, moto e bicicleta servem; avioes, helicopteros, barcos e trens nao tem motorista do jogo que obedeca a estas ordens
static bool BadVehicle(uint8_t* c) {
    uint8_t* v = CarOf(c); if (!v) return false;
    int t = Mem<int>((uintptr_t)v + 0x594); return !(t == 0 || t == 1 || t == 2 || t == 9 || t == 10) || Mem<float>((uintptr_t)v + 0x4C0) < 250.f; // pegando fogo
}
static bool Settled(uint8_t* c) {
    uint8_t* v = CarOf(c); int st = Mem<int>((uintptr_t)c + 0x530); if (!v) return OnFeet(c) && !(st >= 57 && st <= 61); // 57 a 61: puxando alguem, sendo puxado, entrando ou saindo de um carro
    if (Mem<int>((uintptr_t)c + 0x530) != 50) return false; // 50 = sentado; entrando ou saindo tem outro estado
    if (Mem<uint8_t*>((uintptr_t)v + 0x460) == c) return true;
    for (int i = 0; i < 8; i++) if (Mem<uint8_t*>((uintptr_t)v + 0x464 + i * 4) == c) return true;
    return false;
}
static void NeedWeapon(int type) {
    uint8_t* w = type > 0 ? ((uint8_t* (__cdecl*)(int, int))0x743C60)(type, 1) : nullptr; if (!w) return;
    for (int o : {0xC, 0x10}) { int m = Mem<int>((uintptr_t)w + o); if (m > 0) Cmd(0x0247).I(m).Run(); }
}
static void LoadNow() { Cmd(0x038B).Run(); }
static void Unarm(int me) { Cmd(0x01B9).I(me).I(0).Run(); }
static void TakeLoadout(uint8_t* p, Loadout& l) {
    uintptr_t a = (uintptr_t)p; uint32_t slot = Mem<uint8_t>(a + 0x718); l.cur = slot < 13 ? Mem<int>(a + 0x5A0 + slot * 0x1C) : 0;
    for (int i = 0; i < 13; i++) { l.type[i] = Mem<int>(a + 0x5A0 + i * 0x1C); l.ammo[i] = Mem<int>(a + 0x5AC + i * 0x1C); }
    l.health = Mem<float>(a + 0x540); l.armour = Mem<float>(a + 0x548);
}
static void GiveLoadout(uint8_t* p, int me, const Loadout& l) {
    Cmd(0x048F).I(me).Run();
    for (int t : l.type) NeedWeapon(t);
    LoadNow();
    for (int i = 0; i < 13; i++) if (l.type[i] > 0) Cmd(0x01B2).I(me).I(l.type[i]).I(l.ammo[i] > 0 ? l.ammo[i] : 1).Run();
    Cmd(0x01B9).I(me).I(l.cur).Run();
    Mem<float>((uintptr_t)p + 0x548) = l.armour;
}
static int CjGun() { for (int s : {5, 4, 3, 2, 1}) if (cj.type[s] > 0 && (s == 1 || cj.ammo[s] > 0)) return cj.type[s]; return 0; }
static bool faded;
static void Fade(bool in) { if (in && !faded) return; faded = !in; Cmd(0x016A).I(400).I(in).Run(); }

// O parceiro: dirige com o jogador de passageiro, ou atira na policia da janela
static Pilot pilot; static Fetch fetch_; static Lost lost; static Stay stay; static uint32_t comeAt; // chamada no meio de um assalto: espera o outro mod soltar
static GetOff off; static uint32_t handsWant; /* pediu as maos com algo entre os dois: ela da a volta primeiro */ static float fleeBefore; static bool npcGun, playerGun; static uint32_t npcGunAt, playerGunAt;
static Hunt hunt; static Detour detour; static void HuntDrop(); static bool chaseOn = true, chaseCar = true;
static void ForgetEscort() { HuntDrop(); detour.Reset(); pilot.Reset(); fetch_.Reset(); lost.Reset(); stay.Reset(); off.Reset(); handsWant = 0; fleeBefore = 0; npcGun = playerGun = gunHit = exitHit = false; npcGunAt = playerGunAt = 0; }

// Carro em chamas
static Fire fire; static int fireRef = -1; static uint32_t aiDroveAt; static float carLife;
static uint8_t* CarOfRef(int ref) {
    Pool* p = Mem<Pool*>(0xB74494); int i = ref >> 8; if (ref < 0 || i >= p->size || p->flags[i] != (ref & 0xFF)) return nullptr;
    return p->obj + i * 0xA18;
}
static bool Burning(uint8_t* car) { return car && !Wrecked(car) && Mem<float>((uintptr_t)car + 0x4C0) < 250.f; }

// Garagens (a da policia, a de carros apreendidos, as das casas) guardam ou apagam os carros quando o jogador se afasta, com quem estiver dentro.
// O jogo so poupa carros de missao: o do parceiro vale como um enquanto ele estiver la sem o jogador
static int keptRef = -1; static uint8_t keptWas;
static void KeepCar(uint8_t* ped, uint8_t* mate) {
    uint8_t* car = mate && Mem<float>((uintptr_t)mate + 0x540) > 0.f ? CarOf(mate) : nullptr; if (car && (car == CarOf(ped) || Wrecked(car))) car = nullptr;
    int ref = car ? VehicleRef(car) : -1; if (ref == keptRef) return;
    auto CreatedBy = [](uint8_t* v) -> uint8_t& { return Mem<uint8_t>((uintptr_t)v + 0x4A4); }; const auto Set = (void (__thiscall*)(void*, int))0x6D5D70; // acerta tambem a contagem de carros do jogo
    if (uint8_t* old = CarOfRef(keptRef)) if (CreatedBy(old) == 2) Set(old, keptWas);
    keptRef = -1;
    if (car && CreatedBy(car) != 2) { keptWas = CreatedBy(car); Set(car, 2); keptRef = ref; }
}

static uint8_t& StreamFlags(int model) { return Mem<uint8_t>(0x8E4CC0 + model * 20 + 6); } // bit 4: pedido por uma missao ou por outro mod
// O corpo do jogador muda de modelo. Os ajustes de osso do braco apontam para o corpo antigo: o jogo precisa larga-los antes
static void DropBones(uint8_t* c) {
    uint8_t* m = Mem<uint8_t*>((uintptr_t)c + 0x47C); void* t = m ? ((void* (__thiscall*)(void*, int))0x681810)(m + 4, 5) : nullptr;
    if (t) (*(bool (__thiscall***)(void*, void*, int, void*))t)[6](t, c, 2, nullptr);
}
static bool ownModel;
static void SetModel(uint8_t* ped, int model) { DropBones(ped); ownModel = true; Cmd(0x09C7).I(0).I(model).Run(); ownModel = false; }
// Outro mod (o Skin Selector, por exemplo) trocando o modelo do jogador. Aqui os dois valores do comando ja foram lidos e o corpo antigo ainda existe.
static uintptr_t prevModelArgs;
static void __thiscall OnModelArgs(void* script, int n) {
    ((void (__thiscall*)(void*, int))prevModelArgs)(script, n);
    int *arg = &Mem<int>(0xA43C78), model = arg[1]; if (ownModel || arg[0] != 0) return;
    uint8_t* ped = Mem<uint8_t*>(0xB7CD98); if (!ped) return;
    DropBones(ped); // de maos dadas, os bracos ainda apontam para o corpo que vai ser apagado
    if (!swap_.Active() || ModelOf(ped) != Model()) { Log("outro mod mudou o jogador do modelo %d para %d", ModelOf(ped), model); return; }
    arg[1] = Model(); if (model == cjModel && !(model >= 290 && model < 300)) return; // com a namorada, a skin e para o CJ: ela continua com o corpo dela
    cjModel = model; cjModelWas = StreamFlags(model); if (!model) needBuild = true;
    Log("outro mod escolheu o modelo %d para o CJ durante a troca", model);
    uint8_t* c = PedOf(cjPed); bool ready = c && !CarOf(c) && Loaded(model); arg[0] = 0; arg[1] = Model(); // Loaded usa a mesma lista de valores
    if (!ready) return; // no carro, a roupa nova so aparece na volta
    DropBones(c); int walk = Mem<int>((uintptr_t)c + 0x4D4); auto v = *(uintptr_t**)c; // os mesmos passos do jogo para o jogador
    ((void (__thiscall*)(void*))v[8])(c); Mem<int16_t>((uintptr_t)c + 0x22) = -1; ((void (__thiscall*)(void*, int))v[5])(c, model); Mem<int>((uintptr_t)c + 0x4D4) = walk; cjPedModel = ModelOf(c);
}
struct Speed { uint8_t* car; float v[6]; };
static Speed SpeedOf(uint8_t* car) { Speed s = {car, {}}; if (car) memcpy(s.v, car + 0x44, sizeof s.v); return s; }
static void KeepSpeed(const Speed& s) { if (s.car) { Cmd(0x0918).I(VehicleRef(s.car)).I(1).Run(); memcpy(s.car + 0x44, s.v, sizeof s.v); } }
static bool Doing(uint8_t* c, int task) { uint8_t* m = Mem<uint8_t*>((uintptr_t)c + 0x47C); return m && ((void* (__thiscall*)(void*, int))0x681740)(m + 4, task); } // 700 e 701: entrando num veiculo; 704: saindo
static bool GetOut(uint8_t* ped, int me) { // sai na hora, sem animacao
    if (CarOf(ped) || Doing(ped, 700) || Doing(ped, 701) || Doing(ped, 704)) Cmd(0x0792).I(me).Run();
    if (!CarOf(ped)) return true;
    Log("ERRO: o jogador nao saiu do veiculo"); return false;
}
static void PutPlayer(int me, Place p) {
    if (p.car && VehicleRef(p.car) < 0) { Log("ERRO: o carro sumiu durante a troca"); p.car = nullptr; }
    uint8_t* self = PedOf(me); float d = self ? Dist(Pos(self), p.pos) : 0;
    if (d > 50.f) { // longe: o chao e o cenario precisam estar la antes, como o jogo faz nas missoes
        uint32_t t = GetTickCount(); Cmd(0x04E4).F(p.pos.x).F(p.pos.y).Run(); Cmd(0x03CB).F(p.pos.x).F(p.pos.y).F(p.pos.z).Run();
        Log("troca de longe: %.0f m, cenario carregado em %u ms", d, (unsigned)(GetTickCount() - t));
    }
    if (!p.car) { SaveCars keep(p.pos); Cmd(0x09BC).I(me).F(p.pos.x).F(p.pos.y).F(p.pos.z).Run(); Cmd(0x0173).I(me).F(p.heading).Run(); }
    else if (p.seat < 0) Cmd(0x036A).I(me).I(VehicleRef(p.car)).Run();
    else Cmd(0x0430).I(me).I(VehicleRef(p.car)).I(p.seat).Run();
}
// Camera: a do jogo continua funcionando, e o mod so muda o que aparece na tela enquanto a passagem dura.
static Glide glide; static bool glideNear; static Pose glideFrom; static float slowSet = -1;
static uint32_t RealMs() { static LARGE_INTEGER f; LARGE_INTEGER c; if (!f.QuadPart) QueryPerformanceFrequency(&f); QueryPerformanceCounter(&c); return (uint32_t)(c.QuadPart * 1000 / (f.QuadPart ? f.QuadPart : 1)); } // o GetTickCount anda de 16 em 16 ms
static const uintptr_t CAM = 0xB6F028, CAM_RIGHT = CAM + 0x974, CAM_FRONT = CAM + 0x984, CAM_UP = CAM + 0x994, CAM_POS = CAM + 0x9A4, CAM_FOV = 0x8D5038;
static Pose CameraNow() { return PoseOf(&Mem<float>(CAM_FRONT), &Mem<float>(CAM_POS), Mem<float>(CAM_FOV)); }
static void ShowFrom(const Pose& p) {
    float *r = &Mem<float>(CAM_RIGHT), *f = &Mem<float>(CAM_FRONT), *u = &Mem<float>(CAM_UP);
    float side = (f[1] * u[2] - f[2] * u[1]) * r[0] + (f[2] * u[0] - f[0] * u[2]) * r[1] + (f[0] * u[1] - f[1] * u[0]) * r[2] < 0 ? -1.f : 1.f;
    Axes(p, side, r, f, u); memcpy((void*)CAM_POS, p.pos, 12); Mem<float>(CAM_FOV) = p.fov;
    ((void (__thiscall*)(void*, bool))0x50AFA0)((void*)CAM, true); ((void (__thiscall*)(void*, bool, bool))0x5150E0)((void*)CAM, false, false); // tela, e o que esta visivel nela
}
static void GameSpeed(float v) { // so mexe se a velocidade ainda for a normal ou a que o proprio mod colocou
    float& now = Mem<float>(0xB7CB64); if (now != (slowSet < 0 ? 1.f : slowSet)) { slowSet = -1; return; }
    if (v >= 1.f) { if (slowSet >= 0) now = 1.f; slowSet = -1; } else now = slowSet = v;
}
static void GlideStop() { glide.Reset(); GameSpeed(1.f); }
static void GlideMark() { glideFrom = CameraNow(); } // onde a camera esta antes da troca
static void GlideStart(uint8_t* ped) { uint8_t* car = CarOf(ped); Vec at = Pos(car ? car : ped); glide.Start(glideFrom, &at.x, RealMs()); }
static void LookAhead() { Cmd(0x02EB).Run(); Cmd(0x0373).Run(); }
static void SwapHeat(uint32_t now) {
    heat.LeaveChase();
    Heat h = heat; heat = otherHeat; otherHeat = h; heat.cfg = h.cfg; heat.Resume(now, Clock()); heat.lookHold = 0;
}
static void LogPlaces(const char* what, const Place& player, const Place& other) {
    Log("%s: jogador %s, parceiro %s", what, !player.car ? "a pe" : player.seat < 0 ? "dirigindo" : "de passageiro", !other.car ? "a pe" : other.seat < 0 ? "dirigindo" : "de passageiro");
}
static bool ToDenise(uint8_t* ped, uint32_t now) {
    HandsStop("troca"); uint8_t* d = PedOf(denise); if (!d) return false;
    int me = PedRef(ped); Place mine = PlaceOf(ped), hers = PlaceOf(d); float life = Mem<float>((uintptr_t)d + 0x540) / 300.f;
    TakeLoadout(ped, cj); int gun = mine.car ? (cj.type[4] > 0 && cj.ammo[4] > 0 ? cj.type[4] : UZI) : CjGun(); if (gun) NeedWeapon(gun);
    cjModel = ModelOf(ped); cjModelWas = StreamFlags(cjModel);
    Cmd(0x0247).I(cjModel).Run(); Cmd(0x0247).I(Model()).Run(); Cmd(0x0247).I(UZI_MODEL).Run(); LoadNow(); // seguros enquanto durar a troca
    if (!Loaded(cjModel) || !Loaded(Model()) || !Loaded(UZI_MODEL)) { Log("ERRO: modelos da troca nao carregaram"); return false; }
    float full = Mem<float>((uintptr_t)ped + 0x544); if (full < 50.f) full = 100.f;
    float start = 300.f * cj.health / full; cj.npcHealth = start < 100.f ? 100.f : start > 300.f ? 300.f : start;
    Speed s1 = SpeedOf(mine.car), s2 = SpeedOf(hers.car); ForgetEscort();
    if (!GetOut(ped, me)) return false;
    Log("troca, etapa 1: o CJ saiu do lugar, carro %d, o dela %d", mine.car ? VehicleRef(mine.car) : -1, hers.car ? VehicleRef(hers.car) : -1);
    Cmd(0x06C9).I(denise).Run(); Cmd(0x009B).I(denise).Run(); denise = -1;
    Unarm(me); cj.group = Mem<int>((uintptr_t)ped + 0x4D4);
    needBuild = false;
    SetModel(ped, Model()); if (cjModel) Log("o jogador usa a skin do modelo %d", cjModel);
    if (uint8_t* info = Mem<uint8_t*>(0xA9B0C8 + Model() * 4)) Mem<int>((uintptr_t)ped + 0x4D4) = Mem<int>((uintptr_t)info + 0x24); // jeito de andar dela
    Cmd(0x048F).I(me).Run(); Cmd(0x01B2).I(me).I(UZI).I(600).Run(); Cmd(0x094E).I(me).I(1).Run();
    Log("troca, etapa 2: modelo pronto"); PutPlayer(me, hers); Log("troca, etapa 3: jogador no lugar dela, carro do CJ %d", mine.car ? VehicleRef(mine.car) : -1); if (hers.car) Cmd(0x01B9).I(me).I(UZI).Run();
    cjPed = MakePed(4, cjModel, mine, gun, (int)cj.npcHealth);
    if (cjPed >= 0) { cjPedModel = ModelOf(PedOf(cjPed)); Cmd(0x094E).I(cjPed).I(1).Run(); if (!mine.car || mine.seat >= 0) Join(cjPed); } else Log("ERRO: o CJ nao foi criado");
    KeepSpeed(s1); if (s2.car != s1.car) KeepSpeed(s2);
    if (!(glide.cfg.on && glideNear)) LookAhead(); // perto, a camera continua olhando para o mesmo lado, como no GTA VI
    cjStays = mine.car && mine.seat < 0 && mine.car != hers.car; LogPlaces(Name(), hers, mine);
    Mem<float>((uintptr_t)ped + 0x540) = full * (life < .1f ? .1f : life > 1.f ? 1.f : life); Mem<float>((uintptr_t)ped + 0x548) = 0;
    SwapHeat(now); return true;
}
static Place Beside(const Place& p) { // um lugar para a Denise perto do jogador: um banco livre ou logo atras dele
    if (p.car) for (int i = 0, n = Mem<uint8_t>((uintptr_t)p.car + 0x488); i < n && i < 8; i++) if (!Mem<uint8_t*>((uintptr_t)p.car + 0x464 + i * 4)) return {p.car, i, p.pos, p.heading};
    float a = p.heading / 57.29578f, d = p.car ? 4.f : 1.5f; return Ground({p.pos.x + std::sin(a) * d, p.pos.y - std::cos(a) * d, p.pos.z}, p.heading);
}
// Volta para o CJ. swap: no lugar do CJ; senao, no lugar em que o jogador esta. withHer: a Denise continua junto.
static void ToCj(uint8_t* ped, uint32_t now, bool swap, bool withHer) {
    HandsStop("troca"); const bool asked = swap; int me = PedRef(ped); uint8_t* c = PedOf(cjPed);
    Place mine = PlaceOf(ped), his = c ? PlaceOf(c) : mine;
    if (!c || (swap && !his.car && his.pos.z < -20.f)) swap = false; else if (mine.car && mine.car == his.car) swap = true; // no mesmo carro, o CJ sempre fica com o banco dele
    const Place to = swap ? his : mine;
    float full = Mem<float>((uintptr_t)ped + 0x544); if (full < 50.f) full = 100.f;
    float life = Mem<float>((uintptr_t)ped + 0x540) / full, left = c && cj.npcHealth > 0 ? Mem<float>((uintptr_t)c + 0x540) / cj.npcHealth : 1.f;
    if (!Loaded(cjModel)) { Cmd(0x0247).I(cjModel).Run(); LoadNow(); needBuild = true; }
    int back = cjModel; if (back && !Loaded(back)) { Log("ERRO: a skin do modelo %d nao carregou, volta o CJ do jogo", back); Cmd(0x0247).I(0).Run(); LoadNow(); back = 0; needBuild = true; }
    if (ModelOf(ped) != Model()) Log("outro mod mudou o modelo do jogador para %d durante a troca", ModelOf(ped));
    Speed s1 = SpeedOf(mine.car), s2 = SpeedOf(his.car); ForgetEscort();
    bool out = GetOut(ped, me); Cmd(0x048F).I(me).Run(); Unarm(me);
    Mem<int>((uintptr_t)ped + 0x4D4) = cj.group;
    SetModel(ped, back); // antes de apagar o outro CJ, que segura o modelo na memoria
    Log("volta, etapa 1: modelo pronto"); if (c) { Cmd(0x06C9).I(cjPed).Run(); Cmd(0x009B).I(cjPed).Run(); }
    cjPed = -1;
    if (needBuild && !back) Cmd(0x070D).I(0).Run(); // so o CJ do jogo tem roupas para montar
    needBuild = false; if (back && !(cjModelWas & 4)) Cmd(0x0249).I(back).Run();
    GiveLoadout(ped, me, cj); Cmd(0x094F).I(me).Run();
    Log("volta, etapa 2: o outro CJ saiu"); if (out && (swap || to.car)) PutPlayer(me, to);
    Log("volta, etapa 3: jogador no lugar do CJ");
    if (to.car) Cmd(0x01B9).I(me).I(cj.type[4] > 0 ? cj.type[4] : 0).Run(); // dentro do carro so da para usar submetralhadora
    float hp = cj.health * (left < 0 ? 0 : left > 1 ? 1 : left); Mem<float>((uintptr_t)ped + 0x540) = hp < 10.f ? 10.f : hp;
    callD.End(ACT_NONE, MSG_NONE, now); callD.lastClock = Clock(); denise = -1;
    Place hers = mine;
    if (withHer) {
        if (!swap) hers = Beside(mine);
        denise = MakePed(5, Model(), hers, UZI, life < .2f ? 60 : life > 1.f ? 300 : (int)(300 * life));
        if (denise >= 0) { deniseModel = ModelOf(PedOf(denise)); callD.SpawnResult(true, now); callD.met = true; if (!hers.car || hers.seat >= 0) DeniseJoin(); }
    }
    KeepSpeed(s1); if (s2.car != s1.car) KeepSpeed(s2);
    if (swap && !(asked && glide.cfg.on && glideNear)) LookAhead();
    LogPlaces("voltou para o CJ", to, hers);
    Cmd(0x0249).I(Model()).Run(); Cmd(0x0249).I(UZI_MODEL).Run();
    SwapHeat(now);
}
// Ponto marcado pelo jogador no mapa. O endereco da lista vem do proprio codigo do jogo, que outros mods podem mudar.
static bool MapMark(Vec& at) {
    if (Mem<uint16_t>(0x582889) != 0x3B66) return false;
    uint32_t h = Mem<uint32_t>(0xBA6774), i = h & 0xFFFF; if (!h || h == 0xFFFFFFFF || i >= 4096) return false;
    uintptr_t b = Mem<uint32_t>(0x58288C) - 0x14 + i * 0x28;
    if (Mem<uint16_t>(b + 0x14) != h >> 16 || !(Mem<uint8_t>(b + 0x25) & 2)) return false;
    at = Mem<Vec>(b + 8); return true;
}
static uint8_t* CopNear(const Vec& at, float range) {
    Pool* p = Mem<Pool*>(0xB74490); uint8_t* best = nullptr;
    for (int i = 0; i < p->size; i++) {
        if (p->flags[i] & 0x80) continue;
        uint8_t* c = p->obj + i * 0x7C4; if (Mem<int>((uintptr_t)c + 0x598) != 6 || Mem<float>((uintptr_t)c + 0x540) <= 0.f) continue;
        uint8_t* car = CarOf(c); float d = Dist(Pos(car ? car : c), at); if (d < range) { range = d; best = c; }
    }
    return best;
}
static Perks perks; static Love love;
static void DriveBy(int who, int target, int seat, float range, int rate) {
    Cmd(0x0713).I(who).I(target).I(-1).F(0).F(0).F(0).F(range).I(8).I(seat != 1).I(rate).Run();
}
static void TickFire(uint32_t now, uint8_t* ped, int mate, uint8_t* m, bool playing) {
    if (!playing) { if (fire.st) fire.Reset(); return; }
    uint8_t *mine = CarOf(ped), *car = fire.st ? CarOfRef(fireRef) : mine;
    int type = car ? Mem<int>((uintptr_t)car + 0x594) : -1; bool bike = type == 9;
    FireInput in = {}; in.ms = now; in.burning = (type == 0 || type == 1 || type == 2 || bike) && Burning(car);
    in.playerIn = car && mine == car; in.mateIn = car && m && CarOf(m) == car; in.aiDrove = aiDroveAt && now - aiDroveAt < 1500;
    if (car) { Vec v = Mem<Vec>((uintptr_t)car + 0x44); in.speed = std::sqrt(v.x * v.x + v.y * v.y) * 50.f; }
    if (!fire.st && in.burning) fireRef = VehicleRef(car);
    FireAct a = fire.Step(in); int me = PedRef(ped);
    static const char* const names[] = {"", "freia", "saem do carro", "se afastam", "acabou"};
    if (a) Log("t=%u carro em chamas: %s, jogador %s, parceiro %s, velocidade %.0f", now, names[a], in.playerIn ? "dentro" : "fora", in.mateIn ? "dentro" : "fora", in.speed);
    if (car && in.burning && fire.HoldFuse(now)) {
        Mem<float>((uintptr_t)car + (bike ? 0x7BC : 0x8E4)) = 0; // tempo de fogo em ms; em 5000 explode
        Mem<float>((uintptr_t)car + 0x4C0) = 240.f; // com vida 0 (tiros da policia) explodiria na hora
    }
    if (car && fire.st == Fire::BRAKE) { Mem<float>((uintptr_t)car + 0x44) *= .6f; Mem<float>((uintptr_t)car + 0x48) *= .6f; }
    switch (a) {
    case FI_BRAKE:
        pilot.Reset(); fetch_.Reset(); npcGun = false; if (playerGun) { playerGun = false; Cmd(0x0687).I(me).Run(); }
        if (in.mateIn) {
            Cmd(0x06C9).I(mate).Run(); // no grupo, ele faria o que o jogador faz
            if (PlaceOf(m).seat < 0) Cmd(0x06C7).I(mate).I(fireRef).I(6).I(9000).Run(); else Cmd(0x0687).I(mate).Run();
        }
        break;
    case FI_EXIT:
        if (in.mateIn) Cmd(0x0633).I(mate).Run();
        if (in.playerIn) Cmd(0x0633).I(me).Run();
        break;
    case FI_AWAY:
        if (m && !CarOf(m) && car) { Vec p = Pos(car); Cmd(0x06C9).I(mate).Run(); Cmd(0x05DA).I(mate).F(p.x).F(p.y).F(p.z).F(20).I(5000).Run(); }
        break;
    case FI_DONE: if (m && !CarOf(m)) Cmd(0x0687).I(mate).Run(); fireRef = -1; break; // volta para o grupo no proximo segundo
    default: break;
    }
}
static bool Clear(Vec a, Vec b) { a.z += .6f; b.z += .6f; return LineOfSightClear(&a, &b, true, false, false, false, false, true, false); } // so predios tapam
// Um lugar perto do jogador, no mesmo piso, sem parede no meio e fora da tela
static bool SpotNear(uint8_t* ped, Vec& out) {
    Vec me = Pos(ped); float back = Heading(ped) / 57.29578f + 3.1415927f; me.z += .3f;
    static const float turn[] = {0, .6f, -.6f, 1.2f, -1.2f, 1.9f, -1.9f, 2.6f, -2.6f};
    for (float d : {9.f, 6.f, 4.f}) for (float t : turn) {
        float a = back + t; Vec v = {me.x - std::sin(a) * d, me.y + std::cos(a) * d, me.z}, low = {v.x, v.y, v.z - 2.2f}, edge = {v.x - std::sin(a) * .6f, v.y + std::cos(a) * .6f, v.z};
        if (!LineOfSightClear(&me, &edge, true, true, false, true, false, false, false)) continue; // parede ou carro
        if (LineOfSightClear(&v, &low, true, false, false, true, false, false, false)) continue;   // sem chao
        if (Cmd(0x00C2).F(v.x).F(v.y).F(v.z).F(1.5f).Run()) continue;                              // apareceria na tela
        v.z -= .3f; out = v; return true;
    }
    return false;
}
// Lojas, casas e restaurantes. Em algumas portas o jogo ja leva o grupo; nas outras, e com as maos dadas (fora do grupo), quem leva e o mod
static Street street; static bool doorsOn = true; static Doors doors; static int doorGun;
static bool SpotBeside(uint8_t* ped, float side, Vec& out) {
    Vec me = Pos(ped); float a = Heading(ped) / 57.29578f; static const float turn[] = {1.5708f, -1.5708f, 2.4f, -2.4f, 3.1416f, .8f, -.8f, 0};
    for (float d : {.9f, 1.3f, 1.8f}) for (float t : turn) {
        float w = a - t * side; Vec v = {me.x - std::sin(w) * d, me.y + std::cos(w) * d, me.z}, low = {v.x, v.y, v.z - 1.8f};
        if (!((bool (__cdecl*)(const Vec*, const Vec*))0x43EA90)(&me, &v)) continue;              // o mesmo teste que o jogo usa para o grupo
        if (LineOfSightClear(&v, &low, true, false, false, true, false, false, false)) continue; // sem chao
        out = v; return true;
    }
    return false;
}
// A distancia entre os dois nao vale: ela espera, vem de longe, ou ha uma porta no meio. Ao sair de uma loja, o jogador ainda esta por um instante nas coordenadas do interior
static bool Held(uint32_t now, uint8_t* ped, uint8_t* c) {
    return stay.st || !SameArea(ped, c) || Mem<void*>(0x96A7D4) || AreaOf(ped) != Mem<int>(0xB72914) || (fetch_.on && fetch_.asked && now - fetch_.start < 60000) || hunt.st;
}
static void TickDoors(uint32_t now, uint8_t* ped, bool playing, bool mission) {
    int h = swap_.Active() ? cjPed : denise; uint8_t* c = PedOf(h); if (!c || !doorsOn) { doors.Reset(); doorGun = 0; return; }
    bool with = playing && !mission && callD.st == Call::WITH && !CarOf(ped) && !CarOf(c) && Mem<float>((uintptr_t)c + 0x540) > 0.f && !stay.st && HeistRules() != h && !fire.Active() && !glide.on;
    int mine = AreaOf(ped), his = AreaOf(c); bool moving = Mem<void*>(0x96A7D4) || mine != Mem<int>(0xB72914); float dist = Dist(Pos(ped), Pos(c));
    if (!moving && mine == his && mine != doors.area && doors.near_) Log("t=%u porta: o jogo ja trouxe o parceiro, area %d", now, mine);
    if (!doors.Step(now, moving, mine, his, with, dist)) return;
    Vec at; if (!SpotBeside(ped, love.on ? HandsSide() : 1.f, at)) { static uint32_t told; if (now - told > 5000) { told = now; Log("t=%u porta: sem lugar livre ao lado do jogador, area %d", now, mine); } return; }
    uint8_t* mind = Mem<uint8_t*>((uintptr_t)c + 0x47C); Cmd(0x06C9).I(h).Run();
    ((void (__thiscall*)(void*, float, float, float, bool))Mem<void*>(Mem<uintptr_t>((uintptr_t)c) + 0x38))(c, at.x, at.y, at.z, false); // o que o jogo faz com o grupo (0x43F1F0): mudar de lugar, esquecer a ordem antiga e trocar de area
    if (mind) ((void (__thiscall*)(void*, bool))0x601640)(mind, false);
    Mem<uint8_t>((uintptr_t)c + 0x2F) = (uint8_t)mine; Mem<void*>((uintptr_t)c + 0x78C) = Mem<void*>((uintptr_t)ped + 0x78C);
    Cmd(0x0173).I(h).F(Heading(ped)).Run(); fetch_.Reset(); lost.Reset();
    // Dentro, a arma fica guardada; na saida ela volta para a mao
    if (mine) { int s = Mem<uint8_t>((uintptr_t)c + 0x718), gun = s > 0 && s < 13 ? Mem<int>((uintptr_t)c + 0x5A0 + s * 0x1C) : 0; if (gun > 0) doorGun = gun; Unarm(h); }
    else { if (doorGun > 0 && !love.on) Cmd(0x01B9).I(h).I(doorGun).Run(); doorGun = 0; }
    doors.area = mine; if (love.on) HandsAgain(now); else Join(h);
    Log("t=%u porta: parceiro veio junto, area %d -> %d, de %.0f m, %u ms depois", now, his, mine, dist, now - doors.since);
}
// O mod de assaltos diz quem esta sob ordens dele agora (referencia do pedestre, ou -1). Enquanto for ela, a HeatSA nao manda nada
static int HeistRules() {
    static int (__cdecl* orders)(); static uint32_t asked; uint32_t t = GetTickCount();
    if (!orders && (!asked || t - asked > 5000)) { asked = t ? t : 1; if (HMODULE m = GetModuleHandleA("HeistSA.asi")) orders = reinterpret_cast<int (__cdecl*)()>(reinterpret_cast<void*>(GetProcAddress(m, "HeistOrders"))); }
    return orders ? orders() : -1;
}
#include "chase.h"
static void TickEscort(uint32_t now, uint8_t* ped, bool playing, int stars) {
    int h = swap_.Active() ? cjPed : denise; uint8_t* c = PedOf(h); uint8_t* car = CarOf(ped);
    bool shoot = gunHit, leave = exitHit; gunHit = exitHit = false;
    if (!c || !playing || Mem<float>((uintptr_t)c + 0x540) <= 0.f) { if (pilot.mode || npcGun || fetch_.on) { pilot.Reset(); fetch_.Reset(); npcGun = false; } HuntDrop(); detour.Reset(); c = nullptr; }
    TickFire(now, ped, h, c, playing); car = CarOf(ped);
    Place me = PlaceOf(ped);
    if (c && !fire.Active()) {
        Place it = PlaceOf(c); bool together = car && it.car == car; PilotInput in = {};
        in.ms = now; in.driving = together && it.seat < 0 && me.seat >= 0; in.stars = stars;
        if (car) { Vec p = Pos(car), v = Mem<Vec>((uintptr_t)car + 0x44); in.x = p.x; in.y = p.y; in.speed = std::sqrt(v.x * v.x + v.y * v.y) * 50.f; }
        Vec mark = {}; in.mark = MapMark(mark); in.mx = mark.x; in.my = mark.y;
        PilotAct a = pilot.Step(in); int v = car ? VehicleRef(car) : -1; float life = car ? Mem<float>((uintptr_t)car + 0x4C0) : 0;
        if (in.driving) {
            if (aiDroveAt && now - aiDroveAt < 1500 && carLife - life >= 25.f) Log("t=%u motorista: batida ou tiro, vida do carro %.0f -> %.0f, velocidade %.0f", now, carLife, life, in.speed);
            aiDroveAt = now; carLife = life;
        }
        static const char* const names[] = {"", "passeia", "foge", "vai ao ponto marcado", "para", "da re", "larga o volante"};
        if (a) Log("t=%u motorista: %s, estrelas %d, ponto %.0f,%.0f, velocidade %.0f, vida do carro %.0f", now, names[a], stars, in.mx, in.my, in.speed, life);
        if (a && a != PI_RELEASE) Cmd(0x06C9).I(h).Run(); // no grupo, ele tentaria seguir o jogador
        switch (a) {
        case PI_WANDER:  Cmd(0x05D2).I(h).I(v).F(12).I(2).Run(); break;
        case PI_FLEE:    Cmd(0x05D2).I(h).I(v).F(45).I(2).Run(); break;
        case PI_GOTO:    Cmd(0x05D1).I(h).I(v).F(mark.x).F(mark.y).F(mark.z).F(25).I(0).I(0).I(2).Run(); break;
        case PI_STOP:    Cmd(0x06C7).I(h).I(v).I(6).I(2000000).Run(); break;
        case PI_REVERSE: Cmd(0x06C7).I(h).I(v).I(pilot.backs == 0 ? 3 : pilot.backs & 1 ? 13 : 14).I((int)pilot.backMs).Run(); break; // 13 e 14: re virando para cada lado
        case PI_RELEASE: Cmd(0x0687).I(h).Run(); break; // volta para o grupo no proximo segundo
        default: break;
        }
        if (pilot.mode == PI_FLEE && in.driving) { // o motorista do jogo arranca devagar e vira alvo parado
            Vec f = Mem<Vec>(Mem<uintptr_t>((uintptr_t)car + 0x14) + 0x10); float* w = &Mem<float>((uintptr_t)car + 0x44);
            float k = std::fabs(w[2]) < .06f ? FleePush(in.speed, fleeBefore, in.speed > 0 ? (f.x * w[0] + f.y * w[1]) * 50.f / in.speed : 0) : 1.f;
            w[0] *= k; w[1] *= k; fleeBefore = in.speed * k;
        } else fleeBefore = 0;
        if (together) cjStays = false;
        GetOff::Act down = off.Step(now, car != nullptr, it.car != nullptr, together);
        if (down == GetOff::ORDER) { npcGun = false; Cmd(0x06C9).I(h).Run(); Cmd(0x0633).I(h).Run(); Log("t=%u parceiro desce do carro tambem", now); } // no grupo, a ordem de descer nao valia
        else if (down == GetOff::OUT_) { Log("t=%u parceiro desceu", now); if (!pilot.mode && !npcGun) Join(h); }
        else if (down == GetOff::CANCEL && !in.driving) Cmd(0x0687).I(h).Run(); // o jogador voltou para o carro
        float far_ = Dist(Pos(c), Pos(car ? car : ped)); bool free_ = !npcGun && !pilot.mode && !love.on && !stay.st && !comeAt && !off.on && SameArea(ped, c), ruled = !it.car && Ruled(h);
        if (ruled) { fetch_.Reset(); detour.Reset(); } // outro mod ou missao mandou ela atirar ou mirar: sem mexer
        TickHunt(now, ped, h, c, free_ && !ruled && !(swap_.Active() && cjStays), far_); it = PlaceOf(c);
        fetch_.from = Rush(now, ped, c, far_, stars); fetch_.to = chaseOn ? 8.f : 15.f;
        fetch_.close = CarOf(ped) ? 8.f : 3.f; Fetch::Act go = fetch_.Step(now, !it.car && free_ && !ruled && !hunt.st, far_);
        if (detour.st != Detour::RUN && go == Fetch::GO) go = Fetch::NONE; // no meio de um muro ou de uma volta
        if (go == Fetch::GO) { { Vec a = Pos(c), b = Pos(ped); Log("t=%u parceiro longe, vem correndo: %.0f m, de %.0f,%.0f,%.0f ate %.0f,%.0f,%.0f", now, far_, a.x, a.y, a.z, b.x, b.y, b.z); } Cmd(0x06C9).I(h).Run(); Cmd(0x05D9).I(h).I(PedRef(ped)).I(20000).F(fetch_.asked && !CarOf(ped) ? 2 : 6).Run(); }
        else if (go == Fetch::NEAR_ && !it.car) { Log("t=%u parceiro voltou: %.0f m", now, far_); Cmd(0x0687).I(h).Run(); } // volta para o grupo no proximo segundo
        TickDetour(now, ped, h, c, fetch_.on && !it.car, far_, stars);
        // Preso em outro piso (a garagem da policia, por exemplo): o caminho do jogo e em linha reta e nunca chega
        Vec from = Pos(c), at;
        bool distant = fetch_.on && fetch_.asked && !it.car && far_ > callD.cfg.leaveDist && now - fetch_.start > (chaseOn && chaseCar ? 15000u : 4000u); // primeiro tenta vir de carro. Esperava longe demais para vir correndo
        bool lost_ = lost.Step(now, fetch_.on && !it.car && OnFeet(c) && (OnFeet(ped) || (car && in.speed < 2.f)), far_, from.x, from.y, from.z, Pos(ped).z);
        if (chaseOn) lost_ = (lost_ && detour.tries >= 4) || (detour.Tired() && fetch_.on && far_ > 9.f && !it.car && OnFeet(c) && OnFeet(ped)); // antes, tenta escalar e dar a volta
        if ((lost_ || distant)
            && !(Cmd(0x00C2).F(from.x).F(from.y).F(from.z).F(1.5f).Run() && Clear(Pos(ped), from)) && SpotNear(ped, at)) { // nunca some a vista do jogador
            Log("t=%u parceiro preso a %.0f m, em %.0f,%.0f,%.0f: chega em %.0f,%.0f,%.0f", now, far_, from.x, from.y, from.z, at.x, at.y, at.z);
            SaveCars keep(at); Cmd(0x06C9).I(h).Run(); Cmd(0x00A1).I(h).F(at.x).F(at.y).F(at.z - 1.f).Run(); // o jogo soma 1 metro
            fetch_.Reset(); lost.Reset(); detour.Reset(); Cmd(0x0687).I(h).Run();
        }
        // Parceiro no banco do passageiro, com a policia atras
        const bool ace = perks.cfg.on && callD.who == 0 && !swap_.Active(); // a Denise atira melhor
        uint8_t* cop = together && it.seat >= 0 && stars ? CopNear(Pos(car), ace ? 75.f : 50.f) : nullptr;
        if (cop && (!npcGun || now - npcGunAt > 1500)) { if (!npcGun) Log("t=%u parceiro atirando da janela", now); if (!npcGun && ace) Cmd(0x02E2).I(h).I(95).Run();
            npcGun = true; npcGunAt = now; DriveBy(h, PedRef(cop), it.seat, ace ? 90.f : 60.f, ace ? 100 : 70); }
        else if (npcGun && !cop && (!together || !stars || now - npcGunAt > 4000)) { npcGun = false; Cmd(0x0687).I(h).Run(); if (ace) Cmd(0x02E2).I(h).I(70).Run(); }
    }
    // A pe com a namorada e o CJ ao volante: segurar o botao de entrar leva ao banco livre
    uint8_t* his = c && swap_.Active() ? CarOf(c) : nullptr; int type = his ? Mem<int>((uintptr_t)his + 0x594) : -1, seat = -1; rideCan = false;
    if (his && playing && !me.car && OnFeet(ped) && PlaceOf(c).seat < 0 && (type == 0 || type == 1 || type == 2 || type == 9) && !fire.Active() && !Burning(his) && !Wrecked(his) && Dist(Pos(his), Pos(ped)) < 12.f) {
        for (int i = Mem<uint8_t>((uintptr_t)his + 0x488) - 1; i >= 0; i--) if (i < 8 && !Mem<uint8_t*>((uintptr_t)his + 0x464 + i * 4)) seat = i;
        rideCan = seat >= 0;
    }
    if (rideAsk) {
        rideAsk = false; if (love.on) HandsStop("entrou no carro");
        if (rideCan) { cjStays = true; Cmd(0x06C9).I(h).Run(); Cmd(0x05CA).I(PedRef(ped)).I(VehicleRef(his)).I(10000).I(seat).Run(); Log("t=%u entra no passageiro, banco %d", now, seat); }
    }
    // Jogador no banco do passageiro: o mesmo comando que as missoes usam para o CJ atirar da janela
    int me_ = PedRef(ped), smg = Mem<int>((uintptr_t)ped + 0x5A0 + 4 * 0x1C); bool seated = playing && me.car && me.seat >= 0 && !fire.Active();
    if (seated && shoot && smg > 0 && Mem<int>((uintptr_t)ped + 0x5AC + 4 * 0x1C) > 0) {
        if (!playerGun) { Log("t=%u jogador atirando da janela, banco %d", now, me.seat); Cmd(0x01B9).I(me_).I(smg).Run(); DriveBy(me_, -1, me.seat, 300.f, 100); playerGun = true; }
        playerGunAt = now;
    } else if (playerGun && (!seated || leave || now - playerGunAt > 4000)) {
        playerGun = false; if (seated) { Cmd(0x0687).I(me_).Run(); if (leave) Cmd(0x0633).I(me_).Run(); }
    }
}
// Pontos de salvar das casas: o script do jogo guarda as posicoes em $886, $904 e $922, e a quantidade em $885
static bool NearSave(const Vec& p) {
    int n = Mem<int>(SCRIPT + 885 * 4); if (n > 18) n = 18;
    for (int i = 0; i < n; i++) {
        Vec s = {Mem<float>(SCRIPT + (886 + i) * 4), Mem<float>(SCRIPT + (904 + i) * 4), Mem<float>(SCRIPT + (922 + i) * 4)};
        if (Dist(p, s) < 6.f) return true;
    }
    return false;
}
static float MetersPerSecond(uint8_t* c) { const float* v = (const float*)(c + 0x44); return std::sqrt(v[0] * v[0] + v[1] * v[1] + v[2] * v[2]) * 50.f; } // m/s
#include "romance.h"
#include "witness.h"
static bool Busy() { return love.on || InScene() || pilot.mode != PI_NONE || npcGun || fetch_.on || hunt.st || stay.st || off.on || handsWant || fire.Active(); } // dirigindo, atirando ou fugindo do fogo: fora do grupo por enquanto
static uint32_t swapAsk; // pedido de troca esperando os dois se firmarem no chao ou no banco
static void ForgetSwap() { swapAsk = 0; keptRef = -1; swap_.Reset(); otherHeat.Reset(); for (Heat& h : girlHeat) h.Reset(); cjPed = -1; needBuild = cjStays = rideCan = rideAsk = false; faded = false; GlideStop(); ForgetEscort(); fire.Reset(); fireRef = -1; aiDroveAt = 0; ForgetLove(); }
static void TickSwap(uint32_t now, uint8_t* ped, bool playing, bool mission, int stars) {
    if (!swap_.cfg.on) return;
    SwapInput in = {}; bool active = swap_.Active(); uint8_t* o = PedOf(active ? cjPed : denise);
    in.ms = now; if (swapKey.hit && !glide.on) swapAsk = now ? now : 1; swapKey.hit = false;
    in.playing = playing; in.mission = mission; in.date = (Mem<int>(SCRIPT + 390 * 4) & 0x22) != 0; in.outside = Mem<int>(0xB72914) == 0;
    in.savePoint = active && !CarOf(ped) && NearSave(Pos(ped)); in.quick = glide.cfg.on || stars || CarOf(ped) || (o && CarOf(o)); in.bond = AnyBond() ? bonds[callD.who].s.value : 100.f;
    in.with = callD.st == Call::WITH; in.ok = Settled(ped); in.vehicle = BadVehicle(ped) || (o && BadVehicle(o)); in.ready = true;
    in.exists = o && Mem<uint16_t>((uintptr_t)o + 0x22) == (active ? cjPedModel : deniseModel);
    if (in.exists) {
        float hp = Mem<float>((uintptr_t)o + 0x540); int st = Mem<int>((uintptr_t)o + 0x530);
        in.dead = hp <= 0.f || st == 54 || st == 55; in.low = hp < 60.f; in.otherOk = Settled(o); in.dist = Dist(Pos(o), Pos(ped));
        if (active) LogDamage(now, o, ped, in.dist, "CJ", cjPed);
    }
    if (swapAsk && ((in.ok && (active || in.otherOk)) || in.vehicle || !in.exists || !playing || now - swapAsk >= 3000)) { in.key = true; swapAsk = 0; } // um degrau ou pulo nao recusa a troca
    SwapOut r = swap_.Step(in);
    if (!r.act && !r.msg && swap_.quick && (swap_.st == Swap::GOING || swap_.st == Swap::BACK)) r = swap_.Step(in); // sem tela preta, troca na hora
    bool move = glide.cfg.on && (r.act == SW_DENISE || r.act == SW_CJ); if (move) { GlideMark(); glideNear = o && !CarOf(ped) && !CarOf(o) && Glide::Near(in.dist); }
    if (r.msg == SM_CJ_DOWN) Log("t=%u CJ: %s", now, !o ? "sumiu do jogo" : in.exists ? "caiu" : "outro pedestre no lugar");
    if ((r.act && r.act != SW_JOIN) || r.msg) Log("t=%u troca: estado %d, acao %d, aviso %d, dist %.0f, vinculo %.0f", now, swap_.st, r.act, r.msg, in.dist, in.bond);
    switch (r.act) {
    case SW_FADE:   Fade(false); break;
    case SW_CANCEL: Fade(true); break;
    case SW_DENISE: if (!ToDenise(ped, now)) { swap_.Reset(); r.msg = SM_NOT_NOW; } Fade(true); break;
    case SW_CJ:         ToCj(ped, now, true, true); Fade(true); break;
    case SW_HERE:       ToCj(ped, now, false, true); Fade(true); break;
    case SW_HERE_ALONE: ToCj(ped, now, false, false); if (r.msg == SM_DIED) callD.hurt[callD.who] = callD.cfg.hurtHours * 60; if (!mission) Fade(true); break;
    case SW_JOIN: { // no grupo, ele sairia do carro para ir atras dela
        uint8_t* his = PedOf(cjPed); his = his ? CarOf(his) : nullptr; if (!his || his == CarOf(ped)) cjStays = false;
        if (in.dist < 45.f && !Busy() && !cjStays) Join(cjPed); break; }
    default: break;
    }
    if (move && r.msg != SM_NOT_NOW) GlideStart(ped);
    if (r.act && r.act != SW_JOIN && r.act != SW_FADE) Log("troca feita: modelo do jogador %d", Mem<uint16_t>((uintptr_t)ped + 0x22));
    if (!r.msg) return;
    char b[200]; const char* k = swapKey.Label();
    switch (r.msg) {
    case SM_IS_DENISE:
        if (o && CarOf(ped) && PlaceOf(ped).seat >= 0 && PedOf(cjPed) && CarOf(PedOf(cjPed)) == CarOf(ped)) snprintf(b, sizeof b, T("O CJ dirige e voce atira da janela. ~y~%s~w~ volta para ele."), k);
        else snprintf(b, sizeof b, T("Voce e a ~g~%s~w~. ~y~%s~w~ volta para o CJ."), Name(), k);
        break;
    case SM_IS_CJ:      return; // a camera ja mostrou
    case SM_CALL_FIRST: snprintf(b, sizeof b, T("Chame uma namorada primeiro, com ~y~%s~w~."), handsKey.Label()); break;
    case SM_LOW:        snprintf(b, sizeof b, T("Para jogar com a %s o vinculo precisa ser %d. Agora: ~r~%d~w~."), Name(), swap_.cfg.minBond, (int)(in.bond + .5f)); break;
    case SM_VEHICLE:    snprintf(b, sizeof b, T("Neste veiculo nao da para trocar.")); break;
    case SM_FOOT:       snprintf(b, sizeof b, T("Para trocar, os dois precisam estar no chao ou sentados no carro.")); break;
    case SM_FAR:        snprintf(b, sizeof b, T("A %s esta longe demais para trocar."), Name()); break;
    case SM_FORCED:     snprintf(b, sizeof b, T("Voce voltou para o CJ: missoes e encontros sao so com ele.")); break;
    case SM_SAVE:       snprintf(b, sizeof b, T("Voce voltou para o CJ. So da para salvar com ele.")); break;
    case SM_DIED:       snprintf(b, sizeof b, T("A %s vai ficar ~r~%d horas~w~ sem atender. Voce voltou para o CJ."), Name(), callD.cfg.hurtHours); break;
    case SM_CJ_DOWN:    snprintf(b, sizeof b, T("O CJ caiu! Voce voltou para ele, muito ferido.")); break;
    case SM_CJ_LOW:     snprintf(b, sizeof b, T("O CJ esta muito ferido! Voltando para ele.")); break;
    default:            snprintf(b, sizeof b, T("Nao da para trocar agora.")); break;
    }
    Say(b);
}

// Para onde ela se afasta: para longe do jogador, com caminho livre e chao na mesma altura. Sem lugar, espera onde esta
static Vec AwayPoint(const Vec& me, const Vec& it, float heading) {
    float a = Flat(me, it) > .3f ? std::atan2(it.y - me.y, it.x - me.x) : heading - 1.5707963f;
    for (float far_ : {9.f, 6.f}) for (float turn : {0.f, .6f, -.6f, 1.2f, -1.2f, 1.8f, -1.8f}) {
        float x = std::cos(a + turn), y = std::sin(a + turn), z = it.z; bool ok = true;
        for (float d = 1.5f; ok && d <= far_; d += 1.5f) {
            Cmd g(0x02CE); g.F(it.x + x * d).F(it.y + y * d).F(z + .5f).Out(0).Run(); float ground = g.Get<float>(0) + 1.f;
            ok = std::fabs(ground - z) < .6f; z = ground; // nem beirada, nem muro
        }
        Vec to = {it.x + x * far_, it.y + y * far_, z};
        if (ok && FreeLine({it.x, it.y, it.z + .2f}, {to.x, to.y, to.z + .2f})) return to;
    }
    return it;
}
static void TickStay(uint32_t now, uint8_t* ped, bool playing, bool mission) {
    static Vec goal; static float life; bool key = callKey.hit, call = false; callKey.hit = callHold = false;
    if ((key || handsKey.hit) && (callD.st == Call::PHONE || callD.st == Call::COMING)) { char t[80]; snprintf(t, sizeof t, T("A %s ja esta vindo."), Name()); handsKey.hit = false; Say(t); return; }
    int h = Mate(); uint8_t* c = PedOf(h); StayInput in = {}; if (c) in.dist = Dist(Pos(CarOf(c) ? CarOf(c) : c), Pos(CarOf(ped) ? CarOf(ped) : ped));
    if (handsKey.hit && !love.on && c && callD.st == Call::WITH) { // maos dadas so de perto; de longe, o mesmo botao chama
        uint8_t* his = CarOf(c); int stars = Mem<int>((uintptr_t)FindPlayerWanted(-1) + 0x2C);
        call = his ? his != CarOf(ped) : in.dist > 6.f || (stay.st && (stars || CarOf(ped) || !love.cfg.hands || (AnyBond() && bonds[callD.who].s.value < love.cfg.minHands)));
        if (call) handsKey.hit = false;
    }
    if (comeAt && (HeistRules() != h || now - comeAt > 1500)) { comeAt = 0; if (c && in.dist > 8.f && callD.st == Call::WITH && !stay.st) fetch_.Ask(now); }
    static bool ruled; bool was = ruled, over = false; ruled = h >= 0 && HeistRules() == h;
    if (was && !ruled && stay.st && playing && !mission && c && SameArea(ped, c)) { over = call = true; Log("t=%u assalto: a ajuda dela acabou, vem", now); } // ajudou na fuga: nao fica esperando na porta
    in.ms = now; in.key = key; in.call = call; in.with = callD.st == Call::WITH && c && Life(c) > 0.f && !fire.Active(); in.can = playing && !mission && !glide.on;
    if (c) { in.feet = OnFeet(c); in.inCar = CarOf(c) != nullptr; in.hurt = !ruled && Life(c) < life - .5f; life = Life(c); in.toGoal = Flat(Pos(c), goal); }
    StayOut o = stay.Step(in); const char* who = swap_.Active() ? T("O CJ") : Name(); const char* the = swap_.Active() ? "" : T("A "); char b[120];
    switch (o.act) {
    case ST_AWAY:
        if (love.on || handsAt) HandsStop("ela vai esperar");
        fetch_.Reset(); goal = in.dist > 10.f ? Pos(c) : AwayPoint(Pos(ped), Pos(c), Mem<float>((uintptr_t)ped + 0x558));
        if (ruled) { goal = Pos(c); break; } // sob ordens do mod de assaltos, so fica marcado que ela espera: quem manda nela e ele
        Cmd(0x06C9).I(h).Run(); // no grupo, ela voltaria a seguir
        Cmd(0x05D3).I(h).F(goal.x).F(goal.y).F(goal.z).I(4).I(-1).Run(); break;
    case ST_STAND: {
        if (ruled) break;
        Cmd(0x05BA).I(h).I(600000).Run(); Vec me = Pos(ped), it = Pos(c);
        Mem<float>((uintptr_t)c + 0x55C) = std::atan2(it.x - me.x, me.y - it.y); break; } // de frente para o jogador
    case ST_COME:
        cjStays = false; if (!SameArea(ped, c)) doors.near_ = true; // chamada do outro lado da porta: passa por ela
        if (ruled && !in.inCar) { comeAt = now ? now : 1; Join(h); } // a chamada vence: no grupo, o mod de assaltos para as ordens dele e ela vem em seguida
        else if (in.inCar) { if (!DrivesAfter(c, CarOf(ped), in.dist) || AreaOf(ped)) off.Ask(now); }
        else if (in.dist > (CarOf(ped) ? 8.f : 5.f)) fetch_.Ask(now); // a pe, ela para ao lado; antes, entre 6 e 8 m a chamada nao fazia nada
        else { Cmd(0x0687).I(h).Run(); Join(h); }
        break;
    default: break;
    }
    if (o.act || o.msg) Log("t=%u esperar: estado %d, acao %d, aviso %d, dist %.1f, lugar %.0f,%.0f", now, stay.st, o.act, o.msg, in.dist, goal.x, goal.y);
    switch (o.msg) {
    case SY_NONE: return;
    case SY_WAIT: snprintf(b, sizeof b, T("%s%s vai esperar aqui."), the, who); break;
    case SY_COME: if (over) return; snprintf(b, sizeof b, T("%s%s esta vindo."), the, who); break;
    case SY_HURT: snprintf(b, sizeof b, swap_.Active() ? T("%s%s foi ~r~atacado~w~ e esta voltando.") : T("%s%s foi ~r~atacada~w~ e esta voltando."), the, who); break;
    case SY_CAR:
        if (CarOf(ped) == CarOf(c)) snprintf(b, sizeof b, T("Dentro do carro nao da para afastar.")); // so a pe
        else snprintf(b, sizeof b, T("%s%s ja espera no carro. ~y~%s~w~ chama."), the, who, handsKey.Label());
        break;
    default:      snprintf(b, sizeof b, T("Agora nao da.")); break;
    }
    Say(b);
}

// Longe do jogador, ou com ele dentro de uma loja, o jogo tira o chao da rua da memoria: quem espera caia no vazio e reaparecia em outro
// ponto da cidade (0x565CB0). Ela fica parada no ar ate haver chao de novo
static void HoldStill(int h, bool on) { if (PedOf(h)) Cmd(0x04D7).I(h).I(on).Run(); frozen = on ? h : -1; }
static void TickHold(uint32_t now, uint8_t* ped) {
    static uint32_t nearAt; int h = Mate(); uint8_t* c = PedOf(h);
    if (frozen >= 0 && (frozen != h || !c || CarOf(c) || callD.st != Call::WITH)) { HoldStill(frozen, false); Log("t=%u espera: solta", now); }
    if (!c || CarOf(c) || callD.st != Call::WITH) return;
    Vec v = Pos(c), low = {v.x, v.y, v.z - 3.f}; bool away = !SameArea(ped, c) || Mem<void*>(0x96A7D4) || Dist(v, Pos(CarOf(ped) ? CarOf(ped) : ped)) > 160.f;
    if (frozen < 0) { if (away && (stay.st || HeistRules() == h || (chaseOn && !hunt.st && SameArea(ped, c) && !Mem<void*>(0x96A7D4) && !GroundAt(v, 4.f)))) { HoldStill(h, true); nearAt = 0; Log("t=%u espera: presa no lugar, %.0f,%.0f,%.0f", now, v.x, v.y, v.z); } return; }
    if (away) { nearAt = 0; return; }
    if (!nearAt) nearAt = now ? now : 1;
    if (now - nearAt > 5000 || !LineOfSightClear(&v, &low, true, false, false, true, false, false, false)) { HoldStill(h, false); Log("t=%u espera: solta em %.0f,%.0f,%.0f, %u ms", now, v.x, v.y, v.z, now - nearAt); }
}

static void TickPerks(uint32_t now, uint8_t* ped, int girl, bool playing, int stars) {
    uint8_t* car = CarOf(ped); int type = car ? Mem<int>((uintptr_t)car + 0x594) : -1; PerkInput in = {};
    in.ms = now; in.girl = girl; in.stars = stars; in.playing = playing; in.inCar = car != nullptr; in.speed = car ? MetersPerSecond(car) : 0;
    in.carHealth = type == 0 || type == 1 || type == 2 || type == 9 ? Mem<float>((uintptr_t)car + 0x4C0) : -1.f;
    in.health = Mem<float>((uintptr_t)ped + 0x540); in.maxHealth = Mem<float>((uintptr_t)ped + 0x544); in.bond = girl >= 0 && AnyBond() ? bonds[girl].s.value : 100.f;
    PerkOut o = perks.Step(in); char b[160];
    if (o.heal > 0) { Mem<float>((uintptr_t)ped + 0x540) = in.health + o.heal; perks.hp = in.health + o.heal; }
    static const char* const hints[] = {
        "A ~g~Denise~w~ atira mais longe e com melhor mira da janela do carro.", "A ~g~Michelle~w~ conserta o carro: com ela junto, fique parado por 3 segundos sem estrelas.",
        "A ~g~Helena~w~ traz municao para as suas armas quando chega.", "Com a ~g~Barbara~w~ por perto, a policia esquece voce mais rapido.",
        "A ~g~Katie~w~ cura voce aos poucos quando nao ha luta nem policia.", "A ~g~Millie~w~ consegue dinheiro de vez em quando."};
    switch (o.act) {
    case PK_HINT:  Say(T(hints[girl])); break;
    case PK_STOP:  Say(T("Este carro esta mal. Pare por 3 segundos e a ~g~Michelle~w~ conserta.")); break;
    case PK_FIX:   Cmd(0x0A30).I(VehicleRef(car)).Run(); Say(T("A ~g~Michelle~w~ consertou o carro.")); break;
    case PK_MONEY: Cmd(0x0109).I(0).I(o.money).Run(); snprintf(b, sizeof b, T("A Millie conseguiu ~g~$%d~w~ para voce."), o.money); Say(b); break;
    case PK_AMMO: {
        static const int add[13] = {0, 0, 34, 14, 60, 60, 10, 0, 2, 0, 0, 0, 0}; int n = 0;
        for (int i = 0; i < 13; i++) { // so para as armas de fogo e granadas que ele ja tem
            int w = Mem<int>((uintptr_t)ped + 0x5A0 + i * 0x1C); if (!add[i] || w <= 0) continue;
            Cmd(0x0114).I(PedRef(ped)).I(w).I(add[i]).Run(); n++;
        }
        if (n) { perks.GaveAmmo(now); Say(T("A ~g~Helena~w~ trouxe municao para as suas armas.")); }
        break; }
    default: return;
    }
    Log("t=%u beneficio: %s, acao %d, valor %d", now, NAME[girl], o.act, o.money);
}

static bool CjNear(uint8_t* ped) {
    uint8_t* c = PedOf(cjPed); if (!c || Mem<float>((uintptr_t)c + 0x540) <= 0.f) return false;
    uint8_t *a = CarOf(c), *b = CarOf(ped); return (a && a == b) || Dist(Pos(a ? a : c), Pos(ped)) <= 15.f;
}
static void ForgetGirls() { for (Bond& b : bonds) b.Reset(); notice[0] = 0; perks.Reset(); callD.Reset(); menu.Reset(); denise = -1; ForgetSwap(); }
static void Tick() {
    uint8_t* ped = FindPlayerPed(-1); uint8_t* wanted = ped ? FindPlayerWanted(-1) : nullptr;
    if (!ped || !wanted) { visible = false; lastPed = nullptr; return; }
    if (pendingLoad) {
        ForgetGirls(); // o jogo ja apagou os pedestres do save anterior
        if (pendingLoad == 2) {
            heat.Restore(loaded.heat);
            if (loaded.extra.Valid(loaded.heat)) { heat.mate = loaded.extra.mate; heat.mate.chase = false; heat.DropDisabled(); bonds[0].Restore(loaded.extra.bond, loaded.heat.ms); }
            if (loaded.others.Valid(loaded.heat)) for (int g = 1; g < GIRLS; g++) bonds[g].Restore(loaded.others.bond[g - 1], loaded.heat.ms);
        } else heat.Reset();
        pendingLoad = 0; lastPed = ped; lastStep = 0; street.Reset();
    }
    if (ped != lastPed) { heat.Reset(); ForgetGirls(); lastPed = ped; lastStep = 0; street.Reset(); }
    uint32_t now = Mem<uint32_t>(0xB7CB84);
    if (lastStep && now >= lastStep && now - lastStep < 250 && !swapKey.hit && !callKey.hit && !callHold && !loveTwice && !rideAsk && !loveKey.hit && !handsKey.hit) return; // um atalho nao espera
    if (!lastStep) Log("jogo rodando, t=%u", now);
    static bool fixed; if (!fixed) { fixed = true; if (heat.cfg.fixFxs) FixFxsFuncs(); }
    lastStep = now; HelpHeld(now);

    if (savedAsDenise) { savedAsDenise = false; Say(T("O jogo ~r~nao foi salvo~w~: salve com o CJ.")); }
    if (saveFailed) { saveFailed = false; Help(T("HeatSA: o Heat ~r~nao foi salvo~w~ neste save.")); }
    Input in{}; Vec p = Pos(ped); uint8_t* car = CarOf(ped);
    in.ms = now; in.clockMin = Clock();
    in.stars = Mem<int>((uintptr_t)wanted + 0x2C);
    in.playing = Mem<uint8_t>(0xB7CD98 + 0xDC) == 0 && Mem<float>((uintptr_t)ped + 0x540) > 0.f;
    in.mission = IsOnMission() || Mem<uint8_t>(0xB5F851);
    in.blocked = in.mission || Mem<int>(0xB72914) != 0 || (Mem<uint8_t>((uintptr_t)wanted + 0x1E) & 7);
    bool street_ = !Mem<int>(0xB72914) && !Mem<uint8_t>((uintptr_t)ped + 0x2F) && !Mem<void*>(0x96A7D4);
    if (!street.Step(street_, p.x, p.y)) { Vec o = p; ((void (__cdecl*)(Vec*))0x43F150)(&o); street.x = o.x; street.y = o.y; } // ja comecou dentro: o jogo sabe a porta por onde entrou
    in.x = street.x; in.y = street.y; in.carRef = -1;
    if (car) {
        uintptr_t v = (uintptr_t)car; in.carRef = VehicleRef(car); in.carModel = Mem<uint16_t>(v + 0x22);
        in.c1 = Mem<uint8_t>(v + 0x434); in.c2 = Mem<uint8_t>(v + 0x435);
    }
    Pool* cars = Mem<Pool*>(0xB74494);
    for (auto& i : heat.c) if (i.ref >= 0 && ((i.ref >> 8) >= cars->size || cars->flags[i.ref >> 8] != (i.ref & 0xFF))) i.ref = -1; // o carro saiu do mapa
    visible = !in.blocked;
    ReadLook(ped, in.sig);
    if (swap_.Active()) in.sig[CLOTHES] = in.sig[FACE] = Model(); // a roupa guardada no jogador e a do CJ
    in.copDist = !in.blocked && in.playing ? NearestCop(ped) : -1.f;

    int near_ = in.mission || !(heat.cfg.usePartner || AnyBond() || callD.cfg.on) ? 0 : !swap_.Active() ? GirlsNear(ped) : CjNear(ped) ? 1 << callD.who : 0;
    int first = callD.st == Call::WITH && (near_ >> callD.who & 1) ? callD.who : near_ ? __builtin_ctz(near_) : -1;
    in.partner = first < 0 ? 0 : swap_.Active() ? 7 : 1 + first;
    lastPartner = in.partner; if (perks.cfg.on && first == 3) in.cool = perks.cfg.cool;
    bool busy = InScene(); if (busy) callKey.hit = callHold = swapKey.hit = false; // durante o beijo e o jantar, o resto espera
    TickBond(now, in.playing ? near_ : 0, in.mission || busy);
    if (callD.st == Call::OFF && swap_.st == Swap::CJ && handsKey.hit) { callKey.hit = true; handsKey.hit = false; } // sem ninguem junto, chamar abre a lista
    if (busy) menu.Reset(); else if (swap_.st == Swap::CJ) TickCall(now, ped, in.playing, in.mission, near_); else menu.Reset();
    int was = swap_.Active(); if (!busy) TickSwap(now, ped, in.playing, in.mission, in.stars);
    KeepCar(ped, PedOf(swap_.Active() ? cjPed : denise)); company = swap_.Active() ? Shock::GIRL : callD.st == Call::WITH ? Shock::COMPANY : Shock::ALONE;
    if (swap_.Active() != was) stay.Reset(); // quem esperava agora e o jogador
    if (callD.cfg.on && !busy) TickStay(now, ped, in.playing, in.mission); else callKey.hit = callHold = false;
    TickHold(now, ped);
    if (!busy) TickDoors(now, ped, in.playing, in.mission);
    if ((callD.cfg.on || swap_.cfg.on) && !in.mission && !busy) TickEscort(now, ped, in.playing, in.stars);
    if (swap_.Active() != was) return; // o resto usa a posicao, a roupa e as armas de antes da troca
    if (callD.cfg.on) TickLove(now, ped, in.playing, in.mission, in.stars); else loveKey.hit = handsKey.hit = loveTwice = false;
    TickPerks(now, ped, first, in.playing && !in.mission && !busy, in.stars);

    End end; int before = heat.prevStars, top = heat.maxStars;
    Output o = heat.Step(in); end = o.end;
    char seen[128], mate[40];
    if (o.sawPartner && in.partner != 7) snprintf(mate, sizeof mate, T("a ~r~%s~w~"), NAME[in.partner - 1]);
    else if (o.sawPartner || o.ev == EV_PARTNER) snprintf(mate, sizeof mate, "%s", T("o ~r~CJ~w~"));
    if (o.ev == EV_CAR_MARKED && o.sawPartner) snprintf(seen, sizeof seen, T("Os tiras marcaram este ~r~carro~w~ e viram voce com %s."), mate);
    if (o.ev == EV_PARTNER) snprintf(seen, sizeof seen, T("Os tiras viram voce com %s. Juntos, voces sao reconhecidos mais rapido."), mate);
    switch (o.ev) { // sem acentos: a fonte do jogo usa outra tabela de caracteres
    case EV_ZONE:            Say(T("Zona quente em ~r~vermelho~w~ no mapa. Troque de roupa e de carro antes de voltar.")); break;
    case EV_ZONE_PAINTED:    Say(T("O carro esta ~g~limpo~w~, mas os tiras ainda lembram de ~r~voce~w~. Troque de roupa antes de voltar a zona em ~r~vermelho~w~.")); break;
    case EV_CAR_MARKED:      Say(o.sawPartner ? seen : T("Os tiras marcaram este ~r~carro~w~.")); break;
    case EV_CAR_CLEAN:       Say(T("Pintura nova: este carro esta ~g~limpo~w~.")); break;
    case EV_RECOGNISED_CAR:  Say(T("Os tiras reconheceram o seu ~r~carro~w~!")); break;
    case EV_RECOGNISED_LOOK: Say(T("Os tiras ~r~reconheceram~w~ voce!")); break;
    case EV_PARTNER:         Say(seen); break;
    case EV_LOOK_CLEAN:      Say(T("Visual novo: os tiras perderam uma ~g~pista~w~.")); break;
    default: break;
    }
    static const char* ends[] = {"", "escapou", "preso ou morto", "era missao", "outro save"};
    if (!before && in.stars) Log("t=%u fuga comecou, estrelas=%d", now, in.stars);
    if (end) Log("t=%u fuga acabou: %s, maximo=%d", now, ends[end], top);
    if (o.ev) Log("t=%u evento=%d estrelas=%d pos=%.0f,%.0f icones=%d%d%d%d%d guardadas=%d%d%d%d%d", now, o.ev, o.giveStars, p.x, p.y, heat.known[0], heat.known[1], heat.known[2], heat.known[3], heat.known[4],
        heat.k[0].on, heat.k[1].on, heat.k[2].on, heat.FindCar(in.carRef) != nullptr, heat.mate.on); // icones somem fora da zona; guardadas: o que a policia ainda lembra
    if (o.giveStars) SetWantedNoDrop(wanted, o.giveStars);
}

static void DrawZones(bool inMenu) {
    if (!visible) return;
    for (auto& a : heat.z) if (a.on) {
        GRect r = {a.x - a.half, a.y + a.half, a.x + a.half, a.y - a.half};
        uint8_t col[4] = {(uint8_t)heat.cfg.r, (uint8_t)heat.cfg.g, (uint8_t)heat.cfg.b, (uint8_t)heat.Alpha(a)};
        DrawAreaOnRadar(&r, col, inMenu);
    }
}
static void DrawBar() {
    if (!visible || !heat.cfg.showBar || heat.suspicion <= 0.02f) return;
    float w = (float)Mem<int>(0xC17044), h = (float)Mem<int>(0xC17048);
    float x = w * 0.5f, y = h * 0.06f, hw = h * 0.12f, t = h * 0.012f;
    float bg[4] = {x - hw - 2, y + t + 2, x + hw + 2, y - 2}; uint8_t black[4] = {0, 0, 0, 170};
    float fg[4] = {x - hw, y + t, x - hw + 2 * hw * heat.suspicion, y}; uint8_t red[4] = {220, 30, 30, 230};
    DrawRect(bg, black); DrawRect(fg, red);
}


// Icones: criados na memoria a partir de icons.h, sem mexer no hud.txd
struct Image { int flags, width, height, depth, stride; uint8_t* pixels; void* palette; };
static void* icon[ICONS]; static void *dot, *phoneIcon; static int iconState; // 0 = falta criar, 1 = prontos, -1 = falhou
// Uma bolinha branca com borda preta; a cor vem na hora de desenhar
static void DotPixel(int x, int y, uint8_t* q) {
    float a = x + .5f - ICON_SIZE / 2.f, b = y + .5f - ICON_SIZE / 2.f, r = std::sqrt(a * a + b * b) / (ICON_SIZE / 2.f);
    float in = (.70f - r) * 16, out = (.96f - r) * 16; q[0] = in <= 0 ? 0 : in >= 1 ? 255 : (uint8_t)(255 * in); q[1] = out <= 0 ? 0 : out >= 1 ? 255 : (uint8_t)(255 * out);
}
static void* MakeTexture(int n) { // n = ICONS: a bolinha; ICONS + 1: o telefone
    Image* im = ((Image* (__cdecl*)(int, int, int))0x8026E0)(ICON_SIZE, ICON_SIZE, 32);
    if (!im || !((Image* (__cdecl*)(Image*))0x8027A0)(im)) { Log("ERRO: imagem do icone %d", n); return nullptr; }
    for (int y = 0; y < ICON_SIZE; y++) for (int x = 0; x < ICON_SIZE; x++) {
        uint8_t* p = im->pixels + y * im->stride + x * 4; uint8_t q[2];
        if (n < ICONS) { q[0] = ICON_DATA[n][y * ICON_SIZE + x][0]; q[1] = ICON_DATA[n][y * ICON_SIZE + x][1]; } else if (n == ICONS) DotPixel(x, y, q); else PhonePixel(x, y, q);
        p[0] = p[1] = p[2] = q[0]; p[3] = q[1];
    }
    int w, h, d, f; void* ras = nullptr;
    if (((void* (__cdecl*)(Image*, int, int*, int*, int*, int*))0x8042C0)(im, 4, &w, &h, &d, &f))
        ras = ((void* (__cdecl*)(int, int, int, int))0x7FB230)(w, h, d, f);
    if (ras) ras = ((void* (__cdecl*)(void*, Image*))0x804290)(ras, im);
    ((int (__cdecl*)(Image*))0x802740)(im);
    void* tex = ras ? ((void* (__cdecl*)(void*))0x7F37C0)(ras) : nullptr;
    if (!tex) Log("ERRO: textura do icone %d", n);
    return tex;
}
static bool Icons() {
    if (iconState) return iconState > 0;
    iconState = -1; for (int n = 0; n < ICONS; n++) if (!(icon[n] = MakeTexture(n))) return false;
    if (!(dot = MakeTexture(ICONS)) || !(phoneIcon = MakeTexture(ICONS + 1))) return false;
    iconState = 1; Log("ok: icones"); return true;
}
// Estado de desenho para figuras com transparencia; devolve o do jogo no fim
struct Drawing {
    int old[8];
    static const int (*States())[2] { static const int st[][2] = {{2, 3}, {6, 0}, {8, 0}, {9, 2}, {10, 5}, {11, 6}, {12, 1}, {14, 0}}; return st; } // recorte, sem Z, linear, transparencia
    static void Set(int s, int v) { Mem<int (__cdecl*)(int, int)>((uintptr_t)Mem<uint8_t*>(0xC97B24) + 0x20)(s, v); }
    Drawing() { auto st = States(); auto get = Mem<int (__cdecl*)(int, int*)>((uintptr_t)Mem<uint8_t*>(0xC97B24) + 0x24); for (int i = 0; i < 8; i++) { old[i] = st[i][1]; get(st[i][0], &old[i]); Set(st[i][0], st[i][1]); } }
    ~Drawing() { auto st = States(); Set(1, 0); for (int i = 7; i >= 0; i--) if (old[i] || (i && i != 3)) Set(st[i][0], old[i]); }
};
static void DrawTexture(void** t, float left, float top, float size, const uint8_t* color) {
    float r[4] = {left, top + size, left + size, top}; // o jogo espera a base antes do topo
    ((void (__thiscall*)(void**, const float*, const uint8_t*))0x728350)(t, r, color);
}

// Bolinha do parceiro: rosa para a namorada, verde para o CJ quando o jogador esta com ela
static bool dotReady; struct DotAt { float at[2]; const uint8_t* color; }; static DotAt dots[1 + Witnesses::MAX]; static int dotN;
static const uint8_t PINK[4] = {255, 95, 175, 255}, GREEN[4] = {70, 200, 80, 255}, YELLOW[4] = {255, 205, 40, 255}, CALLING[4] = {240, 60, 45, 255};
static uint8_t* Partner() { uint8_t* c = PedOf(swap_.Active() ? cjPed : denise); return c && Mem<float>((uintptr_t)c + 0x540) > 0.f ? c : nullptr; }
static void DrawDot() {
    if (!Icons()) return;
    float size = Mem<int>(0xC17048) * (11.f / 448.f); Drawing d; for (int i = 0; i < dotN; i++) DrawTexture(&dot, dots[i].at[0] - size / 2, dots[i].at[1] - size / 2, size, dots[i].color);
}
static void AddDot(const Vec& p, const uint8_t* color) { // com as mesmas contas que o jogo usa para os icones dele, no radar e no mapa do menu
    float at[2] = {p.x, p.y}, in[2] = {};
    ((void (__cdecl*)(float*, const float*))0x583530)(in, at); ((float (__cdecl*)(float*))0x5832F0)(in);
    ((void (__cdecl*)(float*, const float*))0x583480)(dots[dotN].at, in); dots[dotN++].color = color;
}
static bool PlaceDot() {
    dotN = 0; if (!showDot) return false;
    if (visible) for (int i = 0; i < Witnesses::MAX; i++) if (wit.w[i].st) AddDot(wit.pos[i], wit.w[i].st == Witness::CALL ? CALLING : YELLOW);
    if (uint8_t* c = Partner()) { uint8_t* car = CarOf(c); AddDot(Pos(car ? car : c), swap_.Active() ? GREEN : PINK); }
    return dotN > 0;
}
// Telefone em cima da cabeca: amarelo enquanto foge, vermelho enquanto liga, com a barra da ligacao; verde quando esta sob a mira
static void DrawWitnesses() {
    if (!visible || !wit.Count() || !Icons()) return;
    float u = Mem<int>(0xC17048) / 448.f; uint32_t now = Mem<uint32_t>(0xB7CB84);
    for (int i = 0; i < Witnesses::MAX; i++) {
        const Witness& w = wit.w[i]; uint8_t* c = w.st ? PedOf(w.ref) : nullptr; if (!c) continue;
        Vec at = Pos(c), s; at.z += 1.25f; float a, b, d = Dist(at, Pos(FindPlayerPed(-1)));
        if (d > 90.f || !((bool (__cdecl*)(const Vec*, Vec*, float*, float*, bool, bool))0x70CE30)(&at, &s, &a, &b, true, true)) continue;
        float size = (d < 10.f ? 24.f : d > 40.f ? 14.f : 24.f - (d - 10.f) / 3.f) * u, y = s.y - size - 5 * u;
        uint8_t col[4]; memcpy(col, w.aimed ? GREEN : w.st == Witness::CALL ? CALLING : YELLOW, 4); if (w.st == Witness::CALL && !w.aimed) col[3] = (uint8_t)(205 + 50 * std::sin(now * .012f));
        { Drawing states; DrawTexture(&phoneIcon, s.x - size / 2, y, size, col); }
        float part = w.aimed ? w.scare / witCfg.secScare : w.st == Witness::CALL ? w.t / witCfg.secCall : 0; if (part <= 0) continue; if (part > 1) part = 1;
        float hw = size * .75f, t = 3.f * u, top = s.y - 3 * u; uint8_t black[4] = {0, 0, 0, 190}; col[3] = 235;
        float back[4] = {s.x - hw - u, top + t + u, s.x + hw + u, top - u}, bar[4] = {s.x - hw, top + t, s.x - hw + 2 * hw * part, top}; DrawRect(back, black); DrawRect(bar, col);
    }
}

// Lista de quem chamar
static void Text(float x, float y, float w, float h, const uint8_t* c, const char* t) {
    ((void (__cdecl*)(float, float))0x719380)(w, h); ((void (__cdecl*)(uint32_t))0x719430)(*(const uint32_t*)c); ((void (__cdecl*)(float, float, const char*))0x71A700)(x, y, t);
}
static void DrawMenu() {
    if (!menu.open || !visible) return;
    float W = (float)Mem<int>(0xC17044), u = Mem<int>(0xC17048) / 448.f; bool pad = UsingPad();
    float wide = 150 * u, row = 19 * u, left = W - wide - 24 * u, top = 190 * u, high = 24 * u + menu.n * row + 18 * u;
    float box[4] = {left, top + high, left + wide, top}; uint8_t black[4] = {0, 0, 0, 165}; DrawRect(box, black);
    float line[4] = {left, top + 2 * u, left + wide, top}; uint8_t pink[4] = {255, 95, 175, 255}, white[4] = {235, 235, 235, 255}, grey[4] = {170, 170, 170, 255}, dark[4] = {80, 80, 80, 200};
    DrawRect(line, pink);
    for (int i = 0; i < menu.n; i++) {
        float y = top + 24 * u + i * row, bar = left + wide - 50 * u, v = bonds[menu.id[i]].s.value / 100.f;
        if (i == menu.sel) { float r[4] = {left + 3 * u, y + row - u, left + wide - 3 * u, y}; uint8_t c[4] = {255, 95, 175, 90}; DrawRect(r, c); }
        if (!AnyBond()) continue;
        float a[4] = {bar, y + row / 2 + 2 * u, bar + 42 * u, y + row / 2 - 2 * u}, b[4] = {bar, a[1], bar + 42 * u * v, a[3]}; DrawRect(a, dark); DrawRect(b, pink);
    }
    ((void (__cdecl*)(float))0x719500)(-1.f); ((void (__cdecl*)(int, int))0x7195C0)(0, 0); ((void (__cdecl*)(int))0x7195B0)(1); ((void (__cdecl*)(int))0x719600)(0);
    ((void (__cdecl*)(int))0x719610)(1); ((void (__cdecl*)(int))0x719490)(1); ((void (__cdecl*)(float))0x7194D0)(W); // texto a esquerda, letra do HUD
    ((void (__cdecl*)(int))0x719590)(1); static const uint8_t edge[4] = {0, 0, 0, 255}; ((void (__cdecl*)(uint32_t))0x719510)(*(const uint32_t*)edge);
    Text(left + 8 * u, top + 6 * u, .30f * u, .85f * u, grey, T("Ligar para"));
    for (int i = 0; i < menu.n; i++) {
        char t[32]; if (pad) snprintf(t, sizeof t, "%s", NAME[menu.id[i]]); else snprintf(t, sizeof t, "%d  %s", i + 1, NAME[menu.id[i]]);
        Text(left + 10 * u, top + 26 * u + i * row, .36f * u, 1.f * u, i == menu.sel ? white : grey, t);
    }
    Text(left + 8 * u, top + high - 15 * u, .22f * u, .70f * u, grey, pad ? T("Cima e baixo escolhe, direita liga") : T("Numero liga, a mesma tecla fecha"));
    ((void (__cdecl*)())0x71A210)();
}
// Usa a mesma escala que o jogo (ou o Widescreen Fix) usa para as estrelas
static float HudScale(uintptr_t at, uint16_t op, float normal) {
    return Mem<uint16_t>(at) == op ? *Mem<float*>(at + 2) : normal;
}
static Six six;
static void DrawIcons() {
    static unsigned count[ICONS]; static uint32_t cleanAt[ICONS];
    six.Room(0, 1); // sem icones, a coluna do SixHUD fica como ele fez
    if (!visible || !heat.cfg.showIcons || iconState < 0) return;
    if (!Icons()) return;
    uint32_t now = Mem<uint32_t>(0xB7CB84);
    float W = (float)Mem<int>(0xC17044), H = (float)Mem<int>(0xC17048);
    float sx = W * HudScale(0x58DD00, 0x05D9, 1 / 640.f), sy = H * HudScale(0x58DDF4, 0x0DD8, 1 / 448.f);
    float size = heat.cfg.iconSize * sy, right = W - (29.f + heat.cfg.iconX) * sx, top0 = IconsTop(HudScale(0x58DDFA, 0x05D9, 114.f), HudScale(0x58DD6E, 0x0DD8, 1.21f), Mem<uint8_t>(0xB7CEE7));
    float top = (top0 + heat.cfg.iconY) * sy; // le as mesmas medidas que o jogo usa para desenhar as estrelas
    if (six.on && six.stars) { six.Icons(W, H, size, right, top); right -= heat.cfg.iconX * sx; top += heat.cfg.iconY * sy; }

    Drawing states; int drawn = 0;
    static const int order[ICONS] = {WEAPON, SEEN_CAR, CLOTHES, FACE, PARTNER}; // da direita para a esquerda
    for (int n : order) {
        if (heat.cleaned[n] != count[n]) { cleanAt[n] = heat.cleaned[n] > count[n] ? now : 0; count[n] = heat.cleaned[n]; }
        uint8_t c[4] = {225, 30, 35, 235};
        if (heat.known[n]) { if (heat.seen[n]) c[3] = (uint8_t)(200 + 55 * std::sin(now * 0.012f)); }
        else if (cleanAt[n] && now - cleanAt[n] < 1500) { c[0] = c[1] = c[2] = 255; c[3] = (uint8_t)(235 - 235 * (now - cleanAt[n]) / 1500); } // pista perdida
        else continue;
        DrawTexture(&icon[n], right - size, top, size, c); drawn++;
        right -= size * 1.15f;
    }
    if (drawn) six.Room(size, H);
}

// O FxsFuncs nao tem clarao de tiro para a animacao "silenced" em armas comuns, que o Project Web
// Anims da a pistola e a TEC9: ele usa um nome sem valor e o jogo fecha em 0x53CF36. Aqui o caso
// sem nome passa a usar o "gunflash" padrao do proprio FxsFuncs. So na memoria; o arquivo dele nao muda.
static void FixFxsFuncs() {
    uint8_t* m = (uint8_t*)GetModuleHandleA("FxsFuncs.asi"); if (!m) return;
    auto* pe = (IMAGE_NT_HEADERS*)(m + ((IMAGE_DOS_HEADER*)m)->e_lfanew);
    static const uint8_t want[] = {0xEB, 0x04, 0x8B, 0x44, 0x24, 0x10, 0x50, 0xB9, 0x80, 0xAE, 0xA9, 0x00, 0xBF, 0x60, 0x93, 0x4A, 0x00};
    uint8_t* at = m + 0x2E821;
    if (pe->OptionalHeader.SizeOfImage < 0x2E900 || memcmp(at, want, sizeof want) || at[-9] != 0xB8) { Log("aviso: FxsFuncs de outra versao, sem correcao"); return; }
    DWORD old; if (!VirtualProtect(at + 2, 2, PAGE_EXECUTE_READWRITE, &old)) return;
    at[2] = 0xEB; at[3] = 0xF3; // volta para "mov eax, gunflash"
    VirtualProtect(at + 2, 2, old, &old); FlushInstructionCache(GetCurrentProcess(), at + 2, 2);
    Log("ok: correcao do clarao de tiro do FxsFuncs");
}

// Troca o destino de um CALL e guarda o anterior, para conviver com outros mods
static uintptr_t Chain(uintptr_t at, void* to, const char* name, uint8_t op = 0xE8) { // E8 = call, E9 = jmp
    if (Mem<uint8_t>(at) != op) { Log("ERRO: %s (%08X) ja foi alterado por outro mod", name, (unsigned)at); return 0; }
    DWORD old; if (!VirtualProtect((void*)at, 5, PAGE_EXECUTE_READWRITE, &old)) { Log("ERRO: VirtualProtect em %s", name); return 0; }
    uintptr_t prev = at + 5 + Mem<int32_t>(at + 1);
    Mem<int32_t>(at + 1) = (int32_t)((uintptr_t)to - at - 5);
    VirtualProtect((void*)at, 5, old, &old); FlushInstructionCache(GetCurrentProcess(), (void*)at, 5);
    Log("ok: %s (anterior %08X)", name, (unsigned)prev); return prev;
}
// Um arquivo por save, com o nome do save do jogo.
// O Mod Loader troca o CreateFileA e o fopen dos .asi: um arquivo que ainda nao existe tem o caminho
// refeito a partir da pasta do mod (modloader\heatsa\modloader\heatsa\...) e nunca e criado.
// Por isso o endereco vem direto do Windows, pego no DllMain.
static decltype(&CreateFileA) OpenFile_;
static const int PLACES = 2;
static bool HeatFile(const char* game, int place, char* out, size_t n) {
    static const char* const form[PLACES] = {"%s\\saves\\%s.heat", "%s\\%s.heat"};
    const char* b = game;
    for (const char* q = game; *q; q++) if (*q == '\\' || *q == '/') b = q + 1;
    if (!*b) return false;
    int len = snprintf(out, n, form[place], modDir, b); return len > 0 && (size_t)len < n;
}
static bool ReadFrom(const char* path, SaveFile& s) { // aceita tambem arquivos antigos, so com os primeiros blocos
    HANDLE f = OpenFile_(path, GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_WRITE, nullptr, OPEN_EXISTING, 0, nullptr);
    if (f == INVALID_HANDLE_VALUE) return false;
    memset((void*)&s, 0, sizeof s); DWORD n = 0; bool ok = ReadFile(f, &s, sizeof s, &n, nullptr) && n >= sizeof s.heat; CloseHandle(f);
    return ok;
}
static bool WriteTo(const char* path, const SaveFile& s, const char*& step, DWORD& err) {
    step = "abrir"; HANDLE f = OpenFile_(path, GENERIC_WRITE, FILE_SHARE_READ, nullptr, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, nullptr);
    if (f == INVALID_HANDLE_VALUE) { err = GetLastError(); return false; }
    DWORD n = 0; step = "gravar"; bool ok = WriteFile(f, &s, sizeof s, &n, nullptr) && n == sizeof s; err = GetLastError();
    CloseHandle(f); if (!ok) return false;
    step = "conferir"; SaveFile r; ok = ReadFrom(path, r) && !memcmp(&r, &s, sizeof s); err = GetLastError(); return ok;
}
static void WriteHeat(uint32_t ms, int clock) {
    char path[MAX_PATH]; SaveFile s; heat.Store(s.heat, ms, clock); s.extra.Fill(heat, bonds[0], ms, clock); s.others.Fill(bonds, ms, clock);
    snprintf(path, MAX_PATH, "%s\\saves", modDir); CreateDirectoryA(path, nullptr);
    for (int i = 0; i < PLACES; i++) {
        if (!HeatFile((const char*)0xC16DB8, i, path, MAX_PATH)) continue;
        const char* step = ""; DWORD err = 0;
        for (int k = 0; k < 3; k++) { // um antivirus pode segurar o arquivo por um instante
            if (WriteTo(path, s, step, err)) { Log("Heat salvo em %s", path); return; }
            Sleep(30);
        }
        Log("aviso: falhou ao %s %s, erro do Windows %u", step, path, (unsigned)err);
    }
    Log("ERRO: o Heat nao foi salvo"); saveFailed = true;
}
static void ReadHeat() {
    char path[MAX_PATH]; pendingLoad = 1; bool found = false;
    for (int i = 0; i < PLACES; i++) {
        if (!HeatFile((const char*)0xC15FC8, i, path, MAX_PATH) || !ReadFrom(path, loaded)) continue;
        found = true;
        if (loaded.heat.Valid(Mem<uint32_t>(0xB7CB84), Clock())) { pendingLoad = 2; Log("Heat carregado de %s", path); return; }
    }
    Log(found ? "aviso: o Heat guardado nao e deste save, ignorado" : "save carregado, sem Heat guardado");
}
static uintptr_t prevSave, prevLoad;
static bool __cdecl OnSave(int a) {
    if (swap_.Active()) { Log("save recusado: jogando com a %s", Name()); savedAsDenise = true; return false; } // o save guardaria armas e vida dela no CJ
    uint32_t ms = Mem<uint32_t>(0xB7CB84); int clock = Clock(); // os mesmos valores que o jogo grava no save
    bool ok = ((bool (__cdecl*)(int))prevSave)(a);
    if (ok && heat.cfg.save) { WriteHeat(ms, clock); heat.IgnoreSaveClock(ms); for (Bond& b : bonds) b.IgnoreSaveClock(ms); }
    return ok;
}
static bool __cdecl OnLoad(bool* a) {
    bool ok = ((bool (__cdecl*)(bool*))prevLoad)(a);
    if (ok && heat.cfg.save) ReadHeat(); else pendingLoad = 1;
    return ok;
}
static uintptr_t prevGame, prevHud; static uint8_t* overlay;
static void CameraFrame() { // depois que o jogo ja posicionou a camera deste quadro
    if (!glide.on && !shot.on) return;
    uint8_t* ped = FindPlayerPed(-1); if (!ped || Life(ped) <= 0.f || Mem<uint8_t>(0xB5F851)) { GlideStop(); shot.Reset(); return; }
    Pose live = CameraNow(), p; float speed = 1; uint32_t t = RealMs();
    if (glide.on) {
        if (glide.Step(t, live, p, speed)) ShowFrom(p);
        GameSpeed(speed);
    } else if (shot.Step(t, live, p)) ShowFrom(p);
}
static void DrawFlash() { // clarao quente no meio da troca, somado a imagem
    if (!glide.on || glide.glow <= .01f) return;
    Drawing d; Drawing::Set(11, 2); float r[4] = {0, (float)Mem<int>(0xC17048), (float)Mem<int>(0xC17044), 0}; uint8_t c[4] = {255, 196, 150, (uint8_t)(255 * (glide.glow > 1 ? 1 : glide.glow))}; DrawRect(r, c);
}
static uintptr_t prevPads; // logo depois de o jogo ler o controle e antes de usar: so aqui da para esconder um botao dele
static void __cdecl OnPads() { ((void (__cdecl*)())prevPads)(); if (callD.cfg.on || swap_.cfg.on) PollKey(); }
static void __cdecl OnGame() { ((void (__cdecl*)())prevGame)(); if (!prevPads && (callD.cfg.on || swap_.cfg.on)) PollKey(); Tick(); TickWitness(); LoveFrame(); CameraFrame(); }
static void FindSix();
static void __cdecl OnHud()  { FindSix(); dotReady = false; DrawFlash(); ((void (__cdecl*)())prevHud)(); if (dotReady) DrawDot(); DrawBar(); DrawIcons(); DrawWitnesses(); DrawMenu(); }
// Desvia a propria funcao dos territorios de gangue: a mancha sai por cima deles e
// por baixo da rota do GPS Redux, no radar e no mapa do menu.
static void __cdecl OnGangOverlay(int menu) { ((void (__cdecl*)(int))overlay)(menu); DrawZones((menu & 0xFF) != 0); if (PlaceDot()) { if (menu & 0xFF) DrawDot(); else dotReady = true; } } // no radar, a bolinha sai depois da moldura
// O desvio fica na segunda instrucao: o SixHUD usa os primeiros 5 bytes, e assim a ordem em que os dois carregam nao importa.
static bool HookOverlay() {
    const uintptr_t at = 0x586656; static const uint8_t first[6] = {0x8A, 0x0D, 0x6C, 0xA3, 0xBA, 0x00}, orig[5] = {0xB8, 1, 0, 0, 0}; // mov cl, [0xBAA36C]; mov eax, 1
    if (memcmp((void*)at, orig, 5)) { Log("ERRO: a funcao dos territorios ja foi alterada por outro mod; a mancha nao aparece no mapa"); return false; }
    overlay = (uint8_t*)VirtualAlloc(nullptr, 16, MEM_COMMIT | MEM_RESERVE, PAGE_EXECUTE_READWRITE); if (!overlay) return false;
    memcpy(overlay, first, 6); memcpy(overlay + 6, orig, 5); overlay[11] = 0xE9; Mem<int32_t>((uintptr_t)overlay + 12) = (int32_t)(at + 5 - ((uintptr_t)overlay + 16));
    DWORD old; if (!VirtualProtect((void*)at, 5, PAGE_EXECUTE_READWRITE, &old)) return false;
    Mem<uint8_t>(at) = 0xE9; Mem<int32_t>(at + 1) = (int32_t)((uintptr_t)OnGangOverlay - at - 5);
    VirtualProtect((void*)at, 5, old, &old); FlushInstructionCache(GetCurrentProcess(), (void*)at, 5);
    Log("ok: mancha no mapa"); return true;
}
// SixHUD: o minimapa dele nao chama as funcoes de desenho do jogo. Ele le a lista de territorios de gangue e pinta sozinho,
// e aceita os icones de outros mods pelo salto em 0x58AA2D. Entao, so enquanto ele desenha, as zonas quentes entram nessa lista.
struct NavZone { char name[16]; int16_t a[3], b[3], info; uint8_t rest[2]; };
struct ZoneInfo { uint8_t gangs[11], col[4], flags, more; }; // bits 5 e 6 das flags: como aparece no radar
static_assert(sizeof(NavZone) == 0x20 && sizeof(ZoneInfo) == 0x11, "tamanhos do jogo");
static const int NAV = 380;
static const uintptr_t NAV_AT = 0xBA3798, INFO_AT = 0xBA1DF0, NAV_COUNT = 0xBA3794, INFO_COUNT = 0xBA1DE8, WARS_ON = 0x96AB90, WARS_TRAINING = 0x96AB91, WARS_ZONES = 0x96AB94;
static uintptr_t prevAfter[3], prevBlips; static bool lending;
static bool CanLend(const NavZone& z, const ZoneInfo* f, const Vec& me) { // uma zona longe do jogador e que nao aparece no mapa
    if (me.x >= z.a[0] && me.x <= z.b[0] && me.y >= z.a[1] && me.y <= z.b[1]) return false;
    return z.info < 0 || z.info >= NAV || !(f[z.info].flags & 0x60);
}
static void LendZones(void (*draw)()) {
    static NavZone nav[NAV]; static ZoneInfo info[NAV]; // copia de tudo, devolvida logo depois
    int on = 0, count = Mem<int16_t>(NAV_COUNT); if (visible) for (auto& a : heat.z) on += a.on;
    if (!on || lending || count < 0 || count > NAV) { draw(); return; }
    memcpy(nav, (void*)NAV_AT, sizeof nav); memcpy(info, (void*)INFO_AT, sizeof info);
    uint8_t wars = Mem<uint8_t>(WARS_ON), training = Mem<uint8_t>(WARS_TRAINING); int zones = Mem<int>(WARS_ZONES);
    NavZone* n = (NavZone*)NAV_AT; ZoneInfo* f = (ZoneInfo*)INFO_AT; bool used[NAV] = {};
    for (int i = 0; i < count; i++) if (n[i].info >= 0 && n[i].info < NAV) used[n[i].info] = true;
    uint8_t* ped = FindPlayerPed(-1); Vec me = ped ? Pos(ped) : Vec{0, 0, 0}; int slot = NAV - 1, k = NAV - 1, low = Mem<int16_t>(INFO_COUNT), most = count, lent = 0;
    int mine[Heat::MAXZ], where[Heat::MAXZ];
    for (auto& a : heat.z) if (a.on) {
        while (slot >= 0 && slot < count && !CanLend(n[slot], f, me)) slot--;
        while (k >= low && k > 0 && used[k]) k--;
        if (slot < 0 || k < low || k <= 0) break;
        where[lent] = slot--; mine[lent++] = k--;
    }
    if (!wars || training || zones) for (int i = 0; i < NAV; i++) // o que o jogo nao mostraria continua sem aparecer
        if ((f[i].flags & 0x60) && (!wars || !((bool (__cdecl*)(ZoneInfo*))0x443F80)(&f[i]))) f[i].flags &= ~0x60;
    int i = 0; for (auto& a : heat.z) if (a.on && i < lent) {
        NavZone& z = n[where[i]]; ZoneInfo& c = f[mine[i]]; if (where[i] + 1 > most) most = where[i] + 1;
        z.a[0] = Short(a.x - a.half); z.a[1] = Short(a.y - a.half); z.b[0] = Short(a.x + a.half); z.b[1] = Short(a.y + a.half);
        z.a[2] = 32000; z.b[2] = 32001; z.info = (int16_t)mine[i]; // nesta altura ninguem esta dentro dela
        c.col[0] = (uint8_t)heat.cfg.r; c.col[1] = (uint8_t)heat.cfg.g; c.col[2] = (uint8_t)heat.cfg.b; c.col[3] = (uint8_t)heat.Alpha(a); c.flags = (uint8_t)((c.flags & ~0x60) | 0x20); i++;
    }
    static int said = -1; if (said != lent) { said = lent; Log("SixHUD: %d de %d zona(s) no minimapa", lent, on); }
    Mem<int16_t>(NAV_COUNT) = (int16_t)most; Mem<uint8_t>(WARS_ON) = 1; Mem<uint8_t>(WARS_TRAINING) = 0; Mem<int>(WARS_ZONES) = 0;
    lending = true; draw(); lending = false;
    memcpy((void*)NAV_AT, nav, sizeof nav); memcpy((void*)INFO_AT, info, sizeof info);
    Mem<int16_t>(NAV_COUNT) = (int16_t)count; Mem<uint8_t>(WARS_ON) = wars; Mem<uint8_t>(WARS_TRAINING) = training; Mem<int>(WARS_ZONES) = zones;
}
template <int N> static void __cdecl OnAfter() { LendZones((void (*)())prevAfter[N]); }
static void __cdecl OnBlips() { ((void (__cdecl*)())prevBlips)(); if (Mem<uint8_t>(0x583530) == 0xE9 && PlaceDot()) DrawDot(); } // E9: o SixHUD esta traduzindo as posicoes para o minimapa dele
static void FindSix() { // no primeiro quadro: todos os mods ja carregaram, e ficamos por fora dos desvios dele
    static bool done; if (done) return; done = true;
    HMODULE m = GetModuleHandleA("GTA6HUD.asi"); if (!m) return;
    char p[MAX_PATH]; GetModuleFileNameA(m, p, MAX_PATH - 4); if (char* e = strrchr(p, '.')) memcpy(e, ".ini", 5);
    auto Get = [&](const char* s, const char* k, float d) { char b[32]; GetPrivateProfileStringA(s, k, "", b, sizeof b, p); float v; return sscanf(b, "%f", &v) == 1 ? v : d; };
    six.stars = Get("HUD", "WantedStars", 1) != 0; six.scale = Get("General", "Size", 1) * Get("HUD", "ColumnScale", 1); float edge = Get("General", "ScreenMargin", 0);
    six.x = Get("HUD", "ColumnX", 0) - edge; six.y = Get("HUD", "ColumnY", 0) + edge; six.on = true;
    // Duas contas dele passam a ler os nossos numeros: a altura em que a coluna comeca e o espaco depois das estrelas. Assim municao, arma
    // e dinheiro descem para dar lugar aos icones. So na memoria, e so nesta versao dele; em outra, os icones ficam ao lado das estrelas.
    uint8_t *base = (uint8_t*)m, *a = base + 0x2AF7D, *b = base + 0x2AF90; auto* pe = (IMAGE_NT_HEADERS*)(base + ((IMAGE_DOS_HEADER*)base)->e_lfanew);
    static const uint8_t mul0[4] = {0xF3, 0x0F, 0x59, 0x05}, mul2[4] = {0xF3, 0x0F, 0x59, 0x15}; DWORD old;
    if (pe->OptionalHeader.SizeOfImage > 0x191C2C && !memcmp(a, mul0, 4) && !memcmp(b, mul2, 4) && *(uint8_t**)(a + 4) == base + 0x125AD0 && *(uint8_t**)(b + 4) == base + 0x125E44
        && std::fabs(*(float*)(base + 0x125AD0) - six.start) < .001f && std::fabs(*(float*)(base + 0x125E44) - six.gap) < .1f && VirtualProtect(a, 32, PAGE_EXECUTE_READWRITE, &old)) {
        six.start = *(float*)(base + 0x125AD0); six.gap = *(float*)(base + 0x125E44); six.Room(0, 1);
        *(float**)(a + 4) = &six.useStart; *(float**)(b + 4) = &six.useGap; six.showing = base + 0x191C2C;
        VirtualProtect(a, 32, old, &old); FlushInstructionCache(GetCurrentProcess(), a, 32);
    }
    Log("SixHUD encontrado: estrelas=%d escala=%.2f posicao=%.0f,%.0f, icones %s", six.stars, six.scale, six.x, six.y, six.showing ? "embaixo das estrelas" : "ao lado das estrelas");
    prevAfter[0] = Chain(0x53E550, (void*)OnAfter<0>, "minimapa do SixHUD 1"); prevAfter[1] = Chain(0x53E83C, (void*)OnAfter<1>, "minimapa do SixHUD 2"); prevAfter[2] = Chain(0x53EBA2, (void*)OnAfter<2>, "minimapa do SixHUD 3");
    prevBlips = Chain(0x58AA2D, (void*)OnBlips, "bolinha no SixHUD", 0xE9);
}
static __attribute__((noinline)) void Install() {
    HookOverlay();
    prevHud  = Chain(0x53E4FF, (void*)OnHud,  "barra");
    prevGame = Chain(0x53E981, (void*)OnGame, "logica");
    prevPads = Chain(0x53BEE6, (void*)OnPads, "controle");
    prevLoad = Chain(0x53C70B, (void*)OnLoad, "carregar save");
    if (prevLoad) prevSave = Chain(0x619081, (void*)OnSave, "salvar");
    if (!prevGame || !prevSave || !callD.cfg.on) swap_.cfg.on = 0; // sem o bloqueio do save, nada de troca
    if (swap_.cfg.on && !HookRebuild()) swap_.cfg.on = 0;
    if (witCfg.on && !(prevCrime = Chain(0x562426, (void*)OnCrime, "testemunhas"))) witCfg.on = 0;
    prevModelArgs = Chain(0x47A824, (void*)OnModelArgs, "skin do jogador");
}

static int I(const char* s, const char* k, int d) { return GetPrivateProfileIntA(s, k, d, iniPath); }
static float F(const char* s, const char* k, float d, float lo) {
    char b[32], e[32]; snprintf(e, 32, "%g", d); GetPrivateProfileStringA(s, k, e, b, 32, iniPath);
    float v = d; sscanf(b, "%f", &v); return v < lo ? lo : v;
}
static void LoadPad(const char* pad, int& mask, char (&name)[48]) {
    char v[48]; GetPrivateProfileStringA("Denise", pad, name, v, sizeof v, iniPath); int m = ParsePad(v);
    if (m < 0) Log("%s invalido: %s; usando %s", pad, v, name);
    else { mask = m; snprintf(name, sizeof name, "%s", v); }
}
static void LoadKey(HotKey& k, const char* key, const char* pad, const char* pad2) {
    char d[2] = {(char)k.key, 0}, v[8]; GetPrivateProfileStringA("Denise", key, d, v, 8, iniPath);
    if (v[0] >= 'a' && v[0] <= 'z') v[0] -= 32;
    if ((v[0] >= 'A' && v[0] <= 'Z') || (v[0] >= '0' && v[0] <= '9')) k.key = v[0];
    LoadPad(pad, k.pad, k.name); LoadPad(pad2, k.pad2, k.name2);
}
static int C(int v) { return v < 0 ? 0 : v > 255 ? 255 : v; }
static void LoadConfig() {
    char tongue[8]; GetPrivateProfileStringA("Geral", "Idioma", "AUTO", tongue, sizeof tongue, iniPath); lang = ParseLang(tongue, GetUserDefaultUILanguage() & 0x3FF);
    Log("idioma: %s (Idioma = %s)", lang == LANG_PT ? "portugues" : lang == LANG_ES ? "espanhol" : "ingles", tongue);
    Config& c = heat.cfg; const char* t[3] = {"1a2", "3a4", "5a6"}; char k[32];
    c.enabled = I("Geral", "Ligado", 1); c.showBar = I("Geral", "MostrarBarra", 1); c.showMessages = I("Geral", "MostrarMensagens", 1);
    c.save = I("Geral", "SalvarHeat", 1);
    c.useZone = I("Partes", "ZonaQuente", 1); c.useCar = I("Partes", "HeatDoCarro", 1);
    c.useLook = I("Partes", "HeatDoPersonagem", 1); c.usePartner = I("Partes", "Cumplice", 1);
    for (int i = 0; i < 3; i++) {
        snprintf(k, 32, "Tamanho%s", t[i]); c.half[i] = F("Zona", k, c.half[i] * 2, 20.f) / 2;
        snprintf(k, 32, "Horas%s", t[i]); c.hours[i] = I("Zona", k, c.hours[i]); if (c.hours[i] < 1) c.hours[i] = 1;
        snprintf(k, 32, "ForcaFora%s", t[i]); c.outSpeed[i] = F("Policia", k, c.outSpeed[i] * 100, 0.f) / 100;
        snprintf(k, 32, "AlcanceFora%s", t[i]); c.outRange[i] = F("Policia", k, c.outRange[i], 0.f);
    }
    c.r = C(I("Zona", "Vermelho", c.r)); c.g = C(I("Zona", "Verde", c.g)); c.b = C(I("Zona", "Azul", c.b));
    c.alphaMax = C(I("Zona", "OpacidadeInicial", c.alphaMax)); c.alphaMin = C(I("Zona", "OpacidadeFinal", c.alphaMin));
    c.carHours = I("Policia", "HorasCarroMarcado", c.carHours); if (c.carHours < 1) c.carHours = 1;
    const char* n[3] = {"Roupa", "Rosto", "Arma"};
    for (int i = 0; i < 3; i++) {
        snprintf(k, 32, "Horas%s", n[i]); c.clueHours[i] = I("Personagem", k, c.clueHours[i]); if (c.clueHours[i] < 1) c.clueHours[i] = 1;
        snprintf(k, 32, "Alcance%s", n[i]); c.clueRange[i] = F("Personagem", k, c.clueRange[i], 1.f);
        snprintf(k, 32, "Segundos%s", n[i]); c.clueSec[i] = F("Personagem", k, c.clueSec[i], .25f);
    }
    c.inCarRange = F("Personagem", "AlcanceDentroDoCarro", c.inCarRange, 0.f);
    c.partnerHours = I("Cumplice", "Horas", c.partnerHours); if (c.partnerHours < 1) c.partnerHours = 1;
    c.secPartner = F("Cumplice", "Segundos", c.secPartner, .25f);
    BondConfig b; b.on = I("Partes", "VinculoDenise", 1); b.start = F("Denise", "VinculoInicial", b.start, 0.f); if (b.start > 100) b.start = 100;
    b.fromGame = F("Denise", "VinculoPeloNamoro", b.fromGame, 0.f); b.perMinute = F("Denise", "PontosPorMinuto", b.perMinute, 0.f); b.goodDate = F("Denise", "PontosEncontroBom", b.goodDate, 0.f);
    CallConfig& d = callD.cfg; d.on = I("Partes", "ChamarDenise", 1); d.minBond = I("Denise", "VinculoParaChamar", d.minBond);
    d.hurtHours = I("Denise", "HorasNoHospital", d.hurtHours); if (d.hurtHours < 0) d.hurtHours = 0;
    LoadKey(callKey, "TeclaChamar", "BotaoChamar", "BotaoChamar2"); LoadKey(swapKey, "TeclaTrocar", "BotaoTrocar", "BotaoTrocar2"); LoadKey(loveKey, "TeclaCarinho", "BotaoCarinho", "BotaoCarinho2"); LoadKey(handsKey, "TeclaMaos", "BotaoMaos", "BotaoMaos2");
    PerkConfig& pk = perks.cfg; pk.on = I("Partes", "Beneficios", 1); pk.cool = I("Beneficios", "BarbaraVezes", pk.cool); pk.ammoHours = I("Beneficios", "HelenaHoras", pk.ammoHours);
    pk.moneyMinutes = I("Beneficios", "MillieMinutos", pk.moneyMinutes); if (pk.moneyMinutes < 1) pk.moneyMinutes = 1; pk.heal = F("Beneficios", "KatieVidaPorSegundo", pk.heal, 0.f);
    swap_.cfg.on = I("Partes", "ControlarDenise", 1); swap_.cfg.maxDist = F("Denise", "DistanciaParaTrocar", swap_.cfg.maxDist, 20.f); if (swap_.cfg.maxDist > 250.f) swap_.cfg.maxDist = 250.f;
    if (callD.cfg.leaveDist < swap_.cfg.maxDist + 30.f) callD.cfg.leaveDist = swap_.cfg.maxDist + 30.f; // ela nao vai embora enquanto ainda da para trocar
    GlideConfig& gl = glide.cfg; gl.on = I("Denise", "TrocaComCamera", 1); gl.slow = I("Denise", "CameraLenta", 45) / 100.f; if (gl.slow < .1f) gl.slow = .1f; if (gl.slow > 1.f) gl.slow = 1.f;
    gl.time = I("Denise", "DuracaoDaCamera", 100) / 100.f; if (gl.time < .3f) gl.time = .3f; if (gl.time > 4.f) gl.time = 4.f; gl.flash = I("Denise", "ClaraoDaTroca", 60) / 100.f; if (gl.flash < 0) gl.flash = 0; if (gl.flash > 1) gl.flash = 1;
    doorsOn = I("Partes", "EntrarJunto", 1) != 0; chaseOn = I("Partes", "SeguirMelhor", 1) != 0; chaseCar = I("Partes", "AlcancarDeCarro", 1) != 0; LoveConfig& lv = love.cfg; lv.hands = I("Partes", "MaosDadas", 1); moveArms = I("Denise", "MoverBracos", 1) != 0; skinWide = F("Denise", "AfastarMaos", 3.5f, 0.f) / 100; if (skinWide > .08f) skinWide = .08f; lv.kiss = I("Partes", "Beijo", 1); lv.dinner = I("Partes", "Jantar", 1);
    lv.minHands = I("Romance", "VinculoMaosDadas", lv.minHands); lv.minKiss = I("Romance", "VinculoBeijo", lv.minKiss); lv.minDinner = I("Romance", "VinculoJantar", lv.minDinner);
    lv.price = I("Romance", "PrecoDoJantar", lv.price); if (lv.price < 0) lv.price = 0; lv.perMinute = F("Romance", "PontosMaosPorMinuto", lv.perMinute, 0.f); lv.kissPoints = F("Romance", "PontosBeijo", lv.kissPoints, 0.f); lv.dinnerPoints = F("Romance", "PontosJantar", lv.dinnerPoints, 0.f);
    swap_.cfg.minBond = I("Denise", "VinculoParaControlar", swap_.cfg.minBond);
    b.warnDays = I("Denise", "DiasParaAviso", b.warnDays); if (b.warnDays < 1) b.warnDays = 1;
    b.dropDays = I("Denise", "DiasParaQueda", b.dropDays); if (b.dropDays <= b.warnDays) b.dropDays = b.warnDays + 1;
    b.dropPerDay = F("Denise", "QuedaPorDia", b.dropPerDay, 0.f); for (Bond& i : bonds) i.cfg = b;
    witCfg.on = I("Partes", "Testemunhas", 1); witCfg.range = F("Testemunhas", "AlcanceVisao", witCfg.range, 5.f); witCfg.secFlee = F("Testemunhas", "SegundosFugindo", witCfg.secFlee, 0.f);
    witCfg.secCall = F("Testemunhas", "SegundosLigando", witCfg.secCall, 1.f); witCfg.secScare = F("Testemunhas", "SegundosIntimidar", witCfg.secScare, .2f);
    witCfg.most = I("Testemunhas", "Maximo", witCfg.most); if (witCfg.most < 1) witCfg.most = 1; if (witCfg.most > Witnesses::MAX) witCfg.most = Witnesses::MAX;
    witCfg.unseen = I("Testemunhas", "SemTestemunha", witCfg.unseen); if (witCfg.unseen < 0 || witCfg.unseen > 2) witCfg.unseen = 0;
    c.fixFxs = I("Geral", "CorrigirFxsFuncs", 1);
    showDot = I("Icones", "BolinhaNoMapa", 1) != 0; c.showIcons = I("Icones", "Mostrar", 1); c.iconSize = F("Icones", "Tamanho", c.iconSize, 4.f);
    c.iconX = F("Icones", "MoverParaEsquerda", 0.f, -600.f); c.iconY = F("Icones", "MoverParaBaixo", 0.f, -400.f);
    c.sightRange = F("Policia", "AlcanceVisao", c.sightRange, 5.f);
    c.secCar = F("Policia", "SegundosCarro", c.secCar, .25f); c.secZone = F("Policia", "SegundosZona", c.secZone, .25f);
    c.secForget = F("Policia", "SegundosEsquecer", c.secForget, .25f);
}

extern "C" BOOL WINAPI DllMain(HINSTANCE h, DWORD why, LPVOID) {
    if (why != DLL_PROCESS_ATTACH) return TRUE;
    char p[MAX_PATH]; GetModuleFileNameA(h, p, MAX_PATH - 4); char* dot = strrchr(p, '.'); if (dot) *dot = 0;
    snprintf(iniPath, MAX_PATH, "%s.ini", p); snprintf(logPath, MAX_PATH, "%s.log", p);
    char* bar = strrchr(p, '\\'); if (bar) snprintf(modDir, MAX_PATH, "%.*s", (int)(bar - p), p);
    char last[MAX_PATH + 16]; snprintf(last, sizeof last, "%s.anterior.log", p); // guarda o registro da vez passada
    MoveFileExA(logPath, last, MOVEFILE_REPLACE_EXISTING);
    Log("HeatSA v1.2");
    if (GetModuleHandleA(nullptr) != (HMODULE)0x400000 || (Mem<uint32_t>(0x82457C) != 0x94BF && Mem<uint32_t>(0x8245BC) != 0x94BF)) {
        Log("ERRO: este mod precisa do GTA SA 1.0 US"); return TRUE;
    }
    heat.Reset(); ForgetGirls(); LoadConfig();
    OpenFile_ = reinterpret_cast<decltype(OpenFile_)>(reinterpret_cast<void*>(GetProcAddress(GetModuleHandleA("kernel32.dll"), "CreateFileA")));
    if (!OpenFile_) { Log("ERRO: CreateFileA"); heat.cfg.save = 0; }
    Log("partes: zona=%d carro=%d personagem=%d cumplice=%d vinculo=%d chamar=%d controlar=%d maos=%d beijo=%d jantar=%d", heat.cfg.useZone, heat.cfg.useCar, heat.cfg.useLook, heat.cfg.usePartner, AnyBond(), callD.cfg.on, swap_.cfg.on, love.cfg.hands, love.cfg.kiss, love.cfg.dinner);
    if (!heat.cfg.enabled) { Log("desligado no ini"); return TRUE; }
    Install();
    return TRUE;
}
