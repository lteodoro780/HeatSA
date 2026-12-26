// Regras do assalto, sem nada do jogo: test.cpp confere tudo isto no computador
#pragma once
#include <cstdint>

struct HeistConfig {
    int rounds = 3, minPay = 80, maxPay = 200;   // punhados de dinheiro, e quanto vale cada um
    int alarmAlone = 10000, alarmPair = 18000;   // ms ate o atendente alcancar o alarme
    int callAfter = 8000;                        // saiu sem alarme: o atendente liga para a policia
    int again = 24 * 60000;                      // 24 horas do jogo
    int aim = 300, squeeze = 1200, give = 3800, payAt = 2600, bored = 8000;
};
enum { EV_START = 1, EV_GIVE = 2, EV_PAY = 4, EV_ALARM = 8, EV_CALL = 16, EV_DONE = 32, EV_LEFT = 64, EV_ROBBED = 128 };

struct HeistInput {
    uint32_t ms = 0;
    bool inside = false;   // numa lanchonete com atendente
    bool alive = false;    // o atendente esta vivo
    bool aiming = false;   // arma de fogo apontada para ele
    bool shot = false;     // tiro disparado la dentro
    bool pair = false;     // a namorada esta junto, no mesmo lugar
    bool canGive = true;   // a animacao ja carregou
    float x = 0, y = 0;    // a porta da rua, que diz qual loja e
    int dice = 0;          // 0 a 99
    int alarmPlus = 0, callPlus = 0, payPct = 100; // ajuda de quem ficou la fora
};

struct Heist {
    enum St { IDLE, SQUEEZE, GIVING, OVER };
    HeistConfig cfg; St st = IDLE; int round = 0, total = 0, paid = 0; bool alarm = false, wasIn = false, told = false;
    uint32_t start = 0, t = 0, aimT = 0, last = 0, lostAim = 0, callAt = 0; bool gave = false;
    struct Shop { float x, y; uint32_t at; }; Shop shops[40]; int nShops = 0; float sx = 0, sy = 0;

    void Reset() { HeistConfig c = cfg; *this = Heist(); cfg = c; }
    bool Active() const { return st == SQUEEZE || st == GIVING; }
    static bool Near(float ax, float ay, float bx, float by) { return (ax - bx) * (ax - bx) + (ay - by) * (ay - by) < 30.f * 30.f; }
    bool Robbed(float x, float y, uint32_t ms) const {
        for (int i = 0; i < nShops; i++) if (Near(shops[i].x, shops[i].y, x, y) && ms - shops[i].at < (uint32_t)cfg.again) return true;
        return false;
    }
    void Mark(float x, float y, uint32_t ms) {
        int k = -1, old = 0;
        for (int i = 0; i < nShops; i++) { if (Near(shops[i].x, shops[i].y, x, y)) k = i; if (shops[i].at < shops[old].at) old = i; }
        if (k < 0) k = nShops < 40 ? nShops++ : old;
        shops[k] = {x, y, ms};
    }
    int Limit(bool pair) const { return pair ? cfg.alarmPair : cfg.alarmAlone; }

    int Step(const HeistInput& in) {
        int ev = 0; uint32_t dt = last && in.ms > last ? in.ms - last : 0; if (dt > 200) dt = 200; last = in.ms;
        if (callAt && (int32_t)(in.ms - callAt) >= 0) { callAt = 0; ev |= EV_CALL; }
        if (!in.inside) {
            if (wasIn) {
                if (st != IDLE) {
                    ev |= EV_LEFT; if (Active()) ev |= EV_DONE;
                    if (!alarm && in.alive) callAt = in.ms + cfg.callAfter + in.callPlus;
                }
                st = IDLE; round = 0; alarm = told = gave = false; t = aimT = lostAim = 0;
            }
            wasIn = false; return ev;
        }
        if (!wasIn) { total = 0; wasIn = true; }
        if (st == IDLE) {
            aimT = in.aiming && in.alive ? aimT + dt : 0;
            if (aimT < (uint32_t)cfg.aim) return ev;
            if (Robbed(in.x, in.y, in.ms)) { if (!told) { told = true; ev |= EV_ROBBED; } return ev; }
            st = SQUEEZE; start = in.ms; t = lostAim = 0; round = total = 0; alarm = gave = false; sx = in.x; sy = in.y; Mark(sx, sy, in.ms); callAt = 0;
            return ev | EV_START;
        }
        if (!alarm && (in.shot || !in.alive || (st != IDLE && in.ms - start >= (uint32_t)(Limit(in.pair) + in.alarmPlus)))) { alarm = true; ev |= EV_ALARM; }
        if (!Active()) return ev;
        if (!in.alive) { st = OVER; return ev | EV_DONE; }
        if (st == SQUEEZE) {
            if (in.aiming) { t += dt; lostAim = 0; } else if ((lostAim += dt) >= (uint32_t)cfg.bored) { st = OVER; return ev | EV_DONE; }
            if (t >= (uint32_t)cfg.squeeze && in.canGive) { st = GIVING; t = 0; gave = false; ev |= EV_GIVE; }
        } else {
            t += dt;
            if (!gave && t >= (uint32_t)cfg.payAt) { gave = true; paid = cfg.minPay + (cfg.maxPay - cfg.minPay) * in.dice / 99; paid = paid * in.payPct / 100; total += paid; ev |= EV_PAY; }
            if (t >= (uint32_t)cfg.give) { t = lostAim = 0; if (++round >= cfg.rounds) { st = OVER; ev |= EV_DONE; } else st = SQUEEZE; }
        }
        return ev;
    }
};

// Quando a bandana sai sozinha: assalto terminado, na rua, sem estrelas por um tempo
struct MaskRule {
    bool on = false, byHand = false; uint32_t calm = 0; int wait = 10000;
    void Reset() { on = byHand = false; calm = 0; }
    void Toggle() { on = !on; byHand = on; calm = 0; }
    void Start() { if (!on) byHand = false; on = true; calm = 0; }
    void Step(uint32_t ms, bool busy) { // busy: la dentro, com estrelas ou com a ligacao a caminho
        if (!on || byHand || busy) { calm = 0; return; }
        if (!calm) calm = ms ? ms : 1; else if (ms - calm >= (uint32_t)wait) Reset();
    }
};

// Botao segurado no controle: vale uma vez, depois de um tempo, e so se nenhum outro estiver apertado junto
struct HoldKey {
    uint32_t at = 0; bool spoiled = false; int wait = 600;
    bool Step(uint32_t ms, int buttons, int want) {
        if (!want || !(buttons & want)) { at = 0; spoiled = false; return false; }
        if (buttons & ~want) spoiled = true; // junto com R3 e atalho da HeatSA
        if (spoiled) return false;
        if (!at) { at = ms ? ms : 1; return false; }
        if (ms - at < (uint32_t)wait) return false;
        spoiled = true; return true;
    }
};
