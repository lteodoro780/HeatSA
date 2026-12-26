// HeistSA v1.0 - assalto simples nas lanchonetes, com bandana e com a namorada, para GTA SA 1.0 US
#include <windows.h>
#include <cstdio>
#include <cstdarg>
#include <cstdlib>
#include <cstring>
#include <initializer_list>
#ifndef MOD_NAME
#define MOD_NAME "HeistSA" // nome definitivo; a HeatSA procura HeistSA.asi
#endif
#include "logic.h"
#include "device.h"
#include "texts.h"

template <class T> static T& Mem(uintptr_t a) { return *reinterpret_cast<T*>(a); }
struct Vec { float x, y, z; };
struct Pool { uint8_t* obj; uint8_t* flags; int size; };
static auto FindPlayerPed  = (uint8_t* (__cdecl*)(int))0x56E210;
static auto FindWanted     = (uint8_t* (__cdecl*)(int))0x56E230;
static auto SetHelpMessage = (void (__cdecl*)(const char*, bool, bool, bool))0x588BE0;
static auto IsOnMission    = (bool (__cdecl*)())0x464D50;
static const uintptr_t GAME_MS = 0xB7CB84, AREA = 0xB72914;

static char iniPath[MAX_PATH], logPath[MAX_PATH];
static struct { int on = 1, stars = 2, starsCall = 1, girl = 1, masks = 1, key = 'B', pad = 4, sound = 1; } cfg;
static Heist heist; static MaskRule mask;

static void Log(const char* f, ...) {
    if (FILE* h = fopen(logPath, "a")) { va_list v; va_start(v, f); vfprintf(h, f, v); va_end(v); fputc('\n', h); fclose(h); }
}
static Vec Pos(uint8_t* e) { uint8_t* m = Mem<uint8_t*>((uintptr_t)e + 0x14); return m ? *(Vec*)(m + 0x30) : *(Vec*)(e + 4); }
static float Life(uint8_t* p) { return Mem<float>((uintptr_t)p + 0x540); }
static bool Alive(uint8_t* p) { int st = Mem<int>((uintptr_t)p + 0x530); return Life(p) > 0.f && st != 54 && st != 55; }
static bool InCar(uint8_t* p) { return Mem<uint32_t>((uintptr_t)p + 0x46C) & 0x100; }
static int ModelOf(uint8_t* c) { return Mem<uint16_t>((uintptr_t)c + 0x22); }
static int PedRef(uint8_t* c) { Pool* p = Mem<Pool*>(0xB74490); int i = (int)((c - p->obj) / 0x7C4); return (i << 8) | p->flags[i]; }
static uint8_t* PedOf(int ref) { Pool* p = Mem<Pool*>(0xB74490); int i = ref >> 8; return ref >= 0 && p && i < p->size && p->flags[i] == (ref & 0xFF) ? p->obj + i * 0x7C4 : nullptr; }
static float Dist(const Vec& a, const Vec& b) { return __builtin_sqrtf((a.x - b.x) * (a.x - b.x) + (a.y - b.y) * (a.y - b.y) + (a.z - b.z) * (a.z - b.z)); }
static bool IsGun(int w) { return (w >= 22 && w <= 34) || w == 38; }
static int GunIn(uint8_t* c, bool hand) { // arma de fogo na mao, ou a primeira que tiver
    int cur = Mem<uint8_t>((uintptr_t)c + 0x718);
    for (int s = 2; s <= 7; s++) { if (hand && s != cur) continue; int w = Mem<int>((uintptr_t)c + 0x5A0 + s * 0x1C); if (IsGun(w) && Mem<int>((uintptr_t)c + 0x5AC + s * 0x1C) > 0) return w; }
    return 0;
}
static void Say(const char* f, ...) { char b[200]; va_list v; va_start(v, f); vsnprintf(b, sizeof b, f, v); va_end(v); SetHelpMessage(b, true, false, false); }

// Comandos do proprio jogo, os mesmos do main.scm
struct Cmd {
    uint8_t code[128]; int n = 0; alignas(4) uint8_t thread[0x400];
    explicit Cmd(uint16_t op) { memcpy(code, &op, 2); n = 2; }
    Cmd& I(int v)   { code[n++] = 1; memcpy(code + n, &v, 4); n += 4; return *this; }
    Cmd& F(float v) { code[n++] = 6; memcpy(code + n, &v, 4); n += 4; return *this; }
    Cmd& S(const char* t) { int l = (int)strlen(t); code[n++] = 14; code[n++] = (uint8_t)l; memcpy(code + n, t, l); n += l; return *this; }
    Cmd& Out(uint16_t slot) { code[n++] = 3; memcpy(code + n, &slot, 2); n += 2; return *this; }
    int Local(int slot) { int v; memcpy(&v, thread + 0x3C + 4 * slot, 4); return v; }
    float LocalF(int slot) { float v; memcpy(&v, thread + 0x3C + 4 * slot, 4); return v; }
    bool Run() {
        memset(thread, 0, sizeof thread); memcpy(thread + 8, "heist", 6);
        *(uint8_t**)(thread + 0x10) = *(uint8_t**)(thread + 0x14) = code; thread[0xC4] = 1;
        ((char (__thiscall*)(void*))0x469EB0)(thread); return thread[0xC5] != 0;
    }
};
#include "mask.h"

// As tres redes de lanchonete: area do interior, funcionario e onde o jogo o cria (foodbrains.scm)
static const struct { int area, model; Vec at; } FOOD[3] = {{5, 155, {377.3f, -117.18f, 1000.64f}}, {9, 167, {371.54f, -4.49f, 1000.86f}}, {10, 205, {378.41f, -65.86f, 1000.51f}}};
static int clerk = -1, mate = -1, gaveGun; static bool askedAnim, askedSound, askedGun; static Vec door; static uint32_t aimAsk, lastMs; static uint8_t* lastPed;

static uint8_t* FindClerk() {
    if (uint8_t* c = PedOf(clerk)) return c; // vivo ou caido, continua sendo ele
    clerk = -1; int area = Mem<int>(AREA); Pool* p = Mem<Pool*>(0xB74490); if (!p) return nullptr;
    for (auto& f : FOOD) if (f.area == area) for (int i = 0; i < p->size; i++) {
        if (p->flags[i] & 0x80) continue;
        uint8_t* c = p->obj + i * 0x7C4; if (ModelOf(c) == f.model && Dist(Pos(c), f.at) < 4.f) { clerk = (i << 8) | p->flags[i]; return c; }
    }
    return nullptr;
}
// Namorada (ou o CJ, quando se joga com ela): alguem do grupo criado por script ou mod, ou um dos seis modelos
static uint8_t* FindMate(uint8_t* ped) {
    if (!cfg.girl) return nullptr;
    Vec me = Pos(ped); uint8_t area = Mem<uint8_t>((uintptr_t)ped + 0x2F); Pool* p = Mem<Pool*>(0xB74490); bool iAmGirl = ModelOf(ped) >= 190 && ModelOf(ped) <= 195;
    auto Fits = [&](uint8_t* c) { int m = ModelOf(c); return c != ped && Mem<uint8_t>((uintptr_t)c + 0x484) == 2 && Alive(c) && Mem<uint8_t>((uintptr_t)c + 0x2F) == area && Dist(Pos(c), me) < 15.f && (iAmGirl ? m == 0 || m >= 290 : m >= 190 && m <= 195); };
    uint8_t* c = PedOf(mate); if (c && Fits(c)) return c;
    for (int i = 0; p && i < p->size; i++) { if (p->flags[i] & 0x80) continue; c = p->obj + i * 0x7C4; if (Fits(c)) { mate = (i << 8) | p->flags[i]; return c; } }
    return nullptr;
}
static int TaskStatus(int ref, int task) { Cmd c(0x062E); c.I(ref).I(task).Out(0).Run(); return c.Local(0); } // 7 = nao esta fazendo

// shopkeeper.scm manda levantar as maos sempre que a ordem 05C4 nao esta ativa. A entrega do dinheiro entra no registro de ordens
// com o numero 05C4, e assim ele espera a animacao acabar antes de mandar levantar as maos de novo
static void ClerkGives(int ref, uint8_t* c) {
    Cmd(0x0812).I(ref).S("SHP_ROB_GIVECASH").S("SHOP").F(4.f).I(0).I(0).I(0).I(0).I(-1).Run();
    for (int i = 0; i < 128; i++) { uintptr_t r = 0xC0B1E8 + 0x14 * i; if (Mem<uint8_t*>(r + 0xC) == c && Mem<int>(r) == 0x0812) { Mem<int>(r) = 0x05C4; return; } }
    Log("aviso: ordem da entrega nao apareceu no registro");
}
#include "helper.h"
static int GunModel() { return 346; } // a 9mm
static void MateWorks(uint32_t now, uint8_t* m, int target) { // aponta para o atendente enquanto dura
    int ref = PedRef(m); if (InCar(m)) return;
    int gun = GunIn(m, false);
    if (!gun) {
        if (!askedGun) { askedGun = true; Cmd(0x0247).I(GunModel()).Run(); }
        if (!Cmd(0x0248).I(GunModel()).Run()) return;
        Cmd(0x01B2).I(ref).I(22).I(60).Run(); gun = gaveGun = 22; Log("t=%u ela recebeu uma pistola", now);
    }
    if (now - aimAsk < 700) return;
    aimAsk = now;
    if (GunIn(m, true) != gun) Cmd(0x01B9).I(ref).I(gun).Run();
    if (TaskStatus(ref, 0x0635) == 7) { Cmd(0x0635).I(ref).I(target).I(60000).Run(); Log("t=%u ela aponta para o atendente", now); }
}
static void MateStops() {
    if (uint8_t* m = PedOf(mate)) if (aimAsk && Alive(m)) {
        int ref = PedRef(m); if (TaskStatus(ref, 0x0635) != 7) Cmd(0x0687).I(ref).Run();
        if (gaveGun) Cmd(0x0555).I(ref).I(gaveGun).Run();
    }
    gaveGun = 0; aimAsk = 0;
}
static void Stars(int n) { uint8_t* w = FindWanted(-1); int cur = w ? Mem<int>((uintptr_t)w + 0x2C) : 0; if (n > cur) Cmd(0x010E).I(0).I(n).Run(); }
static int StarsNow() { uint8_t* w = FindWanted(-1); return w ? Mem<int>((uintptr_t)w + 0x2C) : 0; }
static void Release() { // devolve ao jogo o que foi pedido
    if (askedAnim) Cmd(0x04EF).S("SHOP").Run();
    if (askedSound) Cmd(0x040D).I(3).Run();
    if (askedGun) Cmd(0x0249).I(GunModel()).Run();
    askedAnim = askedSound = askedGun = false; clerk = -1;
}
static void Forget() { heist.Reset(); mask.Reset(); clerk = mate = -1; gaveGun = 0; askedAnim = askedSound = askedGun = false; aimAsk = 0; ForgetHelper(); for (Wearer& w : wearer) w.ref = w.model = -1; }

static bool KeyHit() {
    static bool was; DWORD pid = 0; GetWindowThreadProcessId(GetForegroundWindow(), &pid);
    bool down = cfg.key && pid == GetCurrentProcessId() && (GetAsyncKeyState(cfg.key) & 0x8000); bool hit = down && !was; was = down; return hit;
}
struct PadState { DWORD packet; WORD buttons; BYTE lt, rt; SHORT stick[4]; };
static Device input; static bool padNow, padOn; // padNow: o controle esta sendo usado neste quadro
static int PadButtons() { // XInput; sem ele (controle de PS4), as setas e o R3 que o jogo recebeu
    static DWORD (WINAPI* get)(DWORD, PadState*); static bool tried, on[4]; static DWORD scan;
    if (!tried) {
        tried = true; HMODULE m = nullptr;
        for (const char* n : {"xinput1_3.dll", "xinput1_4.dll", "xinput9_1_0.dll"}) if (!m) m = GetModuleHandleA(n); // a mesma que o GInput ja usa
        for (const char* n : {"xinput1_4.dll", "xinput1_3.dll", "xinput9_1_0.dll"}) if (!m) m = LoadLibraryA(n);
        if (m) get = reinterpret_cast<decltype(get)>(reinterpret_cast<void*>(GetProcAddress(m, "XInputGetState")));
    }
    int all = 0; bool any = padNow = false; DWORD t = GetTickCount(); bool look = !scan || t - scan >= 3000; if (look) scan = t ? t : 1; // procurar controle desligado e lento
    for (int i = 0; get && i < 4; i++) { PadState p = {}; if (!on[i] && !look) continue; on[i] = !get(i, &p); if (on[i]) { any = true; padNow |= PadInUse(p.buttons, p.lt, p.rt, p.stick); all |= p.buttons | (p.lt > 100 ? 0x10000 : 0) | (p.rt > 100 ? 0x20000 : 0); } }
    padOn = any; if (any) return all;
    const int16_t* g = (const int16_t*)0xB73458; if (GetAsyncKeyState('N') & 0x8000) return 0; // no teclado, N tambem chega ao jogo como seta esquerda
    for (int i = 0; i < 4; i++) if (g[8 + i]) all |= 1 << i;
    if (g[4]) all |= 0x100;
    if (g[19]) all |= 0x80;
    return all;
}
// Aviso de como tirar a bandana, com o botao do que o jogador esta usando. Se ele trocar com o aviso na tela, o aviso troca junto
static uint32_t tipDue; static bool tipSeen; static char tipShown[200];
static void Tip(bool again = false) {
    char b[200]; static const char* const arrow[] = {"CIMA", "BAIXO", "ESQUERDA", "DIREITA"}; int a = 0; while (a < 3 && !(cfg.pad >> a & 1)) a++;
    if (cfg.pad && (input.pad || !cfg.key)) snprintf(b, sizeof b, T("Segure a seta ~y~%s~w~ para tirar a bandana."), T(arrow[a])); else if (cfg.key) snprintf(b, sizeof b, T("Aperte ~y~%c~w~ para tirar a bandana."), cfg.key); else return;
    if (!again) Say("%s", b); else if (!ReplaceHelp(tipShown, b)) return;
    memcpy(tipShown, b, sizeof b);
}
static HoldKey padKey;
static bool PadHit(uint8_t* ped) { // so a pe: no carro a seta troca o radio
    DWORD pid = 0; GetWindowThreadProcessId(GetForegroundWindow(), &pid);
    bool front = pid == GetCurrentProcessId(); int b = front ? PadButtons() : 0; static DWORD at; static bool key; DWORD t = GetTickCount();
    if (front) { if (!at || t - at >= 40) { at = t ? t : 1; key = KeyInUse(); } if (input.Step(t, key, padNow, GameInUse((const int16_t*)0xB73458), padOn)) Tip(true); }
    return padKey.Step(GetTickCount(), cfg.pad && !InCar(ped) ? b : 0, cfg.pad);
}
static void Tick() {
    uint8_t* ped = FindPlayerPed(-1); uint32_t now = Mem<uint32_t>(GAME_MS); if (!ped) return;
    if (ped != lastPed || now < lastMs) { Forget(); tipDue = 0; tipSeen = false; lastPed = ped; Log("t=%u jogo novo ou save carregado", now); }
    if (now == lastMs) return; // pausa
    lastMs = now;
    bool playing = Mem<uint8_t>(0xB7CD98 + 0xDC) == 0 && Alive(ped), mission = IsOnMission() || Mem<uint8_t>(0xB5F851);
    int area = Mem<int>(AREA); if (!area && !Mem<uint8_t>((uintptr_t)ped + 0x2F) && !Mem<void*>(0x96A7D4)) door = Pos(ped); // no meio da porta, a posicao ainda e a da loja
    bool food = false; for (auto& f : FOOD) if (f.area == area) food = true;
    bool in_ = playing && food && !mission;
    static bool wasDoor; bool atDoor = Mem<void*>(0x96A7D4); if (atDoor && !wasDoor && !area && playing && !mission && !helper.left && heist.st == Heist::IDLE) LookForRoof(now, ped);
    wasDoor = atDoor;
    uint8_t* c = playing && food ? FindClerk() : nullptr; uint8_t* m = FindMate(ped); int me = PedRef(ped);

    if (in_ && helper.left) EndHelp(now); // entrou em outra loja antes de a ajuda acabar
    if (in_ && heist.st == Heist::IDLE) FindHelper(door);
    HeistInput in; in.ms = now; in.inside = c && !mission; in.x = door.x; in.y = door.y; in.pair = m != nullptr; in.dice = rand() % 100;
    if (!m || !in_) { in.alarmPlus = helper.model == G_BARBARA ? hcfg.barbaraAlarm : 0; in.callPlus = helper.model == G_BARBARA ? hcfg.barbaraCall : 0; in.payPct = helper.model == G_MILLIE ? hcfg.millie : 100; }
    if (c) in.alive = Alive(c); else in.alive = true;
    if (in.inside) {
        if (!askedAnim && GunIn(ped, false)) { askedAnim = true; Cmd(0x04ED).S("SHOP").Run(); }
        if (!askedSound && cfg.sound && GunIn(ped, false)) { askedSound = true; Cmd(0x03CF).I(3).I(1826).Run(); }
        in.canGive = askedAnim && Cmd(0x04EE).S("SHOP").Run();
        in.aiming = in.alive && GunIn(ped, true) && Cmd(0x0457).I(0).I(clerk).Run();
        in.shot = heist.st != Heist::IDLE && Cmd(0x02E0).I(me).Run();
    }
    int ev = heist.Step(in);
    if (ev) Log("t=%u eventos %d, estado %d, vez %d, total %d, com ela %d, estrelas %d", now, ev, heist.st, heist.round, heist.total, in.pair, StarsNow());
    if (ev & EV_ROBBED) Say(T("Esta lanchonete ja foi assaltada. O caixa volta a encher em ~y~%d %s~w~."), heist.cfg.again / 60000, heist.cfg.again == 60000 ? T("hora") : T("horas"));
    if (ev & EV_START) { mask.Start(); if (m) helper = Helper(); HelperStart(now); Say(T("~r~Assalto!~w~ Mantenha a mira no atendente. %s"), m ? T("Ela cobre voce, e o alarme demora mais.") : HelperText()); Cmd(0x0947).I(clerk).I(327).Out(0).Run(); }
    if (ev & EV_GIVE) ClerkGives(clerk, c);
    if (ev & EV_PAY) { Cmd(0x0109).I(0).I(heist.paid).Run(); if (cfg.sound) Cmd(0x097A).F(0).F(0).F(0).I(1054).Run(); }
    if (ev & EV_ALARM) { Vec p = c ? Pos(c) : Pos(ped); if (askedSound && Cmd(0x03D0).I(3).Run()) Cmd(0x097A).F(p.x).F(p.y).F(p.z).I(1155).Run(); Stars(cfg.stars); const char* w = helper.model ? HelperExit() : nullptr; if (w) Say(T("~r~O alarme tocou!~w~ ~g~$%d~w~ no bolso. Fuja: a ~g~%s~w~%s"), heist.total, HelperName(), w); else Say(T("~r~O alarme tocou!~w~ Dinheiro no bolso: ~g~$%d~w~. Fuja!"), heist.total); }
    else if ((ev & EV_DONE) && in.inside && !heist.alarm && heist.round < heist.cfg.rounds) Say(T("Voce tirou a mira do atendente e ele parou de entregar: ~g~$%d~w~. Saia antes que chamem a policia."), heist.total);
    else if ((ev & EV_DONE) && in.inside && !heist.alarm) Say(T("O caixa esta vazio: ~g~$%d~w~. Saia antes que chamem a policia."), heist.total);
    if (ev & EV_CALL) { Stars(cfg.starsCall); Say(T("O atendente ligou para a policia.")); }

    if ((ev & EV_LEFT) && cfg.masks && !tipSeen) tipDue = now + 2500; // uma vez por partida, depois de sair
    if (tipDue && helper.model && !(helper.up && helper.street && now - helper.street > 9000)) tipDue = now + 2500; // o aviso da ajuda vem antes
    if (tipDue && (int32_t)(now - tipDue) >= 0) { tipDue = 0; if (mask.on && !area) { tipSeen = true; Tip(); } }
    if ((ev & EV_LEFT) && helper.model) { helper.left = now ? now : 1; HelperBack(now); Log("t=%u saiu, %s ajuda", now, HelperName()); }
    if (in_ && heist.st != Heist::IDLE) HelperWatch(now);
    HelperTick(now, ped, playing, mission, StarsNow() || heist.callAt);
    if (heist.Active() && m && c) MateWorks(now, m, clerk); else if (aimAsk) MateStops();
    if (!in.inside && !food && (askedAnim || askedSound || askedGun)) Release();

    bool typed = KeyHit(), held = PadHit(ped); if ((typed || held) && playing && !mission && cfg.masks) { mask.Toggle(); if (mask.on) { tipSeen = true; Tip(); } Log("t=%u bandana %s pelo %s", now, mask.on ? "posta" : "tirada", held ? "controle" : "teclado"); }
    mask.Step(now, heist.st != Heist::IDLE || heist.callAt || area || StarsNow());
    if (cfg.masks && mask.on && playing && !mission && LoadMasks()) {
        PutOn(wearer[0], ped, me);
        if (m) PutOn(wearer[1], m, PedRef(m)); else if (wearer[1].ref >= 0 && !PedOf(wearer[1].ref)) wearer[1].ref = -1;
    } else for (Wearer& w : wearer) if (w.ref >= 0) TakeOff(w);
}

// Para a HeatSA: quem esta sob ordens daqui, ou -1: mirando no atendente, ou desde a saida ate terminar a ajuda na rua
extern "C" __declspec(dllexport) int __cdecl HeistOrders() { return aimAsk ? mate : helper.left && !helper.freed && !helper.mine ? helper.ref : -1; }

static uintptr_t prevGame;
static void __cdecl OnGame() { ((void (__cdecl*)())prevGame)(); Tick(); }
static uintptr_t Chain(uintptr_t at, void* to, const char* name) { // troca o destino de um CALL e guarda o anterior, para conviver com outros mods
    if (Mem<uint8_t>(at) != 0xE8) { Log("ERRO: %s (%08X) ja foi alterado por outro mod", name, (unsigned)at); return 0; }
    DWORD old; if (!VirtualProtect((void*)at, 5, PAGE_EXECUTE_READWRITE, &old)) { Log("ERRO: VirtualProtect em %s", name); return 0; }
    uintptr_t prev = at + 5 + Mem<int32_t>(at + 1); Mem<int32_t>(at + 1) = (int32_t)((uintptr_t)to - at - 5);
    VirtualProtect((void*)at, 5, old, &old); FlushInstructionCache(GetCurrentProcess(), (void*)at, 5);
    Log("ok: %s (anterior %08X)", name, (unsigned)prev); return prev;
}
static __attribute__((noinline)) void Install() { prevGame = Chain(0x53E981, (void*)OnGame, "logica"); }

static int I(const char* s, const char* k, int d, int lo, int hi) { int v = GetPrivateProfileIntA(s, k, d, iniPath); return v < lo ? lo : v > hi ? hi : v; }
static void LoadConfig() {
    char tongue[8]; GetPrivateProfileStringA("Geral", "Idioma", "AUTO", tongue, sizeof tongue, iniPath); lang = ParseLang(tongue, GetUserDefaultUILanguage() & 0x3FF); Log("idioma: %s (Idioma = %s)", lang == LANG_PT ? "portugues" : lang == LANG_ES ? "espanhol" : "ingles", tongue);
    HeistConfig& h = heist.cfg;
    cfg.on = I("Geral", "Ligado", 1, 0, 1); cfg.sound = I("Geral", "Som", 1, 0, 1); cfg.girl = I("Geral", "NamoradaParticipa", 1, 0, 1);
    h.rounds = I("Assalto", "Vezes", 3, 1, 10); h.minPay = I("Assalto", "DinheiroMinimo", 80, 0, 100000); h.maxPay = I("Assalto", "DinheiroMaximo", 200, h.minPay, 100000);
    h.alarmAlone = I("Assalto", "SegundosAlarmeSozinho", 10, 1, 600) * 1000; h.alarmPair = I("Assalto", "SegundosAlarmeComEla", 18, 1, 600) * 1000;
    h.callAfter = I("Assalto", "SegundosParaLigar", 8, 0, 600) * 1000; h.again = I("Assalto", "HorasParaAssaltarDeNovo", 24, 0, 720) * 60000;
    cfg.stars = I("Assalto", "EstrelasDoAlarme", 2, 0, 6); cfg.starsCall = I("Assalto", "EstrelasDaLigacao", 1, 0, 6);
    cfg.masks = I("Bandana", "Ligada", 1, 0, 1); mask.wait = I("Bandana", "SegundosParaTirar", 10, 0, 600) * 1000;
    hcfg.on = I("Habilidades", "Ligadas", 1, 0, 1); hcfg.barbaraAlarm = I("Habilidades", "BarbaraSegundosAlarme", 10, 0, 600) * 1000; hcfg.barbaraCall = I("Habilidades", "BarbaraSegundosLigacao", 20, 0, 600) * 1000;
    hcfg.millie = I("Habilidades", "MilliePorcentoDinheiro", 150, 100, 1000); hcfg.car = I("Habilidades", "MichelleModeloDoCarro", 560, 400, 611); hcfg.armour = I("Habilidades", "KatieColete", 50, 0, 100);
    hcfg.cover = I("Habilidades", "SegundosDeAjuda", 40, 5, 600) * 1000; hcfg.denise = I("Habilidades", "DeniseAlcance", 30, 5, 100); hcfg.helena = I("Habilidades", "HelenaAlcance", 50, 5, 150);
    hcfg.roof = I("Habilidades", "HelenaNoTelhado", 1, 0, 1); hcfg.far_ = I("Habilidades", "HelenaDesceLonge", 120, 40, 150); hcfg.shots = I("Habilidades", "HelenaBalas", 40, 1, 999);
    char v[16]; static const struct { const char* n; int b; } arrows[] = {{"NAO", 0}, {"CIMA", 1}, {"BAIXO", 2}, {"ESQUERDA", 4}, {"DIREITA", 8}, {"NO", 0}, {"UP", 1}, {"DOWN", 2}, {"LEFT", 4}, {"RIGHT", 8}, {"ARRIBA", 1}, {"ABAJO", 2}, {"IZQUIERDA", 4}, {"DERECHA", 8}};
    GetPrivateProfileStringA("Bandana", "SegurarNoControle", "ESQUERDA", v, sizeof v, iniPath); for (auto& a : arrows) if (!lstrcmpiA(v, a.n)) cfg.pad = a.b;
    const char* const who[2] = {"CorDoCJ", "CorDela"};
    for (int i = 0; i < 2; i++) { GetPrivateProfileStringA("Bandana", who[i], "PRETA", v, sizeof v, iniPath); for (int k = 0; k < 4; k++) for (const char* c : COLOR_NAMES[k]) if (!lstrcmpiA(v, c)) maskColor[i] = k; }
    GetPrivateProfileStringA("Bandana", "Tecla", "B", v, sizeof v, iniPath); if (v[0] >= 'a' && v[0] <= 'z') v[0] -= 32;
    cfg.key = !v[1] && ((v[0] >= 'A' && v[0] <= 'Z') || (v[0] >= '0' && v[0] <= '9')) ? v[0] : 0;
}
extern "C" BOOL WINAPI DllMain(HINSTANCE h, DWORD why, LPVOID) {
    if (why != DLL_PROCESS_ATTACH) return TRUE;
    char p[MAX_PATH]; GetModuleFileNameA(h, p, MAX_PATH - 4); char* dot = strrchr(p, '.'); if (dot) *dot = 0;
    snprintf(iniPath, MAX_PATH, "%s.ini", p); snprintf(logPath, MAX_PATH, "%s.log", p);
    char last[MAX_PATH + 16]; snprintf(last, sizeof last, "%s.anterior.log", p); MoveFileExA(logPath, last, MOVEFILE_REPLACE_EXISTING);
    Log(MOD_NAME " v1.0");
    if (GetModuleHandleA(nullptr) != (HMODULE)0x400000 || (Mem<uint32_t>(0x82457C) != 0x94BF && Mem<uint32_t>(0x8245BC) != 0x94BF)) { Log("ERRO: este mod precisa do GTA SA 1.0 US"); return TRUE; }
    LoadConfig(); if (!cfg.on) { Log("desligado no ini"); return TRUE; }
    srand(GetTickCount()); Install(); return TRUE;
}
