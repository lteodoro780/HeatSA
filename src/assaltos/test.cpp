#include "logic.h"
#include "texts.h"
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <string>
#define OK(c) do { n++; if (!(c)) { printf("FALHOU linha %d: %s\n", __LINE__, #c); bad++; } } while (0)
static int n, bad; static Heist h; static HeistInput in; static int all, pays; static uint32_t alarmAt, doneAt, callAt0;
static int Go(int ms) { int e = 0; for (int i = 0; i < ms; i += 20) { in.ms += 20; int v = h.Step(in); e |= v; if (v & EV_PAY) pays++; if (v & EV_ALARM) alarmAt = in.ms; if (v & EV_DONE) doneAt = in.ms; if (v & EV_CALL) callAt0 = in.ms; } all |= e; return e; }
static void New() { h.Reset(); in = HeistInput(); in.ms = 5000; in.inside = in.alive = true; in.dice = 50; in.x = 100; in.y = 100; all = pays = 0; }
int main() {
    New(); OK(!Go(20000)); in.aiming = true; OK(!Go(200)); OK(Go(200) & EV_START); uint32_t s = h.start;      // so entrar nao e assalto
    Go(30000); OK(pays == 3 && h.st == Heist::OVER); OK(alarmAt - s >= 10000 && alarmAt - s < 10100);          // sozinho: alarme antes da terceira
    OK(h.total == 3 * (80 + 120 * 50 / 99)); in.inside = false; OK(Go(100) & EV_LEFT); OK(!(Go(20000) & EV_CALL)); // com alarme, ninguem liga depois
    in.inside = true; OK(Go(2000) & EV_ROBBED); OK(!(all = Go(5000))); OK(h.st == Heist::IDLE);                // ja assaltada, avisa uma vez
    in.inside = false; Go(100); in.x = 500; in.inside = true; OK(Go(1000) & EV_START);                         // outra loja pode
    New(); in.aiming = in.pair = true; Go(400); s = h.start; Go(16000); OK(pays == 3 && h.st == Heist::OVER && !h.alarm); OK(doneAt - s < 18000); // com ela da tempo das tres
    in.aiming = false; in.inside = false; uint32_t out = in.ms; int e = Go(7000); OK((e & EV_LEFT) && !(e & (EV_CALL | EV_DONE))); OK(Go(2000) & EV_CALL); OK(callAt0 - out >= 8000 && callAt0 - out < 8100);
    in.ms += 24 * 60000; in.inside = in.aiming = true; OK(Go(1000) & EV_START);                                // um dia depois
    New(); in.aiming = true; Go(400); in.shot = true; OK(Go(20) & EV_ALARM); in.shot = false; OK(!(Go(15000) & EV_ALARM)); // o alarme toca uma vez so
    New(); in.aiming = true; Go(3000); in.alive = false; e = Go(20); OK((e & EV_ALARM) && (e & EV_DONE)); OK(!(Go(9000) & (EV_PAY | EV_ALARM)));
    New(); in.aiming = true; Go(400); in.aiming = false; Go(7900); OK(h.st == Heist::SQUEEZE); Go(200); OK(h.st == Heist::OVER && !pays && !h.alarm); // abaixou a arma
    New(); in.aiming = true; Go(400); in.inside = false; e = Go(100); OK((e & EV_LEFT) && (e & EV_DONE)); OK(Go(9000) & EV_CALL);
    New(); in.canGive = false; in.aiming = true; OK(!(Go(9000) & (EV_GIVE | EV_PAY))); in.canGive = true; OK(Go(100) & EV_GIVE); // espera a animacao carregar
    New(); in.aiming = true; Go(1700); OK(h.st == Heist::GIVING); in.aiming = false; Go(3700); OK(pays == 1);  // quem ja estava entregando termina
    New(); in.aiming = true; for (int i = 0; i < 60; i++) { in.x = 1000 + i * 100.f; in.inside = false; Go(40); in.inside = true; OK(Go(400) & EV_START); } OK(h.nShops == 40);
    New(); in.dice = 0; in.aiming = true; Go(5000); OK(h.total == 80); New(); in.dice = 99; in.aiming = true; Go(5000); OK(h.total == 200);
    MaskRule m; m.Start(); for (uint32_t t = 0; t < 60000; t += 20) m.Step(t, true); OK(m.on); for (uint32_t t = 60000; t < 69000; t += 20) m.Step(t, false); OK(m.on); m.Step(69500, true); for (uint32_t t = 70000; t < 79900; t += 20) m.Step(t, false); OK(m.on);
    for (uint32_t t = 79900; t < 80100; t += 20) m.Step(t, false);
    OK(!m.on);
    m.Toggle(); for (uint32_t t = 0; t < 90000; t += 20) m.Step(t, false); OK(m.on); m.Start(); OK(m.byHand); m.Toggle(); OK(!m.on);
    New(); in.aiming = in.pair = true; Go(400); s = h.start; Go(30000); OK(pays == 3 && h.alarm); OK(alarmAt - s >= 18000 && alarmAt - s < 18100); in.inside = false; OK(!(Go(20000) & EV_CALL)); // ficou la dentro depois do caixa vazio: o alarme toca
    New(); in.aiming = true; in.alarmPlus = 10000; Go(400); s = h.start; Go(19000); OK(pays == 3 && !h.alarm); in.callPlus = 20000; in.inside = false; out = in.ms; Go(27000); OK(!(all & EV_CALL)); Go(1500); OK(callAt0 - out >= 28000); // Barbara
    New(); in.aiming = true; in.dice = 99; in.payPct = 150; Go(5000); OK(h.total == 300);                     // Millie
    HoldKey k; int hits = 0; for (uint32_t t = 0; t < 2000; t += 20) hits += k.Step(t, 4, 4); OK(hits == 1); k.Step(2000, 0, 4); for (uint32_t t = 2020; t < 2500; t += 20) hits += k.Step(t, 4, 4); OK(hits == 1); // toque curto nao vale
    k.Step(2500, 0, 4); for (uint32_t t = 2520; t < 5000; t += 20) hits += k.Step(t, t < 2700 ? 0x84 : 4, 4); OK(hits == 1); k.Step(5000, 0, 4); for (uint32_t t = 5020; t < 6000; t += 20) hits += k.Step(t, 4, 4); OK(hits == 2); // com R3 e outro atalho
    auto marks = [](const char* s) { std::string r; for (; *s; s++) if (*s == '%') r += s[1]; return r; }; // os mesmos %s e %d, e cabem no aviso
    for (auto& t : TEXTS) for (int l = 0; l < LANGS; l++) { OK(t[l][0] && marks(t[l]) == marks(t[0]) && strlen(t[l]) < 150); for (const char* p = t[l]; *p; p++) if ((unsigned char)*p > 126) OK(!"acento"); lang = l; OK(!strcmp(T(t[0]), t[l])); }
    for (auto& t : TEXTS) if (strstr(t[0], "Assalto!")) for (auto& x : TEXTS) for (int l = 0; l < LANGS; l++) OK(strlen(t[l]) + strlen(x[l]) < 199);
    OK(ParseLang("EN", 0x16) == LANG_EN && ParseLang("es", 9) == LANG_ES && ParseLang("AUTO", 0x16) == LANG_PT && ParseLang("AUTO", 0x0A) == LANG_ES && ParseLang("AUTO", 7) == LANG_EN && ParseLang("", 9) == LANG_EN);
    printf("%d de %d testes passaram\n", n - bad, n); return bad != 0;
}
