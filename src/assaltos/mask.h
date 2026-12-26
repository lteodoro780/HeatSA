// Bandana de rosto do proprio jogo (models\player.img), presa a cabeca pelo lugar que o jogo reserva para os oculos de visao noturna
#pragma once
struct Mesh { int nv = 0, nt = 0; Vec v[400], n[400]; float uv[400][2]; uint16_t t[600][3]; };
static Mesh mesh; static uint8_t* cloth[2][2]; // [cor: CJ, namorada][tamanho] -> RpGeometry
static const char* const COLORS[4][2] = {{"PRETA", "bandblack3.txd"}, {"VERMELHA", "bandred3.txd"}, {"AZUL", "bandblue3.txd"}, {"VERDE", "bandgang3.txd"}};
static const char* const COLOR_NAMES[4][3] = {{"PRETA", "BLACK", "NEGRA"}, {"VERMELHA", "RED", "ROJA"}, {"AZUL", "BLUE", "AZUL"}, {"VERDE", "GREEN", "VERDE"}};
static int maskColor[2]; static int maskState; // 0 ainda nao carregou, 1 pronta, -1 falhou
static const float EYES_Y = 0.084f; // CPed::Render poe os oculos 8,4 cm a frente do osso da cabeca
static const float FIT[2][3] = {{1.f, 1.f, 0.f}, {1.18f, 1.02f, .006f}}; // largura, profundidade, para a frente: no CJ ja serve; nas seis namoradas o rosto e mais largo

struct Rd { const uint8_t* b; uint32_t n; uint32_t U(uint32_t o) const { uint32_t v = 0; if (o + 4 <= n) memcpy(&v, b + o, 4); return v; } };
// Le a primeira malha do arquivo e passa os pontos para o espaco do osso 5 (cabeca)
struct DffReader {
    Rd r; int bones = 0, head = -1; bool geo = false, done = false; const uint8_t *vp = nullptr, *np = nullptr;
    void Walk(uint32_t o, uint32_t end, uint32_t parent) {
        while (!done && o + 12 <= end) {
            uint32_t t = r.U(o), s = r.U(o + 4), q = o + 12; if (!t || s > end || q + s > end) return;
            if (t == 0x11E && s > 20 && head < 0) { // esqueleto: em que posicao esta o osso 5
                bones = (int)r.U(q + 8); for (int i = 0; i < bones && 20 + 12 * i + 12 <= (int)s; i++) if (r.U(q + 20 + 12 * i) == 5) head = i;
            } else if (t == 1 && parent == 0xF && !geo) {
                uint32_t f = r.U(q), x = q + 16; int nt = (int)r.U(q + 4), nv = (int)r.U(q + 8), sets = (f >> 16) & 255; if (!sets) sets = f & 0x80 ? 2 : f & 4 ? 1 : 0;
                if (nv < 3 || nv > 400 || nt < 1 || nt > 600 || !sets || !(f & 0x10)) { done = true; return; }
                if (f & 8) x += 4 * nv;
                uint32_t uv = x; x += 8u * nv * sets; uint32_t tr = x; x += 8u * nt + 24; if (x + 24u * nv > q + s) { done = true; return; }
                memcpy(mesh.uv, r.b + uv, 8 * nv);
                for (int i = 0; i < nt; i++) { uint16_t k[4]; memcpy(k, r.b + tr + 8 * i, 8); mesh.t[i][0] = k[1]; mesh.t[i][1] = k[0]; mesh.t[i][2] = k[3]; if (k[0] >= nv || k[1] >= nv || k[3] >= nv) { done = true; return; } }
                vp = r.b + x; np = vp + 12 * nv; mesh.nv = nv; mesh.nt = nt; geo = true;
            } else if (t == 0x116 && geo) {
                int nb = r.b[q], used = r.b[q + 1]; uint32_t m = q + 4 + used + 20u * mesh.nv + 64u * head; done = true;
                if (head < 0 || head >= nb || m + 64 > q + s) return;
                float a[16]; memcpy(a, r.b + m, 64);
                for (int i = 0; i < mesh.nv; i++) {
                    Vec v, n; memcpy(&v, vp + 12 * i, 12); memcpy(&n, np + 12 * i, 12);
                    mesh.v[i] = {v.x * a[0] + v.y * a[4] + v.z * a[8] + a[12], v.x * a[1] + v.y * a[5] + v.z * a[9] + a[13], v.x * a[2] + v.y * a[6] + v.z * a[10] + a[14]};
                    mesh.n[i] = {n.x * a[0] + n.y * a[4] + n.z * a[8], n.x * a[1] + n.y * a[5] + n.z * a[9], n.x * a[2] + n.y * a[6] + n.z * a[10]};
                }
                ok = true; return;
            }
            if (t == 0x10 || t == 0x1A || t == 0xF || t == 3 || t == 0xE) Walk(q, q + s, t);
            o = q + s;
        }
    }
    bool ok = false;
};
static uint8_t* FromImg(FILE* f, const char* name, uint32_t& size) { // o chamador libera
    uint32_t n = 0; char e[32]; fseek(f, 4, SEEK_SET); if (fread(&n, 4, 1, f) != 1 || n > 20000) return nullptr;
    for (uint32_t i = 0; i < n && fread(e, 32, 1, f) == 1; i++) {
        e[31] = 0; if (lstrcmpiA(e + 8, name)) continue;
        uint32_t at; uint16_t len; memcpy(&at, e, 4); memcpy(&len, e + 4, 2); size = len * 2048u; uint8_t* b = (uint8_t*)malloc(size); if (!b) return nullptr;
        fseek(f, (long)(at * 2048u), SEEK_SET); if (fread(b, 1, size, f) == size) return b;
        free(b); return nullptr;
    }
    return nullptr;
}
typedef uint8_t* (__cdecl* NewFn)();
static uint8_t* LoadTexture(uint8_t* b, uint32_t size) {
    struct { uint8_t* p; uint32_t n; } mem = {b, size};
    void* s = ((void* (__cdecl*)(int, int, const void*))0x7ECEF0)(3, 1, &mem); if (!s) return nullptr; // memoria, leitura
    uint8_t *dict = nullptr, *tex = nullptr;
    if (((int (__cdecl*)(void*, uint32_t, uint32_t*, uint32_t*))0x7ED2D0)(s, 0x16, nullptr, nullptr)) dict = ((uint8_t* (__cdecl*)(void*))0x804C30)(s);
    ((int (__cdecl*)(void*, void*))0x7ECE20)(s, nullptr);
    if (dict) tex = ((uint8_t* (__cdecl*)(void*))0x734940)(dict); // o dicionario fica na memoria enquanto o jogo estiver aberto
    return tex;
}
static uint8_t* MakeGeometry(uint8_t* tex, const float* fit) {
    uint8_t* mat = ((NewFn)0x74D990)(); if (!mat) return nullptr;
    ((void* (__cdecl*)(void*, void*))0x74DBC0)(mat, tex);
    uint8_t* g = ((uint8_t* (__cdecl*)(int, int, uint32_t))0x74CA90)(mesh.nv, mesh.nt, 0x36); if (!g) return nullptr; // posicao, textura, normais e luz: igual ao arquivo
    uintptr_t a = (uintptr_t)g; uint8_t* mt = Mem<uint8_t*>(a + 0x5C); Vec* v = Mem<Vec*>((uintptr_t)mt + 0x14); Vec* n = Mem<Vec*>((uintptr_t)mt + 0x18); float* uv = Mem<float*>(a + 0x34);
    if (!v || !n || !uv) return nullptr;
    for (int i = 0; i < mesh.nv; i++) { v[i] = {mesh.v[i].x, mesh.v[i].y * fit[1] + fit[2] - EYES_Y, mesh.v[i].z * fit[0]}; n[i] = mesh.n[i]; uv[2 * i] = mesh.uv[i][0]; uv[2 * i + 1] = mesh.uv[i][1]; }
    for (int i = 0; i < mesh.nt; i++) {
        uint8_t* t = Mem<uint8_t*>(a + 0x2C) + 8 * i;
        ((void* (__cdecl*)(void*, void*, uint16_t, uint16_t, uint16_t))0x74C690)(g, t, mesh.t[i][0], mesh.t[i][1], mesh.t[i][2]);
        ((void* (__cdecl*)(void*, void*, void*))0x74C6C0)(g, t, mat);
    }
    ((void* (__cdecl*)(void*, float*))0x74C200)(mt, (float*)(mt + 4)); // esfera em volta
    if (!((void* (__cdecl*)(void*))0x74C800)(g)) return nullptr;
    return g;
}
static bool LoadMasks() {
    if (maskState) return maskState > 0;
    maskState = -1; char p[MAX_PATH + 24], exe[MAX_PATH]; GetModuleFileNameA(nullptr, exe, MAX_PATH - 1); if (char* bar = strrchr(exe, '\\')) *bar = 0;
    snprintf(p, sizeof p, "%s\\models\\player.img", exe); FILE* f = fopen(p, "rb"); if (!f) { Log("ERRO: nao abriu %s", p); return false; }
    uint32_t n = 0; uint8_t* b = FromImg(f, "bandmask.dff", n); bool ok = false;
    if (b) { DffReader d; d.r = {b, n}; d.Walk(0, n, 0); ok = d.ok; free(b); }
    if (!ok) { Log("ERRO: bandmask.dff nao serviu"); fclose(f); return false; }
    uint8_t* tex[2] = {};
    for (int c = 0; c < 2; c++) {
        if (c && maskColor[1] == maskColor[0]) { tex[1] = tex[0]; break; }
        if ((b = FromImg(f, COLORS[maskColor[c]][1], n))) { tex[c] = LoadTexture(b, n); free(b); }
        if (!tex[c]) { Log("ERRO: textura %s", COLORS[maskColor[c]][1]); fclose(f); return false; }
    }
    fclose(f);
    for (int c = 0; c < 2; c++) for (int z = 0; z < 2; z++) if (!(cloth[c][z] = MakeGeometry(tex[c], FIT[z]))) { Log("ERRO: malha da bandana"); return false; }
    maskState = 1; Log("ok: bandana carregada, %d pontos e %d triangulos", mesh.nv, mesh.nt); return true;
}

// Quem esta usando. [ped+0x4FC] e o objeto preso ao rosto e [ped+0x500] aponta para o aviso de "ligado", que aqui e nosso
struct Wearer { int ref = -1; int model = -1; uint8_t flag = 0; };
static Wearer wearer[2]; // 0 = jogador, 1 = parceira
static bool Ours(uint8_t* c, const Wearer& w) { return Mem<uint8_t*>((uintptr_t)c + 0x500) == &w.flag && Mem<void*>((uintptr_t)c + 0x4FC); }
static void TakeOff(Wearer& w) {
    uint8_t* c = PedOf(w.ref); if (c && Ours(c, w)) { ((void (__thiscall*)(void*))0x5DF170)(c); Log("bandana fora: modelo %d", w.model); }
    w.ref = w.model = -1;
}
static bool AlreadyCovered(uint8_t* c) { // a bandana ou a balaclava comprada na loja, na roupa do CJ
    uint8_t* d = ModelOf(c) == 0 ? Mem<uint8_t*>((uintptr_t)c + 0x480) : nullptr; uint32_t* look = d ? Mem<uint32_t*>((uintptr_t)d + 4) : nullptr; if (!look) return false;
    auto Key = (uint32_t (__cdecl*)(const char*))0x53CF30;
    return look[7] == Key("bandmask") || ((bool (__thiscall*)(void*))0x5A7950)(look);
}
static void PutOn(Wearer& w, uint8_t* c, int ref) {
    int model = ModelOf(c);
    if (w.ref >= 0 && (w.ref != ref || w.model != model)) TakeOff(w); // trocou de corpo ou de personagem
    if (Mem<void*>((uintptr_t)c + 0x4FC) || !Mem<void*>((uintptr_t)c + 0x18)) return; // ja tem algo no rosto, ou ainda sem corpo
    if (AlreadyCovered(c)) return;
    bool girl = model >= 190 && model <= 195; uint8_t* g = cloth[girl][model != 0]; uint8_t* info = Mem<uint8_t*>(0xA9B0C8 + 4 * model); if (!g || !info) return;
    uint8_t *clump = ((NewFn)0x74A290)(), *frame = ((NewFn)0x7F0410)(), *atom = ((NewFn)0x749C50)(); if (!clump || !frame || !atom) { Log("ERRO: sem memoria para a bandana"); return; }
    Mem<uint8_t*>((uintptr_t)clump + 4) = frame;
    ((void* (__cdecl*)(void*, void*))0x74BF20)(atom, frame); ((void* (__cdecl*)(void*, void*, uint32_t))0x749D40)(atom, g, 0); ((void* (__cdecl*)(void*, void*))0x74A490)(clump, atom);
    ((void (__cdecl*)(void*, void*))0x733750)(clump, info); ((void (__thiscall*)(void*))0x4C4BA0)(info); // o jogo desconta este uso ao tirar
    w.ref = ref; w.model = model; w.flag = 1; Mem<uint8_t*>((uintptr_t)c + 0x4FC) = clump; Mem<uint8_t*>((uintptr_t)c + 0x500) = &w.flag;
    Log("bandana no rosto: modelo %d", model);
}
