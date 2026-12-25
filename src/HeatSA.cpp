// HeatSA v1.0 - zona quente, Heat do veiculo e do personagem para GTA SA 1.0 US
#include <windows.h>
#include <cstdio>
#include <cstdarg>
#include <cstring>
#include <initializer_list>
#include "logic.h"
#include "icons.h"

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
    return i >= 0 && i < p->size ? (i << 8) | p->flags[i] : -1;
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
static bool AnyBond() { return bonds[0].cfg.on; }

// Namoradas criadas pelos scripts do jogo ou pelo mod, vivas e a ate 15 m do CJ: bit n = namorada n
static const uintptr_t SCRIPT = 0xA49960; // variaveis globais do main.scm, que o jogo ja guarda no save
static int GirlsNear(uint8_t* player) {
    Pool* p = Mem<Pool*>(0xB74490); int found = 0; if (!p) return 0;
    uint8_t* mine = CarOf(player); Vec me = Pos(player);
    for (int i = 0; i < p->size; i++) {
        if (p->flags[i] & 0x80) continue;
        uint8_t* c = p->obj + i * 0x7C4; uintptr_t a = (uintptr_t)c;
        int g = GirlOf(Mem<uint16_t>(a + 0x22)); if (c == player || g < 0 || Mem<uint8_t>(a + 0x484) != 2 || Mem<float>(a + 0x540) <= 0.f) continue;
        uint8_t* car = CarOf(c); if (car && car == mine) { found |= 1 << g; continue; }
        Vec e = Pos(car ? car : c); float dx = me.x - e.x, dy = me.y - e.y, dz = me.z - e.z;
        if (dx * dx + dy * dy + dz * dz <= 15.f * 15.f) found |= 1 << g;
    }
    return found;
}

static void FixFxsFuncs();
static int Clock() { return Mem<uint8_t>(0xB70153) * 60 + Mem<uint8_t>(0xB70152); }
static void Say(const char* t) { if (heat.cfg.showMessages) SetHelpMessage(t, true, false, false); }

// Avisos do vinculo esperam as ajudas do proprio jogo sairem da tela
static void Notice(uint32_t now, const char* f, ...) { va_list v; va_start(v, f); vsnprintf(notice, sizeof notice, f, v); va_end(v); noticeAt = now; }
static int Progress(int g) { return Mem<int>(SCRIPT + (359 + g) * 4); }
static bool Dating(int g) { return (Mem<int>(SCRIPT + 406 * 4) >> g & 1) && Progress(g) > -99; }
static void Names(int mask, char* out, size_t n) { // "Denise, Katie e Millie"
    out[0] = 0; int left = 0; for (int i = 0; i < GIRLS; i++) left += mask >> i & 1;
    for (int i = 0, k = 0; i < GIRLS; i++) if (mask >> i & 1) { size_t l = strlen(out); snprintf(out + l, n - l, "%s%s", !k ? "" : k == left - 1 ? " e " : ", ", NAME[i]); k++; }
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
            if (met == 1) Notice(now, "Vinculo com a %s: ~g~%d~w~ de 100. Passe tempo com ela para aumentar.", NAME[g], v);
            else Notice(now, "Agora cada namorada tem o seu ~g~vinculo~w~ e pode ser chamada pela lista.");
            break;
        case BOND_LEFT: Notice(now, "Vinculo com a %s: ~g~%d~w~ de 100 (%s).", NAME[g], v, Bond::Level(bond.s.value)); break;
        case BOND_WARN:
            missing |= 1 << g; Names(missing, who, sizeof who);
            if (missing == 1 << g) Notice(now, "A %s sente a sua falta. Saia com ela em ate ~r~%d horas~w~ ou o vinculo vai cair.", who, left > 1 ? left : 1);
            else Notice(now, "%s sentem a sua falta. Saia com elas ou o vinculo ~r~vai cair~w~.", who);
            break;
        case BOND_DROP:
            dropped |= 1 << g; Names(dropped, who, sizeof who);
            if (dropped == 1 << g) Notice(now, "O vinculo com a %s caiu para ~r~%d~w~. Faz tempo que voces nao saem.", who, v);
            else Notice(now, "O vinculo ~r~caiu~w~ com %s. Faz tempo que voces nao saem.", who);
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
    Cmd& Out(uint16_t slot) { code[n++] = 3; memcpy(code + n, &slot, 2); n += 2; return *this; }
    bool Run() {
        memset(thread, 0, sizeof thread); memcpy(thread + 8, "heatsa", 7);
        *(uint8_t**)(thread + 0x10) = *(uint8_t**)(thread + 0x14) = code; thread[0xC4] = 1;
        ((char (__thiscall*)(void*))0x469EB0)(thread); return thread[0xC5] != 0;
    }
    template <class T> T Get(int slot) { return *(T*)(thread + 0x3C + slot * 4); }
};
static const int UZI = 28, UZI_MODEL = 352;
static int denise = -1; // a namorada que esta com o CJ, seja qual for; quem ela e fica em callD.who
static int Model() { return MODEL[callD.who]; }
static const char* Name() { return NAME[callD.who]; }
struct HotKey { int key, pad; char name[48]; bool down, hit; int pad2; char name2[48]; const char* Label(bool usePad) { static char k[2]; k[0] = (char)key; return usePad && pad ? name : k; } };
static HotKey callKey = {'J', 0x84, "R3+ESQUERDA", false, false, 0x24, "BACK+ESQUERDA"}, swapKey = {'K', 0x88, "R3+DIREITA", false, false, 0x28, "BACK+DIREITA"};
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
static Place Ground(const Vec& at, float heading) { return {nullptr, -1, at, heading}; }
// Cria um parceiro com os mesmos ajustes que o jogo usa para os da Grove nas missoes
static int MakePed(int type, int model, const Place& at, int weapon, int health) {
    int h;
    if (at.car && at.seat < 0) { Cmd c(0x0129); c.I(VehicleRef(at.car)).I(type).I(model).Out(0).Run(); h = c.Get<int>(0); }
    else if (at.car) { Cmd c(0x01C8); c.I(VehicleRef(at.car)).I(type).I(model).I(at.seat).Out(0).Run(); h = c.Get<int>(0); }
    else { Cmd c(0x009A); c.I(type).I(model).F(at.pos.x).F(at.pos.y).F(at.pos.z - 1.f).Out(0).Run(); h = c.Get<int>(0); } // o jogo soma 1 metro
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
        at = v; found = true; if (pass == 3) where = "rua";
    }
    if (!found && last == 5 && OnFeet(ped)) { float a = Heading(ped) / 57.29578f; at = {me.x + std::sin(a) * 2.f, me.y - std::cos(a) * 2.f, me.z - 1.f}; found = true; where = "atras do jogador"; }
    if (!found) return false;
    at.z += 1.f; denise = MakePed(5, Model(), Ground(at, 0), UZI, 300);
    if (denise < 0) return false;
    Log("t=%u %s chegou a %.0f m, %s", Mem<uint32_t>(0xB7CB84), Name(), Dist(at, me), where);
    return true;
}
static void ReleaseModels() { Cmd(0x0249).I(Model()).Run(); Cmd(0x0249).I(UZI_MODEL).Run(); }
static void Join(int who) {
    Cmd g(0x07AF); g.I(0).Out(0).Run(); int group = g.Get<int>(0);
    if (Cmd(0x06EE).I(who).I(group).Run()) return;
    Cmd(0x0940).I(group).I(1).Run(); Cmd(0x0631).I(group).I(who).Run();
}
static void DeniseJoin() { Join(denise); }
static void DeniseLeave(bool now) {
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
static bool UsingPad() { return padIndex >= 0 || padUsed; }

static int PadButtons() {
    if (!callKey.pad && !swapKey.pad && !callKey.pad2 && !swapKey.pad2) return 0;
    if (!PadGet && !padTried) {
        padTried = true; HMODULE m = nullptr;
        for (const char* n : {"xinput1_3.dll", "xinput1_4.dll", "xinput9_1_0.dll"}) if (!m) m = GetModuleHandleA(n); // a mesma que o GInput ja usa
        for (const char* n : {"xinput1_4.dll", "xinput1_3.dll", "xinput9_1_0.dll"}) if (!m) m = LoadLibraryA(n);
        if (m) PadGet = reinterpret_cast<decltype(PadGet)>(reinterpret_cast<void*>(GetProcAddress(m, "XInputGetState")));
        Log(PadGet ? "ok: controle, atalhos %s e %s" : "sem XInput, atalhos %s e %s desligados", callKey.name, swapKey.name);
    }
    int all = 0; static int loggedAs = -2;
    if (PadGet) { // soma os controles: com o Steam Link podem aparecer dois, e o primeiro pode ser o que esta parado
        static bool on[4]; DWORD t = GetTickCount(); bool scan = !padScan || t - padScan >= 3000; if (scan) padScan = t ? t : 1; // procurar controle desligado e lento
        int first = -1;
        for (int i = 0; i < 4; i++) {
            PadState p = {}; if (!on[i] && !scan) continue;
            on[i] = !PadGet(i, &p); if (!on[i]) continue;
            if (first < 0) first = i;
            all |= p.buttons | (p.lt > 100 ? PAD_LT : 0) | (p.rt > 100 ? PAD_RT : 0) | StickAsArrow(p.buttons, p.stick[2]);
        }
        padIndex = first;
    }
    // Controle de PS4 nao aparece no XInput: o GInput le direto e entrega ao jogo. Por isso valem tambem os botoes que o jogo recebeu
    const int16_t* g = (const int16_t*)0xB73458; int own = GameButtons(g); all |= own;
    if ((own & 0xC0) || g[2] || g[3]) padUsed = true;
    if (loggedAs != padIndex) { loggedAs = padIndex; Log(padIndex < 0 ? "controle: nenhum pelo XInput, valem os botoes que o jogo recebe" : "controle: XInput na posicao %d", padIndex); }
    return all;
}
static bool gunHit, exitHit;
static void PollKey() {
    DWORD pid = 0; HWND w = GetForegroundWindow(); if (w) GetWindowThreadProcessId(w, &pid);
    bool front = pid == GetCurrentProcessId(); int pad = front ? PadButtons() : 0;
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
    for (HotKey* k : {&callKey, &swapKey}) {
        bool typed = front && (GetAsyncKeyState(k->key) & 0x8000), down = typed || (k->pad && (pad & k->pad) == k->pad) || (k->pad2 && (pad & k->pad2) == k->pad2);
        if (down && !k->down) { k->hit = true; Log("atalho de %s pelo %s, botoes %03X", k == &callKey ? "chamar" : "trocar", typed ? "teclado" : "controle", pad); }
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
    CallInput in = {}; in.ms = now; in.clockMin = Clock(); in.key = callKey.hit; callKey.hit = false;
    in.girlfriend = Dating(callD.who); in.playing = playing; in.mission = mission;
    in.outside = Mem<int>(0xB72914) == 0; in.date = (date & 0x22) != 0; // bits 1 e 5: encontro em andamento
    in.bond = AnyBond() ? bonds[callD.who].s.value : 100.f; in.near_ = near_ >> callD.who & 1;
    in.exists = d && Mem<uint16_t>((uintptr_t)d + 0x22) == Model(); int st = d ? Mem<int>((uintptr_t)d + 0x530) : 0;
    in.dead = in.exists && (Mem<float>((uintptr_t)d + 0x540) <= 0.f || st == 54 || st == 55);
    if (in.exists) { uint8_t *a = CarOf(d), *b = CarOf(ped); in.dist = a && a == b ? 0.f : Dist(Pos(a ? a : d), Pos(ped)); }
    if (in.exists) LogDamage(now, d, ped, in.dist, Name(), denise);
    if (callD.st == Call::COMING) in.ready = Loaded(Model()) && Loaded(UZI_MODEL);
    int was = callD.st; CallOut o = callD.Step(in); int me = PedRef(ped); bool onFoot = !CarOf(ped);
    switch (o.act) {
    case ACT_PHONE:  if (onFoot) Cmd(0x0729).I(me).I(1).Run(); Cmd(0x0247).I(Model()).Run(); Cmd(0x0247).I(UZI_MODEL).Run(); break;
    case ACT_HANGUP: if (onFoot && playing) Cmd(0x0729).I(me).I(0).Run(); if (callD.st == Call::OFF) ReleaseModels(); break;
    case ACT_SPAWN:  if (SpawnDenise(ped)) { callD.SpawnResult(true, now); ReleaseModels(); DeniseJoin(); } break;
    case ACT_JOIN:   if (in.dist < 45.f && !Busy()) DeniseJoin(); break;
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
    char b[200]; const char *a = Name(), *k = callKey.Label(UsingPad()); int h = (callD.hurt[callD.who] + 59) / 60;
    switch (o.msg) {
    case MSG_COMING:   snprintf(b, sizeof b, "%s: ~g~ja estou indo~w~! Espere por perto.", a); break;
    case MSG_WITH:     snprintf(b, sizeof b, "A %s esta com voce. Ela anda, entra no carro e luta ao seu lado. Aperte ~y~%s~w~ para dispensar.", a, k); break;
    case MSG_BYE:      snprintf(b, sizeof b, "A %s foi embora.", a); break;
    case MSG_LOST:     snprintf(b, sizeof b, "A %s ficou para tras e foi embora.", a); break;
    case MSG_MISSION:  snprintf(b, sizeof b, "A %s foi embora por causa da missao.", a); break;
    case MSG_HURT:     snprintf(b, sizeof b, "A %s foi parar no hospital. Ela volta a atender em ~r~%d horas~w~.", a, h); break;
    case MSG_NOT_YET:  snprintf(b, sizeof b, "Voce ainda nao tem namorada para chamar."); break;
    case MSG_LOW:      snprintf(b, sizeof b, "A %s nao quer sair agora. Vinculo: ~r~%d~w~, precisa de %d.", a, (int)(in.bond + .5f), callD.cfg.minBond); break;
    case MSG_NO_PLACE: snprintf(b, sizeof b, "A %s nao conseguiu chegar ate aqui. Ligue de um lugar com calcada.", a); break;
    case MSG_RESTING:  snprintf(b, sizeof b, "A %s ainda esta se recuperando. Faltam ~r~%d horas~w~.", a, h); break;
    case MSG_BUSY:     snprintf(b, sizeof b, "A %s ja esta com voce.", a); break;
    default:           snprintf(b, sizeof b, "Nao da para ligar agora."); break;
    }
    Say(b);
}

// Trocar de personagem. O jogo so conhece um jogador, entao o corpo do jogador recebe o modelo da
// Denise e vai para o lugar dela, e um pedestre com o modelo e a roupa do CJ fica no lugar dele.
static Swap swap_; static Heat otherHeat, girlHeat[GIRLS]; /* otherHeat: de quem o jogador nao controla agora */ static int cjPed = -1; static bool needBuild, savedAsDenise;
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
    uint8_t* v = CarOf(c); if (!v) return OnFeet(c);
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
static Pilot pilot; static Fetch fetch_; static float fleeBefore; static bool npcGun, playerGun; static uint32_t npcGunAt, playerGunAt;
static void ForgetEscort() { pilot.Reset(); fetch_.Reset(); fleeBefore = 0; npcGun = playerGun = gunHit = exitHit = false; npcGunAt = playerGunAt = 0; }

// Carro em chamas
static Fire fire; static int fireRef = -1; static uint32_t aiDroveAt; static float carLife;
static uint8_t* CarOfRef(int ref) {
    Pool* p = Mem<Pool*>(0xB74494); int i = ref >> 8; if (ref < 0 || i >= p->size || p->flags[i] != (ref & 0xFF)) return nullptr;
    return p->obj + i * 0xA18;
}
static bool Burning(uint8_t* car) { return car && !Wrecked(car) && Mem<float>((uintptr_t)car + 0x4C0) < 250.f; }

struct Speed { uint8_t* car; float v[6]; };
static Speed SpeedOf(uint8_t* car) { Speed s = {car, {}}; if (car) memcpy(s.v, car + 0x44, sizeof s.v); return s; }
static void KeepSpeed(const Speed& s) { if (s.car) { Cmd(0x0918).I(VehicleRef(s.car)).I(1).Run(); memcpy(s.car + 0x44, s.v, sizeof s.v); } }
static bool GetOut(uint8_t* ped, int me) { // sai na hora, sem animacao
    if (CarOf(ped)) Cmd(0x0792).I(me).Run();
    if (!CarOf(ped)) return true;
    Log("ERRO: o jogador nao saiu do veiculo"); return false;
}
static void PutPlayer(int me, const Place& p) {
    uint8_t* self = PedOf(me); float d = self ? Dist(Pos(self), p.pos) : 0;
    if (d > 50.f) { // longe: o chao e o cenario precisam estar la antes, como o jogo faz nas missoes
        uint32_t t = GetTickCount(); Cmd(0x04E4).F(p.pos.x).F(p.pos.y).Run(); Cmd(0x03CB).F(p.pos.x).F(p.pos.y).F(p.pos.z).Run();
        Log("troca de longe: %.0f m, cenario carregado em %u ms", d, (unsigned)(GetTickCount() - t));
    }
    if (!p.car) { Cmd(0x09BC).I(me).F(p.pos.x).F(p.pos.y).F(p.pos.z).Run(); Cmd(0x0173).I(me).F(p.heading).Run(); }
    else if (p.seat < 0) Cmd(0x036A).I(me).I(VehicleRef(p.car)).Run();
    else Cmd(0x0430).I(me).I(VehicleRef(p.car)).I(p.seat).Run();
}
// Camera da troca, com os comandos que as cenas do jogo usam. O jogador ja controla o outro enquanto ela passa.
static GlideConfig glide; static bool gliding; static uint32_t glideEnd; static float glideFrom[3], glideLook[3], slowSet;
static void GlideStop() {
    if (!gliding) return;
    gliding = false; Cmd(0x092F).I(0).Run(); Cmd(0x0930).I(0).Run(); Cmd(0x0925).Run(); Cmd(0x02EB).Run(); Cmd(0x0373).Run();
    if (Mem<float>(0xB7CB64) == slowSet) Cmd(0x015D).F(1).Run(); // se outro mod mudou, fica como esta
}
static void GlideMark() { // onde a camera esta antes da troca
    const uint8_t* m = Mem<uint8_t*>(0xB6F028 + 0x14); if (!m) return;
    const float *front = (const float*)(m + 0x10), *pos = (const float*)(m + 0x30);
    for (int i = 0; i < 3; i++) { glideFrom[i] = pos[i]; glideLook[i] = pos[i] + front[i] * 8.f; }
}
static void GlideStart(uint8_t* ped) {
    uint8_t* car = CarOf(ped); uint8_t* e = car ? car : ped; Vec at = Pos(e), v = car ? Mem<Vec>((uintptr_t)car + 0x44) : Vec{0, 0, 0}; uint8_t* m = Mem<uint8_t*>((uintptr_t)e + 0x14);
    float a = Heading(ped) / 57.29578f; Vec f = car && m ? *(Vec*)(m + 0x10) : Vec{-std::sin(a), std::cos(a), 0};
    float speed[3] = {v.x * 50.f, v.y * 50.f, v.z * 50.f}; GlidePlan p = PlanGlide(glide, glideFrom, &at.x, &f.x, speed, car != nullptr);
    Cmd(0x0925).Run(); Cmd(0x092F).I(1).Run(); Cmd(0x0930).I(1).Run();
    Cmd(0x0936).F(glideFrom[0]).F(glideFrom[1]).F(glideFrom[2]).F(p.pos[0]).F(p.pos[1]).F(p.pos[2]).I(p.ms).I(1).Run();
    Cmd(0x0920).F(glideLook[0]).F(glideLook[1]).F(glideLook[2]).F(p.look[0]).F(p.look[1]).F(p.look[2]).I(p.ms).I(1).Run();
    if (glide.slow < 1.f && Mem<float>(0xB7CB64) == 1.f) { slowSet = glide.slow; Cmd(0x015D).F(slowSet).Run(); } else slowSet = -1;
    gliding = true; glideEnd = Mem<uint32_t>(0xB7CB84) + p.ms;
}
static void GlideFrame() {
    if (!gliding) return;
    uint8_t* ped = FindPlayerPed(-1); uint32_t now = Mem<uint32_t>(0xB7CB84);
    if (!ped || Mem<float>((uintptr_t)ped + 0x540) <= 0.f || (int)(glideEnd - now) <= 0 || glideEnd - now > 5000) GlideStop();
}
static void LookAhead() {  Cmd(0x02EB).Run(); Cmd(0x0373).Run(); }
static void SwapHeat(uint32_t now) {
    heat.LeaveChase();
    Heat h = heat; heat = otherHeat; otherHeat = h; heat.cfg = h.cfg; heat.Resume(now, Clock()); heat.lookHold = 0;
}
static void LogPlaces(const char* what, const Place& player, const Place& other) {
    Log("%s: jogador %s, parceiro %s", what, !player.car ? "a pe" : player.seat < 0 ? "dirigindo" : "de passageiro", !other.car ? "a pe" : other.seat < 0 ? "dirigindo" : "de passageiro");
}
static bool ToDenise(uint8_t* ped, uint32_t now) {
    uint8_t* d = PedOf(denise); if (!d) return false;
    int me = PedRef(ped); Place mine = PlaceOf(ped), hers = PlaceOf(d); float life = Mem<float>((uintptr_t)d + 0x540) / 300.f;
    TakeLoadout(ped, cj); int gun = mine.car ? (cj.type[4] > 0 && cj.ammo[4] > 0 ? cj.type[4] : UZI) : CjGun(); if (gun) NeedWeapon(gun);
    Cmd(0x0247).I(0).Run(); Cmd(0x0247).I(Model()).Run(); Cmd(0x0247).I(UZI_MODEL).Run(); LoadNow(); // seguros enquanto durar a troca
    if (!Loaded(0) || !Loaded(Model()) || !Loaded(UZI_MODEL)) { Log("ERRO: modelos da troca nao carregaram"); return false; }
    float full = Mem<float>((uintptr_t)ped + 0x544); if (full < 50.f) full = 100.f;
    float start = 300.f * cj.health / full; cj.npcHealth = start < 100.f ? 100.f : start > 300.f ? 300.f : start;
    Speed s1 = SpeedOf(mine.car), s2 = SpeedOf(hers.car); ForgetEscort();
    if (!GetOut(ped, me)) return false;
    Cmd(0x06C9).I(denise).Run(); Cmd(0x009B).I(denise).Run(); denise = -1;
    Unarm(me); cj.group = Mem<int>((uintptr_t)ped + 0x4D4);
    needBuild = false;
    Cmd(0x09C7).I(0).I(Model()).Run();
    if (uint8_t* info = Mem<uint8_t*>(0xA9B0C8 + Model() * 4)) Mem<int>((uintptr_t)ped + 0x4D4) = Mem<int>((uintptr_t)info + 0x24); // jeito de andar dela
    Cmd(0x048F).I(me).Run(); Cmd(0x01B2).I(me).I(UZI).I(600).Run(); Cmd(0x094E).I(me).I(1).Run();
    PutPlayer(me, hers); if (hers.car) Cmd(0x01B9).I(me).I(UZI).Run();
    cjPed = MakePed(4, 0, mine, gun, (int)cj.npcHealth);
    if (cjPed >= 0) { Cmd(0x094E).I(cjPed).I(1).Run(); if (!mine.car || mine.seat >= 0) Join(cjPed); } else Log("ERRO: o CJ nao foi criado");
    KeepSpeed(s1); if (s2.car != s1.car) KeepSpeed(s2);
    if (!glide.on) LookAhead();
    LogPlaces(Name(), hers, mine);
    Mem<float>((uintptr_t)ped + 0x540) = full * (life < .1f ? .1f : life > 1.f ? 1.f : life); Mem<float>((uintptr_t)ped + 0x548) = 0;
    SwapHeat(now); return true;
}
static Place Beside(const Place& p) { // um lugar para a Denise perto do jogador: um banco livre ou logo atras dele
    if (p.car) for (int i = 0, n = Mem<uint8_t>((uintptr_t)p.car + 0x488); i < n && i < 8; i++) if (!Mem<uint8_t*>((uintptr_t)p.car + 0x464 + i * 4)) return {p.car, i, p.pos, p.heading};
    float a = p.heading / 57.29578f, d = p.car ? 4.f : 1.5f; return Ground({p.pos.x + std::sin(a) * d, p.pos.y - std::cos(a) * d, p.pos.z}, p.heading);
}
// Volta para o CJ. swap: no lugar do CJ; senao, no lugar em que o jogador esta. withHer: a Denise continua junto.
static void ToCj(uint8_t* ped, uint32_t now, bool swap, bool withHer) {
    const bool asked = swap; int me = PedRef(ped); uint8_t* c = PedOf(cjPed);
    Place mine = PlaceOf(ped), his = c ? PlaceOf(c) : mine;
    if (!c) swap = false; else if (mine.car && mine.car == his.car) swap = true; // no mesmo carro, o CJ sempre fica com o banco dele
    const Place to = swap ? his : mine;
    float full = Mem<float>((uintptr_t)ped + 0x544); if (full < 50.f) full = 100.f;
    float life = Mem<float>((uintptr_t)ped + 0x540) / full, left = c && cj.npcHealth > 0 ? Mem<float>((uintptr_t)c + 0x540) / cj.npcHealth : 1.f;
    if (!Loaded(0)) { Cmd(0x0247).I(0).Run(); LoadNow(); needBuild = true; }
    Speed s1 = SpeedOf(mine.car), s2 = SpeedOf(his.car); ForgetEscort();
    bool out = GetOut(ped, me); Cmd(0x048F).I(me).Run(); Unarm(me);
    Mem<int>((uintptr_t)ped + 0x4D4) = cj.group;
    Cmd(0x09C7).I(0).I(0).Run(); // antes de apagar o outro CJ, que segura o modelo na memoria
    if (c) { Cmd(0x06C9).I(cjPed).Run(); Cmd(0x009B).I(cjPed).Run(); }
    cjPed = -1;
    if (needBuild) { Cmd(0x070D).I(0).Run(); needBuild = false; }
    GiveLoadout(ped, me, cj); Cmd(0x094F).I(me).Run();
    if (out && (swap || to.car)) PutPlayer(me, to);
    if (to.car) Cmd(0x01B9).I(me).I(cj.type[4] > 0 ? cj.type[4] : 0).Run(); // dentro do carro so da para usar submetralhadora
    float hp = cj.health * (left < 0 ? 0 : left > 1 ? 1 : left); Mem<float>((uintptr_t)ped + 0x540) = hp < 10.f ? 10.f : hp;
    callD.End(ACT_NONE, MSG_NONE, now); callD.lastClock = Clock(); denise = -1;
    Place hers = mine;
    if (withHer) {
        if (!swap) hers = Beside(mine);
        denise = MakePed(5, Model(), hers, UZI, life < .2f ? 60 : life > 1.f ? 300 : (int)(300 * life));
        if (denise >= 0) { callD.SpawnResult(true, now); callD.met = true; if (!hers.car || hers.seat >= 0) DeniseJoin(); }
    }
    KeepSpeed(s1); if (s2.car != s1.car) KeepSpeed(s2);
    if (swap && !(asked && glide.on)) LookAhead(); // na troca pedida, a camera vai passando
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
static Perks perks;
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
static void TickEscort(uint32_t now, uint8_t* ped, bool playing, int stars) {
    int h = swap_.Active() ? cjPed : denise; uint8_t* c = PedOf(h); uint8_t* car = CarOf(ped);
    bool shoot = gunHit, leave = exitHit; gunHit = exitHit = false;
    if (!c || !playing || Mem<float>((uintptr_t)c + 0x540) <= 0.f) { if (pilot.mode || npcGun || fetch_.on) { pilot.Reset(); fetch_.Reset(); npcGun = false; } c = nullptr; }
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
        float far_ = Dist(Pos(c), Pos(car ? car : ped)); Fetch::Act go = fetch_.Step(now, !it.car && !npcGun && !pilot.mode, far_);
        if (go == Fetch::GO) { Log("t=%u parceiro longe, vem correndo: %.0f m", now, far_); Cmd(0x06C9).I(h).Run(); Cmd(0x05D9).I(h).I(PedRef(ped)).I(20000).F(6).Run(); }
        else if (go == Fetch::NEAR_ && !it.car) { Log("t=%u parceiro voltou: %.0f m", now, far_); Cmd(0x0687).I(h).Run(); } // volta para o grupo no proximo segundo
        // Parceiro no banco do passageiro, com a policia atras
        const bool ace = perks.cfg.on && callD.who == 0 && !swap_.Active(); // a Denise atira melhor
        uint8_t* cop = together && it.seat >= 0 && stars ? CopNear(Pos(car), ace ? 75.f : 50.f) : nullptr;
        if (cop && (!npcGun || now - npcGunAt > 1500)) { if (!npcGun) Log("t=%u parceiro atirando da janela", now); if (!npcGun && ace) Cmd(0x02E2).I(h).I(95).Run();
            npcGun = true; npcGunAt = now; DriveBy(h, PedRef(cop), it.seat, ace ? 90.f : 60.f, ace ? 100 : 70); }
        else if (npcGun && !cop && (!together || !stars || now - npcGunAt > 4000)) { npcGun = false; Cmd(0x0687).I(h).Run(); if (ace) Cmd(0x02E2).I(h).I(70).Run(); }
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
static bool Busy() { return pilot.mode != PI_NONE || npcGun || fetch_.on || fire.Active(); } // dirigindo, atirando ou fugindo do fogo: fora do grupo por enquanto
static void ForgetSwap() { swap_.Reset(); otherHeat.Reset(); for (Heat& h : girlHeat) h.Reset(); cjPed = -1; needBuild = false; faded = false; GlideStop(); ForgetEscort(); fire.Reset(); fireRef = -1; aiDroveAt = 0; }
static void TickSwap(uint32_t now, uint8_t* ped, bool playing, bool mission, int stars) {
    if (!swap_.cfg.on) return;
    SwapInput in = {}; bool active = swap_.Active(); uint8_t* o = PedOf(active ? cjPed : denise);
    in.ms = now; in.key = swapKey.hit && !gliding; swapKey.hit = false;
    in.playing = playing; in.mission = mission; in.date = (Mem<int>(SCRIPT + 390 * 4) & 0x22) != 0; in.outside = Mem<int>(0xB72914) == 0;
    in.savePoint = active && !CarOf(ped) && NearSave(Pos(ped)); in.quick = glide.on || stars || CarOf(ped) || (o && CarOf(o)); in.bond = AnyBond() ? bonds[callD.who].s.value : 100.f;
    in.with = callD.st == Call::WITH; in.ok = Settled(ped); in.vehicle = BadVehicle(ped) || (o && BadVehicle(o)); in.ready = true;
    in.exists = o && Mem<uint16_t>((uintptr_t)o + 0x22) == (active ? 0 : Model());
    if (in.exists) {
        float hp = Mem<float>((uintptr_t)o + 0x540); int st = Mem<int>((uintptr_t)o + 0x530);
        in.dead = hp <= 0.f || st == 54 || st == 55; in.low = hp < 60.f; in.otherOk = Settled(o); in.dist = Dist(Pos(o), Pos(ped));
        if (active) LogDamage(now, o, ped, in.dist, "CJ", cjPed);
    }
    SwapOut r = swap_.Step(in);
    if (!r.act && !r.msg && swap_.quick && (swap_.st == Swap::GOING || swap_.st == Swap::BACK)) r = swap_.Step(in); // sem tela preta, troca na hora
    bool move = glide.on && (r.act == SW_DENISE || r.act == SW_CJ); if (move) GlideMark();
    if ((r.act && r.act != SW_JOIN) || r.msg) Log("t=%u troca: estado %d, acao %d, aviso %d, dist %.0f, vinculo %.0f", now, swap_.st, r.act, r.msg, in.dist, in.bond);
    switch (r.act) {
    case SW_FADE:   Fade(false); break;
    case SW_CANCEL: Fade(true); break;
    case SW_DENISE: if (!ToDenise(ped, now)) { swap_.Reset(); r.msg = SM_NOT_NOW; } Fade(true); break;
    case SW_CJ:         ToCj(ped, now, true, true); Fade(true); break;
    case SW_HERE:       ToCj(ped, now, false, true); Fade(true); break;
    case SW_HERE_ALONE: ToCj(ped, now, false, false); if (r.msg == SM_DIED) callD.hurt[callD.who] = callD.cfg.hurtHours * 60; if (!mission) Fade(true); break;
    case SW_JOIN:       if (in.dist < 45.f && !Busy()) Join(cjPed); break;
    default: break;
    }
    if (move && r.msg != SM_NOT_NOW) GlideStart(ped);
    if (r.act && r.act != SW_JOIN && r.act != SW_FADE) Log("troca feita: modelo do jogador %d", Mem<uint16_t>((uintptr_t)ped + 0x22));
    if (!r.msg) return;
    char b[200]; const char* k = swapKey.Label(UsingPad());
    switch (r.msg) {
    case SM_IS_DENISE:
        if (PlaceOf(ped).seat >= 0) snprintf(b, sizeof b, "Voce esta com a ~g~%s~w~ e o CJ dirige. Aperte o botao de tiro para atirar da janela. ~y~%s~w~ volta para ele.", Name(), k);
        else snprintf(b, sizeof b, "Voce esta com a ~g~%s~w~. O CJ vai com voce. Aperte ~y~%s~w~ para voltar para ele.", Name(), k);
        break;
    case SM_IS_CJ:      if (PlaceOf(ped).seat >= 0) snprintf(b, sizeof b, "Voce voltou para o ~g~CJ~w~. A %s dirige.", Name()); else snprintf(b, sizeof b, "Voce voltou para o ~g~CJ~w~."); break;
    case SM_CALL_FIRST: snprintf(b, sizeof b, "Chame uma namorada primeiro, com ~y~%s~w~.", callKey.Label(UsingPad())); break;
    case SM_LOW:        snprintf(b, sizeof b, "Para jogar com a %s o vinculo precisa ser %d. Agora: ~r~%d~w~.", Name(), swap_.cfg.minBond, (int)(in.bond + .5f)); break;
    case SM_VEHICLE:    snprintf(b, sizeof b, "Neste veiculo nao da para trocar."); break;
    case SM_FOOT:       snprintf(b, sizeof b, "Para trocar, os dois precisam estar no chao ou sentados no carro."); break;
    case SM_FAR:        snprintf(b, sizeof b, "A %s esta longe demais para trocar.", Name()); break;
    case SM_FORCED:     snprintf(b, sizeof b, "Voce voltou para o CJ: missoes e encontros sao so com ele."); break;
    case SM_SAVE:       snprintf(b, sizeof b, "Voce voltou para o CJ. So da para salvar com ele."); break;
    case SM_DIED:       snprintf(b, sizeof b, "A %s vai ficar ~r~%d horas~w~ sem atender. Voce voltou para o CJ.", Name(), callD.cfg.hurtHours); break;
    case SM_CJ_DOWN:    snprintf(b, sizeof b, "O CJ caiu! Voce voltou para ele, muito ferido."); break;
    case SM_CJ_LOW:     snprintf(b, sizeof b, "O CJ esta muito ferido! Voltando para ele."); break;
    default:            snprintf(b, sizeof b, "Nao da para trocar agora."); break;
    }
    Say(b);
}

static float MetersPerSecond(uint8_t* c) { const float* v = (const float*)(c + 0x44); return std::sqrt(v[0] * v[0] + v[1] * v[1] + v[2] * v[2]) * 50.f; } // m/s
static void TickPerks(uint32_t now, uint8_t* ped, int girl, bool playing, int stars) {
    uint8_t* car = CarOf(ped); int type = car ? Mem<int>((uintptr_t)car + 0x594) : -1; PerkInput in = {};
    in.ms = now; in.girl = girl; in.stars = stars; in.playing = playing; in.inCar = car != nullptr; in.speed = car ? MetersPerSecond(car) : 0;
    in.carHealth = type == 0 || type == 1 || type == 2 || type == 9 ? Mem<float>((uintptr_t)car + 0x4C0) : -1.f;
    in.health = Mem<float>((uintptr_t)ped + 0x540); in.maxHealth = Mem<float>((uintptr_t)ped + 0x544); in.bond = girl >= 0 && AnyBond() ? bonds[girl].s.value : 100.f;
    PerkOut o = perks.Step(in); char b[160];
    if (o.heal > 0) { Mem<float>((uintptr_t)ped + 0x540) = in.health + o.heal; perks.hp = in.health + o.heal; }
    static const char* hints[] = {
        "A ~g~Denise~w~ atira mais longe e com melhor mira da janela do carro.", "A ~g~Michelle~w~ conserta o carro: com ela junto, fique parado por 3 segundos sem estrelas.",
        "A ~g~Helena~w~ traz municao para as suas armas quando chega.", "Com a ~g~Barbara~w~ por perto, a policia esquece voce mais rapido.",
        "A ~g~Katie~w~ cura voce aos poucos quando nao ha luta nem policia.", "A ~g~Millie~w~ consegue dinheiro de vez em quando."};
    switch (o.act) {
    case PK_HINT:  Say(hints[girl]); break;
    case PK_STOP:  Say("Este carro esta mal. Pare por 3 segundos e a ~g~Michelle~w~ conserta."); break;
    case PK_FIX:   Cmd(0x0A30).I(VehicleRef(car)).Run(); Say("A ~g~Michelle~w~ consertou o carro."); break;
    case PK_MONEY: Cmd(0x0109).I(0).I(o.money).Run(); snprintf(b, sizeof b, "A Millie conseguiu ~g~$%d~w~ para voce.", o.money); Say(b); break;
    case PK_AMMO: {
        static const int add[13] = {0, 0, 34, 14, 60, 60, 10, 0, 2, 0, 0, 0, 0}; int n = 0;
        for (int i = 0; i < 13; i++) { // so para as armas de fogo e granadas que ele ja tem
            int w = Mem<int>((uintptr_t)ped + 0x5A0 + i * 0x1C); if (!add[i] || w <= 0) continue;
            Cmd(0x0114).I(PedRef(ped)).I(w).I(add[i]).Run(); n++;
        }
        if (n) { perks.GaveAmmo(now); Say("A ~g~Helena~w~ trouxe municao para as suas armas."); }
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
        pendingLoad = 0; lastPed = ped; lastStep = 0;
    }
    if (ped != lastPed) { heat.Reset(); ForgetGirls(); lastPed = ped; lastStep = 0; }
    uint32_t now = Mem<uint32_t>(0xB7CB84);
    if (lastStep && now >= lastStep && now - lastStep < 250 && !swapKey.hit && !callKey.hit) return; // um atalho nao espera
    if (!lastStep) Log("jogo rodando, t=%u", now);
    static bool fixed; if (!fixed) { fixed = true; if (heat.cfg.fixFxs) FixFxsFuncs(); }
    lastStep = now;

    if (savedAsDenise) { savedAsDenise = false; Say("O jogo ~r~nao foi salvo~w~: salve com o CJ."); }
    if (saveFailed) { saveFailed = false; SetHelpMessage("HeatSA: o Heat ~r~nao foi salvo~w~ neste save.", true, false, false); }
    Input in{}; Vec p = Pos(ped); uint8_t* car = CarOf(ped);
    in.ms = now; in.clockMin = Clock();
    in.stars = Mem<int>((uintptr_t)wanted + 0x2C);
    in.playing = Mem<uint8_t>(0xB7CD98 + 0xDC) == 0 && Mem<float>((uintptr_t)ped + 0x540) > 0.f;
    in.mission = IsOnMission() || Mem<uint8_t>(0xB5F851);
    in.blocked = in.mission || Mem<int>(0xB72914) != 0 || (Mem<uint8_t>((uintptr_t)wanted + 0x1E) & 7);
    in.x = p.x; in.y = p.y; in.carRef = -1;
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
    if (perks.cfg.on && first == 3) in.cool = perks.cfg.cool;
    TickBond(now, in.playing ? near_ : 0, in.mission);
    if (swap_.st == Swap::CJ) TickCall(now, ped, in.playing, in.mission, near_); else { callKey.hit = false; menu.Reset(); }
    int was = swap_.Active(); TickSwap(now, ped, in.playing, in.mission, in.stars);
    if ((callD.cfg.on || swap_.cfg.on) && !in.mission) TickEscort(now, ped, in.playing, in.stars);
    if (swap_.Active() != was) return; // o resto usa a posicao, a roupa e as armas de antes da troca
    TickPerks(now, ped, first, in.playing && !in.mission, in.stars);

    End end; int before = heat.prevStars, top = heat.maxStars;
    Output o = heat.Step(in); end = o.end;
    char seen[128], mate[40] = "o ~r~CJ~w~"; if (o.sawPartner && in.partner != 7) snprintf(mate, sizeof mate, "a ~r~%s~w~", NAME[in.partner - 1]);
    if (o.ev == EV_CAR_MARKED && o.sawPartner) snprintf(seen, sizeof seen, "Os tiras marcaram este ~r~carro~w~ e viram voce com %s.", mate);
    if (o.ev == EV_PARTNER) snprintf(seen, sizeof seen, "Os tiras viram voce com %s. Juntos, voces sao reconhecidos mais rapido.", mate);
    switch (o.ev) { // sem acentos: a fonte do jogo usa outra tabela de caracteres
    case EV_ZONE:            Say("Zona quente em ~r~vermelho~w~ no mapa. Troque de roupa e de carro antes de voltar."); break;
    case EV_CAR_MARKED:      Say(o.sawPartner ? seen : "Os tiras marcaram este ~r~carro~w~."); break;
    case EV_CAR_CLEAN:       Say("Pintura nova: este carro esta ~g~limpo~w~."); break;
    case EV_RECOGNISED_CAR:  Say("Os tiras reconheceram o seu ~r~carro~w~!"); break;
    case EV_RECOGNISED_LOOK: Say("Os tiras ~r~reconheceram~w~ voce!"); break;
    case EV_PARTNER:         Say(seen); break;
    case EV_LOOK_CLEAN:      Say("Visual novo: os tiras perderam uma ~g~pista~w~."); break;
    default: break;
    }
    static const char* ends[] = {"", "escapou", "preso ou morto", "era missao", "outro save"};
    if (!before && in.stars) Log("t=%u fuga comecou, estrelas=%d", now, in.stars);
    if (end) Log("t=%u fuga acabou: %s, maximo=%d", now, ends[end], top);
    if (o.ev) Log("t=%u evento=%d estrelas=%d pos=%.0f,%.0f pistas=%d%d%d%d%d", now, o.ev, o.giveStars, p.x, p.y, heat.known[0], heat.known[1], heat.known[2], heat.known[3], heat.known[4]);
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
static void* icon[ICONS]; static void* dot; static int iconState; // 0 = falta criar, 1 = prontos, -1 = falhou
// Uma bolinha branca com borda preta; a cor vem na hora de desenhar
static void DotPixel(int x, int y, uint8_t* q) {
    float a = x + .5f - ICON_SIZE / 2.f, b = y + .5f - ICON_SIZE / 2.f, r = std::sqrt(a * a + b * b) / (ICON_SIZE / 2.f);
    float in = (.70f - r) * 16, out = (.96f - r) * 16; q[0] = in <= 0 ? 0 : in >= 1 ? 255 : (uint8_t)(255 * in); q[1] = out <= 0 ? 0 : out >= 1 ? 255 : (uint8_t)(255 * out);
}
static void* MakeTexture(int n) { // n = ICONS: a bolinha
    Image* im = ((Image* (__cdecl*)(int, int, int))0x8026E0)(ICON_SIZE, ICON_SIZE, 32);
    if (!im || !((Image* (__cdecl*)(Image*))0x8027A0)(im)) { Log("ERRO: imagem do icone %d", n); return nullptr; }
    for (int y = 0; y < ICON_SIZE; y++) for (int x = 0; x < ICON_SIZE; x++) {
        uint8_t* p = im->pixels + y * im->stride + x * 4; uint8_t q[2];
        if (n < ICONS) { q[0] = ICON_DATA[n][y * ICON_SIZE + x][0]; q[1] = ICON_DATA[n][y * ICON_SIZE + x][1]; } else DotPixel(x, y, q);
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
    if (!(dot = MakeTexture(ICONS))) return false;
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
static bool dotReady; static float dotAt[2];
static uint8_t* Partner() { uint8_t* c = PedOf(swap_.Active() ? cjPed : denise); return c && Mem<float>((uintptr_t)c + 0x540) > 0.f ? c : nullptr; }
static void DrawDot() {
    if (!Icons()) return;
    static const uint8_t pink[4] = {255, 95, 175, 255}, green[4] = {70, 200, 80, 255};
    float size = Mem<int>(0xC17048) * (11.f / 448.f); Drawing d; DrawTexture(&dot, dotAt[0] - size / 2, dotAt[1] - size / 2, size, swap_.Active() ? green : pink);
}
static bool PlaceDot() { // com as mesmas contas que o jogo usa para os icones dele, no radar e no mapa do menu
    uint8_t* c = Partner(); if (!c || !showDot) return false;
    uint8_t* car = CarOf(c); Vec p = Pos(car ? car : c); float at[2] = {p.x, p.y}, in[2] = {};
    ((void (__cdecl*)(float*, const float*))0x583530)(in, at); ((float (__cdecl*)(float*))0x5832F0)(in);
    ((void (__cdecl*)(float*, const float*))0x583480)(dotAt, in); return true;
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
    Text(left + 8 * u, top + 6 * u, .30f * u, .85f * u, grey, "Ligar para");
    for (int i = 0; i < menu.n; i++) {
        char t[32]; if (pad) snprintf(t, sizeof t, "%s", NAME[menu.id[i]]); else snprintf(t, sizeof t, "%d  %s", i + 1, NAME[menu.id[i]]);
        Text(left + 10 * u, top + 26 * u + i * row, .36f * u, 1.f * u, i == menu.sel ? white : grey, t);
    }
    Text(left + 8 * u, top + high - 15 * u, .22f * u, .70f * u, grey, pad ? "Cima e baixo escolhe, direita liga" : "Numero liga, a mesma tecla fecha");
    ((void (__cdecl*)())0x71A210)();
}
// Usa a mesma escala que o jogo (ou o Widescreen Fix) usa para as estrelas
static float HudScale(uintptr_t at, uint16_t op, float normal) {
    return Mem<uint16_t>(at) == op ? *Mem<float*>(at + 2) : normal;
}
static void DrawIcons() {
    static unsigned count[ICONS]; static uint32_t cleanAt[ICONS];
    if (!visible || !heat.cfg.showIcons || iconState < 0) return;
    if (!Icons()) return;
    uint32_t now = Mem<uint32_t>(0xB7CB84);
    float W = (float)Mem<int>(0xC17044), H = (float)Mem<int>(0xC17048);
    float sx = W * HudScale(0x58DD00, 0x05D9, 1 / 640.f), sy = H * HudScale(0x58DDF4, 0x0DD8, 1 / 448.f);
    float size = heat.cfg.iconSize * sy, right = W - (29.f + heat.cfg.iconX) * sx, top0 = IconsTop(HudScale(0x58DDFA, 0x05D9, 114.f), HudScale(0x58DD6E, 0x0DD8, 1.21f), Mem<uint8_t>(0xB7CEE7));
    float top = (top0 + heat.cfg.iconY) * sy; // le as mesmas medidas que o jogo usa para desenhar as estrelas

    Drawing states;
    static const int order[ICONS] = {WEAPON, SEEN_CAR, CLOTHES, FACE, PARTNER}; // da direita para a esquerda
    for (int n : order) {
        if (heat.cleaned[n] != count[n]) { cleanAt[n] = heat.cleaned[n] > count[n] ? now : 0; count[n] = heat.cleaned[n]; }
        uint8_t c[4] = {225, 30, 35, 235};
        if (heat.known[n]) { if (heat.seen[n]) c[3] = (uint8_t)(200 + 55 * std::sin(now * 0.012f)); }
        else if (cleanAt[n] && now - cleanAt[n] < 1500) { c[0] = c[1] = c[2] = 255; c[3] = (uint8_t)(235 - 235 * (now - cleanAt[n]) / 1500); } // pista perdida
        else continue;
        DrawTexture(&icon[n], right - size, top, size, c);
        right -= size * 1.15f;
    }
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
static uintptr_t Chain(uintptr_t at, void* to, const char* name) {
    if (Mem<uint8_t>(at) != 0xE8) { Log("ERRO: %s (%08X) ja foi alterado por outro mod", name, (unsigned)at); return 0; }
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
static void __cdecl OnGame() { ((void (__cdecl*)())prevGame)(); if (callD.cfg.on || swap_.cfg.on) PollKey(); Tick(); GlideFrame(); }
static void __cdecl OnHud()  { dotReady = false; ((void (__cdecl*)())prevHud)(); if (dotReady) DrawDot(); DrawBar(); DrawIcons(); DrawMenu(); }
// Desvia a propria funcao dos territorios de gangue: a mancha sai por cima deles e
// por baixo da rota do GPS Redux, no radar e no mapa do menu.
static void __cdecl OnGangOverlay(int menu) { ((void (__cdecl*)(int))overlay)(menu); DrawZones((menu & 0xFF) != 0); if (PlaceDot()) { if (menu & 0xFF) DrawDot(); else dotReady = true; } } // no radar, a bolinha sai depois da moldura
static bool HookOverlay() {
    const uintptr_t at = 0x586650; static const uint8_t orig[6] = {0x8A, 0x0D, 0x6C, 0xA3, 0xBA, 0x00}; // mov cl, [0xBAA36C]
    if (memcmp((void*)at, orig, 6)) { Log("ERRO: a funcao dos territorios ja foi alterada por outro mod"); return false; }
    overlay = (uint8_t*)VirtualAlloc(nullptr, 16, MEM_COMMIT | MEM_RESERVE, PAGE_EXECUTE_READWRITE); if (!overlay) return false;
    memcpy(overlay, orig, 6); overlay[6] = 0xE9; Mem<int32_t>((uintptr_t)overlay + 7) = (int32_t)(at + 6 - ((uintptr_t)overlay + 11));
    DWORD old; if (!VirtualProtect((void*)at, 6, PAGE_EXECUTE_READWRITE, &old)) return false;
    Mem<uint8_t>(at) = 0xE9; Mem<int32_t>(at + 1) = (int32_t)((uintptr_t)OnGangOverlay - at - 5); Mem<uint8_t>(at + 5) = 0x90;
    VirtualProtect((void*)at, 6, old, &old); FlushInstructionCache(GetCurrentProcess(), (void*)at, 6);
    Log("ok: mancha no mapa"); return true;
}
static __attribute__((noinline)) void Install() {
    if (!HookOverlay()) return; // sem a mancha nao vale ligar o resto
    prevHud  = Chain(0x53E4FF, (void*)OnHud,  "barra");
    prevGame = Chain(0x53E981, (void*)OnGame, "logica");
    prevLoad = Chain(0x53C70B, (void*)OnLoad, "carregar save");
    if (prevLoad) prevSave = Chain(0x619081, (void*)OnSave, "salvar");
    if (!prevGame || !prevSave || !callD.cfg.on) swap_.cfg.on = 0; // sem o bloqueio do save, nada de troca
    if (swap_.cfg.on && !HookRebuild()) swap_.cfg.on = 0;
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
    LoadKey(callKey, "TeclaChamar", "BotaoChamar", "BotaoChamar2"); LoadKey(swapKey, "TeclaTrocar", "BotaoTrocar", "BotaoTrocar2");
    PerkConfig& pk = perks.cfg; pk.on = I("Partes", "Beneficios", 1); pk.cool = I("Beneficios", "BarbaraVezes", pk.cool); pk.ammoHours = I("Beneficios", "HelenaHoras", pk.ammoHours);
    pk.moneyMinutes = I("Beneficios", "MillieMinutos", pk.moneyMinutes); if (pk.moneyMinutes < 1) pk.moneyMinutes = 1; pk.heal = F("Beneficios", "KatieVidaPorSegundo", pk.heal, 0.f);
    swap_.cfg.on = I("Partes", "ControlarDenise", 1); swap_.cfg.maxDist = F("Denise", "DistanciaParaTrocar", swap_.cfg.maxDist, 20.f); if (swap_.cfg.maxDist > 250.f) swap_.cfg.maxDist = 250.f;
    if (callD.cfg.leaveDist < swap_.cfg.maxDist + 30.f) callD.cfg.leaveDist = swap_.cfg.maxDist + 30.f; // ela nao vai embora enquanto ainda da para trocar
    glide.on = I("Denise", "TrocaComCamera", 1); glide.slow = I("Denise", "CameraLenta", 45) / 100.f; if (glide.slow < .1f) glide.slow = .1f; if (glide.slow > 1.f) glide.slow = 1.f; swap_.cfg.minBond = I("Denise", "VinculoParaControlar", swap_.cfg.minBond);
    b.warnDays = I("Denise", "DiasParaAviso", b.warnDays); if (b.warnDays < 1) b.warnDays = 1;
    b.dropDays = I("Denise", "DiasParaQueda", b.dropDays); if (b.dropDays <= b.warnDays) b.dropDays = b.warnDays + 1;
    b.dropPerDay = F("Denise", "QuedaPorDia", b.dropPerDay, 0.f); for (Bond& i : bonds) i.cfg = b;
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
    Log("HeatSA v1.0");
    if (GetModuleHandleA(nullptr) != (HMODULE)0x400000 || (Mem<uint32_t>(0x82457C) != 0x94BF && Mem<uint32_t>(0x8245BC) != 0x94BF)) {
        Log("ERRO: este mod precisa do GTA SA 1.0 US"); return TRUE;
    }
    heat.Reset(); ForgetGirls(); LoadConfig();
    OpenFile_ = reinterpret_cast<decltype(OpenFile_)>(reinterpret_cast<void*>(GetProcAddress(GetModuleHandleA("kernel32.dll"), "CreateFileA")));
    if (!OpenFile_) { Log("ERRO: CreateFileA"); heat.cfg.save = 0; }
    Log("partes: zona=%d carro=%d personagem=%d cumplice=%d vinculo=%d chamar=%d controlar=%d", heat.cfg.useZone, heat.cfg.useCar, heat.cfg.useLook, heat.cfg.usePartner, AnyBond(), callD.cfg.on, swap_.cfg.on);
    if (!heat.cfg.enabled) { Log("desligado no ini"); return TRUE; }
    Install();
    return TRUE;
}
