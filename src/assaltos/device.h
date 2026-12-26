// O que esta em uso agora: teclado ou controle. O mesmo arquivo serve a HeatSA e ao mod de assaltos, para os dois mostrarem o mesmo.
// Vale o ultimo aparelho usado; com os dois ao mesmo tempo, fica como estava.
#pragma once
#include <cstdint>
#include <cstring>

struct Device {
    bool pad = false, init = false; uint32_t keyAt = 0; bool keyed = false;
    // key: tecla ou clique; padOn: botao ou analogico pelo XInput; game: o jogo recebeu um comando; there: ha controle no XInput.
    // Controle de PS4 nao aparece no XInput: e ele quando o jogo recebe comando sem nenhuma tecla ha 300 ms. Devolve true quando troca
    bool Step(uint32_t ms, bool key, bool padOn, bool game, bool there) {
        if (key) { keyAt = ms; keyed = true; }
        if (keyed && ms - keyAt > 300) keyed = false;
        if (!there && game && !keyed) padOn = true;
        bool was = pad;
        if (!init) { init = true; pad = there; was = pad; }
        if (key != padOn) pad = padOn;
        return pad != was;
    }
};
// Analogico alem da metade: um controle gasto, parado, nao conta como uso
inline bool PadInUse(unsigned buttons, int lt, int rt, const int16_t* stick) {
    if (buttons || lt > 100 || rt > 100) return true;
    for (int i = 0; i < 4; i++) if (stick[i] > 16000 || stick[i] < -16000) return true;
    return false;
}
// CControllerState (0xB73458), sem os campos da roda do mouse (5 e 7: trocar de arma)
inline bool GameInUse(const int16_t* g) { for (int i = 0; i < 20; i++) if (g[i] && i != 5 && i != 7 && i != 12 && i != 13) return true; return false; }

#ifdef _WIN32
// Chamar so com a janela do jogo na frente. Ficam de fora os codigos que o Windows usa para botoes de controle, as teclas de midia e
// as de programas de gravar a tela: F1 a F24, Print Screen, Alt, Windows e Pause
static bool KeyInUse() {
    for (int k = 1; k < 0xE0; k++) {
        if (k == 3 || k == 7 || k == 0x12 || k == 0x13 || k == 0x2C || (k >= 0x5B && k <= 0x5F) || (k >= 0x70 && k <= 0x8F) || k == 0x91 || (k >= 0xA4 && k <= 0xB7) || (k >= 0xC1 && k <= 0xDA)) continue;
        if (GetAsyncKeyState(k) & 0x8000) return true;
    }
    return false;
}
// Troca o texto do aviso que ainda esta na tela, sem tocar o som nem recomecar o tempo. was: como ele foi mostrado
static bool ReplaceHelp(const char* was, const char* now) {
    char* text = (char*)0xBAA7A0; if (!*(int*)0xBAA474 || !was[0] || strcmp(text, was) || strlen(now) > 399) return false; // ja saiu, ou e de outro mod
    for (uintptr_t at : {0xBAA7A0u, 0xBAA480u, 0xBAA610u}) { memset((char*)at, 0, 400); memcpy((char*)at, now, strlen(now)); }
    return true;
}
#endif
