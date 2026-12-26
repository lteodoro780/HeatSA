// Regras do HeatSA, sem dependencia do jogo (testavel fora dele).
#pragma once
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <cstring>

struct Config {
    int   enabled = 1;
    int   useZone = 1, useCar = 1, useLook = 1, usePartner = 1; // liga e desliga cada parte
    float half[3]  = {250.f, 400.f, 600.f};   // metade do lado do quadrado: 1-2, 3-4, 5-6 estrelas
    int   hours[3] = {6, 24, 48};            // horas do jogo
    int   carHours = 24;
    float sightRange = 35.f;
    float secCar = 3.f, secZone = 6.f, secForget = 8.f; // pistas juntas somam
    float clueSec[3]   = {6.f, 5.f, 8.f};    // roupa, rosto, arma
    float clueRange[3] = {35.f, 15.f, 25.f};
    int   clueHours[3] = {12, 24, 6};
    float inCarRange = 10.f;                 // dentro do carro, roupa e rosto so de perto
    int   showIcons = 1, fixFxs = 1; float iconSize = 14.f, iconX = 0.f, iconY = 0.f;
    float outSpeed[3] = {0.f, .5f, 1.f};     // fora da zona, por estrelas da fuga: 0 = nao reconhece
    float outRange[3] = {12.f, 12.f, 35.f};
    int   graceMs = 10000;
    int   r = 220, g = 20, b = 20, alphaMax = 170, alphaMin = 50;
    int   partnerHours = 24; float secPartner = 6.f; // cumplice: so acelera outra pista
    int   showBar = 1, showMessages = 1, save = 1;
};

struct Zone { bool on; float x, y, half; int stars; float left, total; };
struct HotCar { bool on; int ref; int model; uint8_t c1, c2; int stars; float left; bool chase; float x, y; }; // x, y: onde o CJ a deixou

// O que o jogo informa a cada passo
enum { CLOTHES, FACE, WEAPON, CLUES };
struct Clue { bool on; uint32_t sig; int stars; float left; bool chase; }; // chase: vista na fuga atual
enum { SEEN_CAR = CLUES, PARTNER, ICONS };

struct Input {
    uint32_t ms; int clockMin; int stars; bool playing; bool blocked; // blocked: nada de reconhecimento agora
    bool mission;
    float x, y; int carRef; int carModel; uint8_t c1, c2;
    float copDist;         // policial mais proximo que esta vendo o CJ; negativo = nenhum
    uint32_t sig[CLUES];   // aparencia atual; 0 = escondido (mascara) ou guardado (arma)
    int partner;           // quem esta ao lado: 0 = ninguem, 1 + numero da namorada (Denise = 1), ou 7 = o CJ
    int cool = 1;          // quantas vezes mais rapido as zonas e pistas se apagam (a Barbara ajuda)
};
// O que uma testemunha viu do CJ. sig 0 = nao viu; carModel < 0 = nao viu carro
struct Saw { uint32_t sig[CLUES]; int partner, carRef, carModel; uint8_t c1, c2; float carX, carY; };
enum Event { EV_NONE, EV_ZONE, EV_CAR_MARKED, EV_CAR_CLEAN, EV_RECOGNISED_CAR, EV_RECOGNISED_LOOK, EV_LOOK_CLEAN, EV_PARTNER, EV_ZONE_PAINTED };
enum End { END_NONE, END_ESCAPED, END_CAUGHT, END_MISSION, END_RELOAD };
struct Output { Event ev; int giveStars; End end; bool sawPartner; }; // sawPartner: acabaram de ver a Denise

// O que vai para o disco junto com cada save. ms e clockMin identificam o save de origem
struct Snapshot {
    static const uint32_t MAGIC = 0x54414548, VERSION = 1; // "HEAT"
    uint32_t magic, version, ms; int clockMin; Zone z[5]; HotCar c[8]; Clue k[CLUES]; uint32_t sum;
    uint32_t Sum() const {
        uint32_t h = 2166136261u; const uint8_t* b = (const uint8_t*)this;
        for (size_t i = 0; i < offsetof(Snapshot, sum); i++) h = (h ^ b[i]) * 16777619u;
        return h;
    }
    bool Valid(uint32_t nowMs, int clock) const {
        return magic == MAGIC && version == VERSION && sum == Sum() && clockMin == clock && nowMs - ms + 2000 <= 4000;
    }
};

struct Heat {
    static const int MAXZ = 5, MAXC = 8;
    Config cfg; Zone z[MAXZ]; HotCar c[MAXC]; Clue k[CLUES]; Clue mate; // mate: a policia viu o CJ com a Denise no crime
    bool known[ICONS], seen[ICONS]; // para os icones
    unsigned cleaned[ICONS];        // sobe quando o CJ se livra de uma pista que estava na tela
    float suspicion; int prevStars, maxStars, lastClock; float crimeX, crimeY;
    uint32_t lastMs, lostAt, skipUntil, paintAt; int lookHold; bool started, caught, missionChase, painted; // painted: pintou o carro ha pouco

    void Reset() {
        for (auto& i : z) i = Zone();
        for (auto& i : c) i = HotCar();
        for (auto& i : k) i = Clue();
        mate = Clue();
        for (int i = 0; i < ICONS; i++) { known[i] = seen[i] = false; cleaned[i] = 0; }
        suspicion = 0; prevStars = maxStars = 0; lastClock = -1; crimeX = crimeY = 0;
        lastMs = lostAt = skipUntil = paintAt = 0; painted = false; lookHold = 0; started = caught = missionChase = told = false; toldX = toldY = 0;
    }
    static int Tier(int s) { return s <= 2 ? 0 : s <= 4 ? 1 : 2; }
    static bool Inside(const Zone& a, float x, float y) {
        return a.on && std::fabs(x - a.x) <= a.half && std::fabs(y - a.y) <= a.half;
    }
    const Zone* ZoneAt(float x, float y) const {
        const Zone* best = nullptr;
        for (auto& i : z) if (Inside(i, x, y) && (!best || i.stars > best->stars)) best = &i;
        return best;
    }
    HotCar* FindCar(int ref) {
        if (ref >= 0) for (auto& i : c) if (i.on && i.ref == ref) return &i;
        return nullptr;
    }
    int Alpha(const Zone& a) const {
        float k = a.total > 0 ? a.left / a.total : 0;
        return (int)(cfg.alphaMin + (cfg.alphaMax - cfg.alphaMin) * k);
    }
    void AddZone(float x, float y, int stars) {
        if (!cfg.useZone) return;
        int t = Tier(stars), slot = -1;
        for (int i = 0; i < MAXZ; i++) if (Inside(z[i], x, y)) { slot = i; if (z[i].stars > stars) { stars = z[i].stars; t = Tier(stars); } break; }
        if (slot < 0) for (int i = 0; i < MAXZ; i++) if (!z[i].on) { slot = i; break; }
        if (slot < 0) { slot = 0; for (int i = 1; i < MAXZ; i++) if (z[i].left < z[slot].left) slot = i; }
        float m = cfg.hours[t] * 60.f;
        z[slot] = Zone{true, x, y, cfg.half[t], stars, m, m};
    }
    bool MarkCar(const Input& in, int stars) {
        HotCar* h = FindCar(in.carRef); bool isNew = !h;
        if (!h) for (auto& i : c) if (!i.on) { h = &i; break; }
        if (!h) { h = &c[0]; for (auto& i : c) if (i.left < h->left) h = &i; }
        if (!isNew && h->stars > stars) stars = h->stars;
        *h = HotCar{true, in.carRef, in.carModel, in.c1, in.c2, stars, cfg.carHours * 60.f, true, in.x, in.y};
        return isNew;
    }
    template <class T> void Settle(T& i, float m) { // fim da fuga: a pista vale pelo maximo de estrelas dela
        if (i.on && i.chase) { if (i.left < m) i.left = m; if (i.stars < maxStars) i.stars = maxStars; }
        i.chase = false;
    }
    void Escape() { // cria a zona e fixa as pistas da fuga atual
        AddZone(crimeX, crimeY, maxStars);
        float m = cfg.hours[Tier(maxStars)] * 60.f; // as pistas duram pelo menos o mesmo que a zona
        for (auto& i : c) Settle(i, m);
        for (auto& i : k) Settle(i, m);
        Settle(mate, m);
    }
    // Uma testemunha ligou: a policia so sabe o que ela viu, e a zona fica no lugar do crime
    bool told; float toldX, toldY;
    void Told(const Saw& s, int stars, float x, float y) {
        told = true; toldX = x; toldY = y;
        if (cfg.useLook) for (int i = 0; i < CLUES; i++) if (s.sig[i]) k[i] = Clue{true, s.sig[i], stars, cfg.clueHours[i] * 60.f, true};
        if (cfg.useCar && s.carModel >= 0) { Input v{}; v.carRef = s.carRef; v.carModel = s.carModel; v.c1 = s.c1; v.c2 = s.c2; v.x = s.carX; v.y = s.carY; MarkCar(v, stars); }
        if (cfg.usePartner && s.partner) mate = Clue{true, (uint32_t)s.partner, stars, cfg.partnerHours * 60.f, true};
    }
    void ClearClues() { for (auto& i : c) i.on = false; for (auto& i : k) i.on = false; mate.on = false; }
    // Um carro guardado na garagem volta como outro objeto: reconhece pelo modelo, pintura e lugar
    void Rebind(const Input& in) {
        if (in.carRef < 0 || FindCar(in.carRef)) return;
        HotCar* best = nullptr; float bd = 12.f * 12.f;
        for (auto& i : c) if (i.on && i.ref < 0 && i.model == in.carModel && i.c1 == in.c1 && i.c2 == in.c2) {
            float dx = i.x - in.x, dy = i.y - in.y, d = dx * dx + dy * dy;
            if (d <= bd) { bd = d; best = &i; }
        }
        if (best) best->ref = in.carRef;
    }
    // Salvar passa 6 horas no relogio do jogo; esse salto nao conta para a duracao do Heat
    void IgnoreSaveClock(uint32_t ms) { skipUntil = ms + 5000; }
    void Store(Snapshot& s, uint32_t ms, int clock) const {
        Heat t = *this;
        if (t.prevStars > 0 && !t.missionChase && !t.caught) t.Escape(); // salvou em fuga: o jogo volta sem estrelas
        memset((void*)&s, 0, sizeof s); s.magic = Snapshot::MAGIC; s.version = Snapshot::VERSION; s.ms = ms; s.clockMin = clock;
        for (int i = 0; i < MAXZ; i++) s.z[i] = t.z[i];
        for (int i = 0; i < MAXC; i++) s.c[i] = t.c[i];
        for (int i = 0; i < CLUES; i++) s.k[i] = t.k[i];
        s.sum = s.Sum();
    }
    void Resume(uint32_t ms, int clock) { // volta a valer depois de ficar guardado; o tempo parado nao conta
        lastMs = ms; lastClock = clock; suspicion = 0; prevStars = maxStars = 0; missionChase = caught = false; lostAt = ms - cfg.graceMs;
    }
    // Trocou de personagem com a policia atras: o que ela ja viu fica guardado para quem saiu
    void LeaveChase() { if (prevStars > 0 && !missionChase && !caught) Escape(); }
    void DropDisabled() { // partes desligadas no ini nao voltam com o save
        if (!cfg.useZone) for (auto& i : z) i.on = false;
        if (!cfg.useCar) for (auto& i : c) i.on = false;
        if (!cfg.useLook) for (auto& i : k) i.on = false;
        if (!cfg.usePartner) mate.on = false;
    }
    void Restore(const Snapshot& s) {
        Reset();
        for (int i = 0; i < MAXZ; i++) { z[i] = s.z[i]; if (z[i].on) z[i].half = cfg.half[Tier(z[i].stars)]; }
        for (int i = 0; i < MAXC; i++) { c[i] = s.c[i]; c[i].ref = -1; c[i].chase = false; }
        for (int i = 0; i < CLUES; i++) { k[i] = s.k[i]; k[i].chase = false; }
        DropDisabled();
        lookHold = 12; IgnoreSaveClock(s.ms); // ~3 s ate o jogo terminar de vestir o CJ
    }
    // Peso de uma pista: total dentro da zona; fora, depende das estrelas da fuga
    float Weight(bool inside, int stars, float dist) const {
        int t = Tier(stars); return inside ? 1.f : dist <= cfg.outRange[t] ? cfg.outSpeed[t] : 0.f;
    }
    // Chamado cerca de 4 vezes por segundo
    Output Step(const Input& in) {
        Output o = {EV_NONE, 0, END_NONE, false};
        if (started && in.ms < lastMs) { if (prevStars) o.end = END_RELOAD; Reset(); } // outro save foi carregado
        if (!started) { started = true; lastMs = in.ms; lastClock = in.clockMin; lostAt = in.ms - cfg.graceMs; }
        float dt = (in.ms - lastMs) / 1000.f; if (dt > 1.f) dt = 1.f; lastMs = in.ms;
        int dm = (in.clockMin - lastClock + 1440) % 1440; lastClock = in.clockMin;
        if (dm > 720) dm = 0; // relogio voltou um pouco
        if (dm > 5 && in.ms < skipUntil) dm = 0;
        Rebind(in);
        if (HotCar* d = FindCar(in.carRef)) { d->x = in.x; d->y = in.y; }
        if (in.mission) { // missao: nada e criado, gasto ou apagado
            if (prevStars > 0 && !missionChase) { // a fuga de antes da missao vale ate aqui
                if (caught) { ClearClues(); o.end = END_CAUGHT; } else { Escape(); o.end = END_ESCAPED; }
            } else if (prevStars > 0 && !in.stars) o.end = END_MISSION;
            missionChase = in.stars > 0; caught = false; maxStars = in.stars; suspicion = 0; lostAt = in.ms;
            for (int i = 0; i < ICONS; i++) known[i] = seen[i] = false;
            prevStars = in.stars; return o;
        }
        if (!in.stars && in.cool > 1) dm *= in.cool;
        for (auto& i : z) if (i.on && (i.left -= dm) <= 0) i.on = false;
        for (auto& i : c) if (i.on && (i.left -= dm) <= 0) i.on = false;
        for (auto& i : k) if (i.on && (i.left -= dm) <= 0) i.on = false;
        if (mate.on && (mate.left -= dm) <= 0) mate.on = false;

        HotCar* h = FindCar(in.carRef);
        if (h && (h->model != in.carModel || h->c1 != in.c1 || h->c2 != in.c2)) {
            h->on = false; h = nullptr; o.ev = EV_CAR_CLEAN; painted = true; paintAt = in.ms; if (known[SEEN_CAR]) cleaned[SEEN_CAR]++;
        }
        bool inZone = true, inCar = in.carRef >= 0, vis[CLUES], sees = in.copDist >= 0 && !in.blocked && !lookHold;
        for (int i = 0; i < CLUES; i++) {
            vis[i] = sees && in.sig[i] && in.copDist <= cfg.clueRange[i];
            if (inCar && (i == WEAPON || in.copDist > cfg.inCarRange)) vis[i] = false;
            // Dentro de lojas e casas o CJ ainda esta provando roupa: so vale ao sair
            if (k[i].on && !in.blocked && !lookHold && !(inCar && i == WEAPON) && k[i].sig != in.sig[i]) {
                k[i].on = false; if (known[i]) cleaned[i]++;
                if (i != WEAPON && o.ev == EV_NONE) o.ev = EV_LOOK_CLEAN;
            }
        }
        if (in.stars > 0) {
            // Estrelas que sobraram da missao nao contam; se subirem depois dela, e crime novo
            if (prevStars == 0 || (missionChase && in.stars > prevStars && in.playing)) { maxStars = 0; caught = false; missionChase = false; }
            if (in.stars > maxStars) { maxStars = in.stars; crimeX = told ? toldX : in.x; crimeY = told ? toldY : in.y; }
            if (!in.playing) caught = true;
            if (missionChase) inZone = ZoneAt(in.x, in.y) != nullptr;
            if (cfg.useCar && !missionChase && sees && inCar && MarkCar(in, maxStars)) o.ev = EV_CAR_MARKED;
            for (int i = 0; i < CLUES; i++) if (cfg.useLook && !missionChase && vis[i]) k[i] = Clue{true, in.sig[i], maxStars, cfg.clueHours[i] * 60.f, true};
            if (cfg.usePartner && !missionChase && sees && in.partner) {
                if (!mate.on || mate.sig != (uint32_t)in.partner) { o.sawPartner = true; if (o.ev == EV_NONE) o.ev = EV_PARTNER; }
                mate = Clue{true, (uint32_t)in.partner, maxStars, cfg.partnerHours * 60.f, true};
            }
            h = FindCar(in.carRef);
            suspicion = 0;
        } else {
            if (prevStars > 0) {
                lostAt = in.ms;
                if (missionChase) o.end = END_MISSION;
                else if (caught || !in.playing) { ClearClues(); h = nullptr; o.end = END_CAUGHT; } // preso ou morto: ficha limpa
                else { Escape(); if (cfg.useZone) o.ev = painted && in.ms - paintAt < 15000 && (k[0].on || k[1].on || k[2].on) ? EV_ZONE_PAINTED : EV_ZONE; o.end = END_ESCAPED; }
                missionChase = false;
            }
            // So reconhece por uma pista que o CJ ainda tenha. A zona acelera; fora dela, ver Weight
            const Zone* a = ZoneAt(in.x, in.y); inZone = a != nullptr;
            float rate = 0; int s = 0; bool byCar = false;
            if (sees && h) { float w = Weight(inZone, h->stars, in.copDist); if (w > 0) { rate += w / cfg.secCar; s = h->stars; byCar = true; } }
            for (int i = 0; i < CLUES; i++) if (k[i].on && vis[i]) {
                float w = Weight(inZone, k[i].stars, in.copDist);
                if (w > 0) { rate += w / cfg.clueSec[i]; if (k[i].stars > s) s = k[i].stars; }
            }
            if (rate > 0 && mate.on && mate.sig == (uint32_t)in.partner) { // juntos: reconhece mais rapido, mas so com outra pista
                float w = Weight(inZone, mate.stars, in.copDist);
                if (w > 0) { rate += w / cfg.secPartner; if (mate.stars > s) s = mate.stars; }
            }
            if (a && rate > 0) { rate += 1 / cfg.secZone; if (a->stars > s) s = a->stars; }
            if (sees && in.playing && rate > 0 && in.ms - lostAt >= (uint32_t)cfg.graceMs) {
                suspicion += dt * rate;
                if (suspicion >= 1.f) {
                    o.giveStars = s > 2 ? s - 1 : 1; suspicion = 0;
                    o.ev = byCar ? EV_RECOGNISED_CAR : EV_RECOGNISED_LOOK;
                }
            } else { suspicion -= dt / cfg.secForget; if (suspicion < 0) suspicion = 0; }
        }
        for (int i = 0; i < CLUES; i++) { known[i] = k[i].on && inZone; seen[i] = known[i] && vis[i]; }
        known[SEEN_CAR] = h && inZone; seen[SEEN_CAR] = known[SEEN_CAR] && sees;
        bool other = known[SEEN_CAR]; for (int i = 0; i < CLUES; i++) other = other || known[i];
        known[PARTNER] = mate.on && mate.sig == (uint32_t)in.partner && other; seen[PARTNER] = known[PARTNER] && sees;
        if (lookHold) lookHold--;
        told = false; prevStars = in.stars;
        return o;
    }
};

static const int GIRLS = 6; // na ordem do jogo: Denise, Michelle, Helena, Barbara, Katie, Millie

// Vinculo com uma namorada. E so do mod: nunca muda o progresso original, entao nunca causa termino.
struct BondConfig {
    int on = 1; float start = 20.f, fromGame = 40.f, perMinute = 3.f, goodDate = 10.f; // perMinute: minuto real juntos
    int warnDays = 2, dropDays = 3; float dropPerDay = 5.f;
};
struct BondInput {
    uint32_t ms; int clockMin; bool girlfriend, together, paused; // paused: missao
    int dates;                                                   // encontros bem-sucedidos (estatistica 188), com qualquer namorada
    int progress, girlfriends;                                   // namoro original (0 a 100) e quantas namoradas o CJ tem
};
enum BondEvent { BOND_NONE, BOND_MET, BOND_LEFT, BOND_WARN, BOND_DROP };

struct BondState { int known; float value, absent; int warned, drops; }; // absent: minutos do jogo sem ela

struct Bond {
    BondConfig cfg; BondState s; bool started, prevTogether, visit; int lastClock, lastDates; uint32_t lastMs, skipUntil, apartAt; float metMs;
    void Reset() { s = BondState(); started = prevTogether = visit = false; lastClock = -1; lastDates = 0; lastMs = skipUntil = apartAt = 0; metMs = 0; }
    void Restore(const BondState& b, uint32_t ms) { Reset(); s = b; skipUntil = ms + 5000; }
    void IgnoreSaveClock(uint32_t ms) { skipUntil = ms + 5000; }
    static const char* Level(float v) { return v < 25 ? "distante" : v < 50 ? "proxima" : v < 75 ? "apaixonada" : "inseparavel"; }
    void Add(float v) { s.value += v; if (s.value > 100) s.value = 100; if (s.value < 0) s.value = 0; }
    BondEvent Step(const BondInput& in) {
        if (started && in.ms < lastMs) Reset();
        if (!started) { started = true; lastMs = in.ms; lastClock = in.clockMin; lastDates = in.dates; }
        float dt = (in.ms - lastMs) / 1000.f; if (dt > 1.f) dt = 1.f; lastMs = in.ms;
        int dm = (in.clockMin - lastClock + 1440) % 1440; lastClock = in.clockMin;
        if (dm > 720 || (dm > 5 && in.ms < skipUntil)) dm = 0;
        int good = in.dates - lastDates; lastDates = in.dates;
        if (in.paused) { visit = false; metMs = 0; return BOND_NONE; }
        if (!in.girlfriend) { s = BondState(); visit = false; metMs = 0; return BOND_NONE; } // ainda nao namoram, terminou ou morreu
        BondEvent ev = BOND_NONE;
        if (!s.known) { s = BondState(); s.known = 1; s.value = 0; Add(cfg.start + cfg.fromGame * (in.progress < 0 ? 0 : in.progress > 100 ? 100 : in.progress) / 100.f); ev = BOND_MET; }
        if (good == 1 && apartAt && in.ms - apartAt < 120000) { // o encontro que acabou agora era com a Denise
            Add(cfg.goodDate); if (!in.together && !visit) ev = BOND_LEFT; // o jogo as vezes conta depois que ela sai de perto
        }
        if (in.together) {
            Add(cfg.perMinute * dt / 60.f); metMs += dt; apartAt = in.ms;
            if (metMs >= 5.f) { visit = true; s.absent = 0; s.warned = s.drops = 0; } // so passar perto nao conta
            return ev;
        }
        if (visit && in.ms - apartAt < 4000) return ev; // saiu de perto por um instante
        if (visit) { visit = false; metMs = 0; return BOND_LEFT; }
        metMs = 0; s.absent += dm;
        int due = s.absent < cfg.dropDays * 1440.f ? 0 : 1 + (int)((s.absent - cfg.dropDays * 1440.f) / 1440.f);
        if (due > s.drops) { float was = s.value; Add(-cfg.dropPerDay * (due - s.drops) / (in.girlfriends > 1 ? in.girlfriends : 1)); // com varias, cada uma cai mais devagar
            s.drops = due; s.warned = 1; return was > 0 ? BOND_DROP : ev; }
        if (!s.warned && s.value > 0 && s.absent >= cfg.warnDays * 1440.f) { s.warned = 1; return BOND_WARN; }
        return ev;
    }
};

// Segundo bloco do arquivo .heat. O primeiro (Snapshot) nao mudou, entao arquivos da v0.4.2 continuam valendo.
struct Extra {
    static const uint32_t MAGIC = 0x444E4F42, VERSION = 1; // "BOND"
    uint32_t magic, version, ms; int clockMin; Clue mate; BondState bond; uint32_t sum;
    uint32_t Sum() const {
        uint32_t h = 2166136261u; const uint8_t* b = (const uint8_t*)this;
        for (size_t i = 0; i < offsetof(Extra, sum); i++) h = (h ^ b[i]) * 16777619u;
        return h;
    }
    void Fill(const Heat& heat, const Bond& b, uint32_t t, int clock) {
        Heat h = heat; if (h.prevStars > 0 && !h.missionChase && !h.caught) h.Escape(); // igual a Heat::Store
        memset((void*)this, 0, sizeof *this); magic = MAGIC; version = VERSION; ms = t; clockMin = clock; mate = h.mate; bond = b.s; sum = Sum();
    }
    bool Valid(const Snapshot& s) const { return magic == MAGIC && version == VERSION && sum == Sum() && ms == s.ms && clockMin == s.clockMin; }
};
// Terceiro bloco: o vinculo das outras cinco. O da Denise continua no segundo, para os saves antigos e as versoes antigas do mod.
struct Others {
    static const uint32_t MAGIC = 0x4C524947, VERSION = 1; // "GIRL"
    uint32_t magic, version, ms; int clockMin; BondState bond[GIRLS - 1]; uint32_t sum;
    uint32_t Sum() const {
        uint32_t h = 2166136261u; const uint8_t* b = (const uint8_t*)this;
        for (size_t i = 0; i < offsetof(Others, sum); i++) h = (h ^ b[i]) * 16777619u;
        return h;
    }
    void Fill(const Bond* all, uint32_t t, int clock) {
        memset((void*)this, 0, sizeof *this); magic = MAGIC; version = VERSION; ms = t; clockMin = clock;
        for (int i = 1; i < GIRLS; i++) bond[i - 1] = all[i].s;
        sum = Sum();
    }
    bool Valid(const Snapshot& s) const { return magic == MAGIC && version == VERSION && sum == Sum() && ms == s.ms && clockMin == s.clockMin; }
};
struct SaveFile { Snapshot heat; Extra extra; Others others; };
static_assert(sizeof(Snapshot) == 508 && offsetof(SaveFile, extra) == 508 && offsetof(SaveFile, others) == 568, "formato do save mudou");

// Lista de quem chamar. O jogo continua rodando com ela aberta.
struct Menu {
    enum { UP = 1, DOWN = 2, OK = 4, CLOSE = 8 };
    bool open; int n, sel, id[GIRLS], chosen; uint32_t at; // chosen: quem foi escolhida, ou -1
    void Reset() { open = false; n = sel = 0; chosen = -1; at = 0; }
    void Open(const int* who, int count, int last, uint32_t ms) {
        Reset(); open = count > 0; n = count; at = ms;
        for (int i = 0; i < n; i++) { id[i] = who[i]; if (id[i] == last) sel = i; }
    }
    void Press(int keys, int digit, uint32_t ms) { // digit: 1 a 6 no teclado, 0 = nenhum
        if (!open || !(keys || digit)) return;
        at = ms;
        if (keys & UP) sel = (sel + n - 1) % n;
        if (keys & DOWN) sel = (sel + 1) % n;
        if (digit >= 1 && digit <= n) { sel = digit - 1; keys = OK; }
        if (keys & OK) { chosen = id[sel]; open = false; } else if (keys & CLOSE) open = false;
    }
    void Tick(uint32_t ms, bool allowed) { if (open && (!allowed || ms - at > 8000)) open = false; }
};

// Chamar uma namorada: decide o que fazer; quem mexe no jogo e o HeatSA.cpp
struct CallConfig { int on = 1, minBond = 25; float leaveDist = 120.f; int hurtHours = 24; };
struct CallInput {
    uint32_t ms; int clockMin;
    bool key, girlfriend, playing, mission, outside, date; // date: um encontro do proprio jogo esta comecando
    float bond;
    bool exists, dead; float dist; // so valem com ela no mapa
    bool ready, near_;             // ready: modelos carregados; near_: ja existe uma Denise do jogo por perto
    bool hold;                     // mandada esperar, ou um dos dois do outro lado de uma porta: a distancia nao vale
};
enum CallAct { ACT_NONE, ACT_PHONE, ACT_HANGUP, ACT_SPAWN, ACT_JOIN, ACT_LEAVE, ACT_DELETE, ACT_FORGET };
enum CallMsg { MSG_NONE, MSG_COMING, MSG_WITH, MSG_BYE, MSG_LOST, MSG_MISSION, MSG_HURT, MSG_NOT_YET, MSG_LOW, MSG_NO_PLACE, MSG_RESTING, MSG_NOT_NOW, MSG_BUSY };
struct CallOut { CallAct act; CallMsg msg; };

struct Call {
    enum State { OFF, PHONE, COMING, WITH };
    CallConfig cfg; State st; uint32_t since, farAt, missionAt, joinAt, freeAt; int who, hurt[GIRLS], lastClock; bool far_, inMission, met, started; // who: com quem e a chamada
    void Reset() { st = OFF; since = farAt = missionAt = joinAt = freeAt = 0; who = 0; for (int& h : hurt) h = 0; lastClock = -1; far_ = inMission = met = started = false; }
    void Go(State s, uint32_t ms) { st = s; since = ms; far_ = inMission = met = false; }
    CallOut End(CallAct a, CallMsg m, uint32_t ms) { Go(OFF, ms); freeAt = ms + 5000; return {a, m}; }
    void SpawnResult(bool ok, uint32_t ms) { if (ok) { Go(WITH, ms); joinAt = ms; } }
    CallOut Step(const CallInput& in) {
        if (!started) { started = true; lastClock = in.clockMin; }
        int dm = (in.clockMin - lastClock + 1440) % 1440; lastClock = in.clockMin; if (dm > 720) dm = 0;
        for (int& h : hurt) if (h > 0 && (h -= dm) < 0) h = 0;
        // Salvar liga a marca de missao por pouco tempo; so vale se continuar ligada
        if (!in.mission) inMission = false; else if (!inMission) { inMission = true; missionAt = in.ms; }
        bool mission = inMission && in.ms - missionAt >= 4000;
        switch (st) {
        case OFF:
            if (!in.key || !cfg.on || in.ms < freeAt) break;
            if (!in.playing || in.mission || !in.outside || in.date) return {ACT_NONE, MSG_NOT_NOW};
            if (!in.girlfriend) return {ACT_NONE, MSG_NOT_YET};
            if (in.near_) return {ACT_NONE, MSG_BUSY};
            if (hurt[who]) return {ACT_NONE, MSG_RESTING};
            if (in.bond < cfg.minBond) return {ACT_NONE, MSG_LOW};
            Go(PHONE, in.ms); return {ACT_PHONE, MSG_NONE};
        case PHONE:
            if (!in.playing || in.mission || in.date) return End(ACT_HANGUP, MSG_NONE, in.ms);
            if (in.ms - since >= 4000) { Go(COMING, in.ms); return {ACT_HANGUP, MSG_COMING}; }
            break;
        case COMING:
            if (!in.playing || mission || in.date) return End(ACT_FORGET, MSG_NONE, in.ms);
            if (in.key) return End(ACT_FORGET, MSG_BYE, in.ms);
            if (in.ms - since >= 40000) return End(ACT_FORGET, MSG_NO_PLACE, in.ms);
            if (in.ms - since >= 8000 && in.ready && in.outside && !in.mission) return {ACT_SPAWN, MSG_NONE};
            break;
        case WITH:
            if (!in.exists) return End(ACT_FORGET, MSG_NONE, in.ms);
            if (in.dead) { hurt[who] = cfg.hurtHours * 60; return End(ACT_FORGET, MSG_HURT, in.ms); }
            if (in.date) return End(ACT_DELETE, MSG_NONE, in.ms); // o jogo cria a Denise do encontro
            if (!in.playing) return End(ACT_LEAVE, MSG_NONE, in.ms);
            if (mission) return End(ACT_LEAVE, MSG_MISSION, in.ms);
            if (in.key) return End(ACT_LEAVE, MSG_BYE, in.ms);
            if (in.hold || in.dist <= cfg.leaveDist) far_ = false;
            else if (!far_) { far_ = true; farAt = in.ms; }
            else if (in.ms - farAt >= (in.outside ? 20000u : 180000u)) return End(ACT_LEAVE, MSG_LOST, in.ms); // em casa ou loja, ela espera
            if (!met && in.dist <= 8.f) { met = true; return {ACT_NONE, MSG_WITH}; }
            if (in.ms - joinAt >= 1000) { joinAt = in.ms; return {ACT_JOIN, MSG_NONE}; }
            break;
        }
        return {ACT_NONE, MSG_NONE};
    }
};

// Trocar de personagem: decide quando; quem mexe no jogo e o HeatSA.cpp.
// Toda situacao inesperada termina em SW_HERE: o jogador vira o CJ de novo no lugar em que estiver.
struct SwapConfig { int on = 1, minBond = 50; float maxDist = 150.f; };
struct SwapInput {
    uint32_t ms; bool key, playing, mission, date, outside, savePoint; // mission: marca crua do jogo, que liga tambem ao salvar
    bool quick; float bond; bool with, vehicle, ok;                    // with: a Denise chamada esta com o CJ; quick: sem escurecer a tela
    bool exists, dead, low, otherOk, ready; float dist;                // o outro: a Denise antes da troca, o CJ depois
    // ok: de pe no chao, ou sentado num carro ou moto. vehicle: alguem esta num veiculo em que nao da para trocar
};
enum SwapAct { SW_NONE, SW_FADE, SW_CANCEL, SW_DENISE, SW_CJ, SW_HERE, SW_HERE_ALONE, SW_JOIN }; // HERE: a Denise continua junto; ALONE: ela sai de cena
enum SwapMsg { SM_NONE, SM_IS_DENISE, SM_IS_CJ, SM_CALL_FIRST, SM_LOW, SM_VEHICLE, SM_FOOT, SM_FAR, SM_NOT_NOW, SM_FORCED, SM_SAVE, SM_DIED, SM_CJ_DOWN, SM_CJ_LOW };
struct SwapOut { SwapAct act; SwapMsg msg; };
struct Swap {
    enum State { CJ, GOING, DENISE, BACK };
    SwapConfig cfg; State st; uint32_t since, joinAt; bool died, danger, quick;
    void Reset() { st = CJ; since = joinAt = 0; died = danger = quick = false; }
    bool Active() const { return st == DENISE || st == BACK; } // o corpo do jogador e o da Denise
    SwapOut To(State s, SwapAct a, SwapMsg m, uint32_t ms) { st = s; since = joinAt = ms; if (s == CJ || s == DENISE) died = danger = false; return {a, m}; }
    SwapOut Leave(State s, SwapMsg m, const SwapInput& in) { quick = in.quick; return To(s, quick ? SW_NONE : SW_FADE, m, in.ms); }
    SwapOut Step(const SwapInput& in) {
        uint32_t wait = quick ? 0 : 500;
        switch (st) {
        case CJ:
            if (!in.key || !cfg.on) break;
            if (!in.playing || in.mission || in.date || !in.outside) return {SW_NONE, SM_NOT_NOW};
            if (!in.with || !in.exists || in.dead) return {SW_NONE, SM_CALL_FIRST};
            if (in.bond < cfg.minBond) return {SW_NONE, SM_LOW};
            if (in.vehicle) return {SW_NONE, SM_VEHICLE};
            if (!in.ok || !in.otherOk) return {SW_NONE, SM_FOOT};
            if (in.dist > cfg.maxDist) return {SW_NONE, SM_FAR};
            return Leave(GOING, SM_NONE, in);
        case GOING:
            if (!in.playing || in.mission || in.date || !in.with || !in.exists || in.dead || in.ms - since > 5000) return To(CJ, SW_CANCEL, SM_NOT_NOW, in.ms);
            if (in.ms - since < wait || !in.ready || !in.ok || !in.otherOk) break;
            return To(DENISE, SW_DENISE, SM_IS_DENISE, in.ms);
        case DENISE:
            if (!in.playing) { died = true; break; } // morta ou presa: espera o jogo devolver o controle
            if (died) return To(CJ, SW_HERE_ALONE, SM_DIED, in.ms);
            if (in.savePoint) return To(CJ, SW_HERE_ALONE, SM_SAVE, in.ms);
            if (in.mission || in.date) return To(CJ, SW_HERE_ALONE, SM_FORCED, in.ms);
            if (!in.exists || in.dead) return To(CJ, SW_HERE, SM_CJ_DOWN, in.ms);
            if (in.low && !danger && in.ok && in.otherOk && in.dist <= cfg.maxDist) { SwapOut o = Leave(BACK, SM_CJ_LOW, in); danger = true; return o; }
            if (in.key) {
                if (in.vehicle) return {SW_NONE, SM_VEHICLE};
                if (!in.ok) return {SW_NONE, SM_FOOT};
                if (!in.outside) return {SW_NONE, SM_NOT_NOW};
                return Leave(BACK, SM_NONE, in);
            }
            if (in.ms - joinAt >= 1000) { joinAt = in.ms; return {SW_JOIN, SM_NONE}; }
            break;
        case BACK:
            if (!in.playing) { SwapOut o = To(DENISE, SW_CANCEL, SM_NONE, in.ms); died = true; return o; }
            if (in.savePoint || in.mission || in.date) return To(CJ, SW_HERE_ALONE, SM_FORCED, in.ms);
            if (in.ms - since < wait) break;
            if (!in.exists || in.dead) return To(CJ, SW_HERE, SM_CJ_DOWN, in.ms);
            if ((!in.ok || !in.otherOk) && in.ms - since < 3000) break;
            return To(CJ, SW_CJ, SM_IS_CJ, in.ms); // de qualquer distancia, o CJ volta para onde ele esta
        }
        return {SW_NONE, SM_NONE};
    }
};

// Onde comeca a fileira de icones, nas medidas da tela original (640x448): logo abaixo das estrelas, com folga de 3.
// O jogo sobe as estrelas em 12 enquanto a vida maxima for menor que 101 (0x588B60). A letra do jogo tem 18 de altura por escala.
// Com o SixHUD, estrelas, municao, arma e dinheiro formam uma coluna no canto direito. Os icones entram embaixo das estrelas e o resto
// da coluna desce. Se nao der para abrir esse espaco, ficam a esquerda das estrelas, na mesma linha.
struct Six {
    bool on = false, stars = true; float scale = 1, x = 0, y = 0;
    const uint8_t* showing = nullptr; // no SixHUD: 1 = estrelas na tela agora
    float start = .0291f, gap = 14.2f, useStart = .0291f, useGap = 14.2f; // inicio da coluna (parte da altura da tela) e espaco depois das estrelas
    static constexpr float STAR = 24.4f, STEP = 36.9f, SPACE = 12; // medidas lidas do SixHUD, para uma tela de 1080 linhas
    void Icons(float W, float H, float size, float& right, float& top) const {
        float u = H / 1080, first = start * H + y * u; right = W * (1 - .0172f) + x * u;
        if (showing) top = first + (*showing ? (STAR + SPACE) * scale * u : 0);
        else { right -= (6 * STEP + 8) * scale * u; top = first + STAR * scale * u / 2 - size / 2; }
        if (top < 0) top = 0;
    }
    void Room(float size, float H) { // size 0: sem icones
        useStart = start; useGap = gap; if (size <= 0) return;
        float s = scale < .1f ? .1f : scale, u = H / 1080, more = size / s + SPACE * u;
        if (showing && *showing) useGap = gap + more / u; else if (showing) useStart = start + more / H;
    }
};
inline int16_t Short(float v) { return (int16_t)(v < -32000.f ? -32000.f : v > 32000.f ? 32000.f : v); }
inline float IconsTop(float starTop, float starScale, int maxHealth) { return starTop - (maxHealth < 101 ? 12.f : 0.f) + 18.f * starScale + 3.f; }

// R3 com o analogico direito todo para o lado vale como R3 com a seta
inline int StickAsArrow(int buttons, int stickX) { return !(buttons & 0x80) ? 0 : stickX < -24000 ? 4 : stickX > 24000 ? 8 : 0; }
// Botoes que o proprio jogo recebeu (CControllerState), para quando o XInput nao mostra nenhum controle
inline int GameButtons(const int16_t* g) {
    static const struct { int at, bit; } map[] = {{8, 1}, {9, 2}, {10, 4}, {11, 8}, {13, 0x20}, {18, 0x40}, {19, 0x80}};
    int b = 0; for (auto& m : map) if (g[m.at]) b |= m.bit;
    return b | StickAsArrow(b, g[2] * 256);
}

// Beneficio de cada namorada enquanto esta junto. girl: 0 a 5, na ordem do jogo, ou -1
struct PerkConfig {
    int on = 1, cool = 2, ammoHours = 24, moneyMinutes = 5; float heal = 2.f; // heal: vida por segundo
};
struct PerkInput { uint32_t ms; int girl, stars; bool playing, inCar; float speed, carHealth, health, maxHealth, bond; }; // carHealth: menor que 0 = nao da para consertar
enum PerkAct { PK_NONE, PK_FIX, PK_AMMO, PK_MONEY, PK_HINT, PK_STOP }; // HINT: explicar o beneficio; STOP: avisar para parar o carro
struct PerkOut { PerkAct act; float heal; int money; };
struct Perks {
    PerkConfig cfg; int girl, told; uint32_t since, last, calmAt, stillAt, ammoAt, moneyMs, stopAt; float hp; bool still, ammoUsed, ammoTried;
    void Reset() { girl = -1; since = last = calmAt = stillAt = ammoAt = moneyMs = stopAt = 0; hp = 0; still = ammoUsed = ammoTried = false; } // told continua: cada explicacao aparece uma vez por jogo aberto
    PerkOut Step(const PerkInput& in) {
        PerkOut o = {PK_NONE, 0, 0}; uint32_t dt = last && in.ms - last < 1000 ? in.ms - last : 0; last = in.ms;
        if (in.stars || !in.playing || in.health < hp - .01f) calmAt = in.ms;
        hp = in.health;
        if (in.girl != girl) { girl = in.girl; since = in.ms; still = ammoTried = false; }
        if (!cfg.on || girl < 0 || !in.playing) { still = false; return o; }
        if (!(told >> girl & 1) && in.ms - since > 9000 && !in.stars) { told |= 1 << girl; o.act = PK_HINT; return o; }
        switch (girl) {
        case 1: { // Michelle: carro parado por 3 segundos, sem estrelas
            bool bad = in.inCar && !in.stars && in.carHealth >= 250.f && in.carHealth < 900.f;
            if (!bad || in.speed > 1.f) {
                still = false;
                if (bad && in.carHealth < 600.f && (!stopAt || in.ms - stopAt > 180000)) { stopAt = in.ms; o.act = PK_STOP; }
            } else if (!still) { still = true; stillAt = in.ms; }
            else if (in.ms - stillAt >= 3000) { still = false; o.act = PK_FIX; }
            break; }
        case 2: // Helena: uma vez por chegada, no maximo a cada ammoHours horas do jogo (1 hora = 1 minuto real)
            if (!ammoTried && in.ms - since > 6000) { ammoTried = true; if (!ammoUsed || in.ms - ammoAt >= (uint32_t)cfg.ammoHours * 60000) o.act = PK_AMMO; }
            break;
        case 4: // Katie: 10 segundos sem estrelas e sem se machucar
            if (in.ms - calmAt >= 10000 && in.health > 0 && in.health < in.maxHealth) {
                o.heal = cfg.heal * dt / 1000.f; if (o.heal > in.maxHealth - in.health) o.heal = in.maxHealth - in.health;
            }
            break;
        case 5: // Millie
            if (!in.stars) moneyMs += dt;
            if (moneyMs >= (uint32_t)cfg.moneyMinutes * 60000) { moneyMs = 0; o.act = PK_MONEY; o.money = 100 + (int)(in.bond * 4); }
            break;
        default: break; // Denise e Barbara agem no tiro da janela e no Heat
        }
        return o;
    }
    void GaveAmmo(uint32_t ms) { ammoUsed = true; ammoAt = ms; }
};

// Camera: uma pose e o lugar, para onde olha e o angulo de visao
struct Pose { float pos[3], yaw, pitch, fov; };
inline float Turn(float a) { const float pi = 3.14159265f; while (a > pi) a -= 2 * pi; while (a < -pi) a += 2 * pi; return a; }
inline float Ease(float t) { t = t < 0 ? 0 : t > 1 ? 1 : t; return t * t * t * (t * (t * 6 - 15) + 10); } // sai e chega com velocidade zero
inline Pose PoseOf(const float* front, const float* pos, float fov) {
    float z = front[2] < -1 ? -1 : front[2] > 1 ? 1 : front[2]; return {{pos[0], pos[1], pos[2]}, std::atan2(front[1], front[0]), std::asin(z), fov};
}
inline Pose LookFrom(float x, float y, float z, float tx, float ty, float tz, float fov) {
    float dx = tx - x, dy = ty - y, dz = tz - z; return {{x, y, z}, std::atan2(dy, dx), std::atan2(dz, std::sqrt(dx * dx + dy * dy)), fov};
}
// side: 1 ou -1, o lado que o jogo usa como direita
inline void Axes(const Pose& p, float side, float* right, float* front, float* up) {
    float cy = std::cos(p.yaw), sy = std::sin(p.yaw), cp = std::cos(p.pitch), sp = std::sin(p.pitch);
    front[0] = cy * cp; front[1] = sy * cp; front[2] = sp; up[0] = -cy * sp; up[1] = -sy * sp; up[2] = cp;
    right[0] = side * sy; right[1] = -side * cy; right[2] = 0; // front x up
}
inline Pose Mix(const Pose& a, const Pose& b, float w) { // vira sempre pelo lado mais curto
    Pose p; for (int i = 0; i < 3; i++) p.pos[i] = a.pos[i] + (b.pos[i] - a.pos[i]) * w;
    p.yaw = Turn(a.yaw + Turn(b.yaw - a.yaw) * w); p.pitch = a.pitch + (b.pitch - a.pitch) * w; p.fov = a.fov + (b.fov - a.fov) * w; return p;
}

// Camera da troca: sai de onde estava e chega exatamente na camera normal do outro personagem, sem corte no fim.
// O jogador ja controla o outro enquanto ela passa. O tempo e o real, e nao o do jogo, que anda mais devagar.
// Referencia, medida quadro a quadro em videos do GTA VI: perto, uns 0,9 s, a camera continua olhando para o mesmo lado e
// passa rapido para o outro com um clarao quente no meio; longe, ela sobe, olha de cima e desce no outro.
struct GlideConfig { int on = 1; float slow = .45f, time = 1.f, flash = .6f; }; // slow: velocidade do jogo no comeco; time: multiplica a duracao; flash: forca do clarao
struct Glide {
    GlideConfig cfg; bool on; uint32_t at; int ms; float lift, dive, glow; Pose from; // dive: quanto olha para baixo no meio; glow: clarao neste quadro, 0 a 1
    void Reset() { on = false; at = 0; ms = 0; lift = dive = glow = 0; }
    static bool Near(float d) { return d <= 40.f; }
    void Start(const Pose& f, const float* to, uint32_t t) {
        float x = to[0] - f.pos[0], y = to[1] - f.pos[1], z = to[2] - f.pos[2], d = std::sqrt(x * x + y * y + z * z); bool near_ = Near(d);
        float real = near_ ? 850.f + 6.f * d : 1250.f + 3.f * d; if (real > 1700.f) real = 1700.f;
        ms = (int)(real * cfg.time); if (ms < 1) ms = 1;
        lift = near_ ? .15f + .06f * d : .22f * d; dive = near_ ? 0 : .9f; if (lift > 30.f) lift = 30.f; // perto, so o bastante para nao atravessar ninguem
        from = f; at = t; glow = 0; on = cfg.on != 0;
    }
    // live: a camera normal do jogo neste quadro. speed: velocidade que o jogo deve ter
    bool Step(uint32_t t, const Pose& live, Pose& out, float& speed) {
        speed = 1; glow = 0; if (!on) return false;
        float k = (float)(t - at) / ms; if (k >= 1.f) { on = false; return false; }
        float w = Ease(std::pow(k, .8f)), mid = 4 * w * (1 - w); out = Mix(from, live, w); out.pos[2] += lift * mid; out.pitch -= dive * mid; // arranca rapido e assenta devagar
        float g = k < .42f ? k / .42f : (1 - k) / .58f; glow = cfg.flash * g * g * (3 - 2 * g);
        speed = cfg.slow + (1 - cfg.slow) * Ease((k - .45f) / .55f); return true;
    }
};

// Camera do beijo: como no GTA VI, continua sendo a camera do jogo, sem faixas pretas; so vai para o lado dos dois e gira devagar.
struct Shot {
    bool on; uint32_t at, out; float mid[3], ahead, side; // ahead: angulo para onde o jogador olha; side: 1 = direita dele
    void Reset() { on = false; at = out = 0; }
    void Start(const float* m, float a, float s, uint32_t t) { on = true; at = t; out = 0; for (int i = 0; i < 3; i++) mid[i] = m[i]; ahead = a; side = s; }
    void Leave(uint32_t t) { if (on && !out) out = t ? t : 1; }
    Pose At(float k) const { // k: 0 a 1 ao longo da cena
        float a = ahead - side * (2.3f - .7f * k), r = 2.7f - .25f * k; // comeca por tras do ombro e termina quase de perfil
        return LookFrom(mid[0] + std::cos(a) * r, mid[1] + std::sin(a) * r, mid[2] + .75f, mid[0], mid[1], mid[2] + .3f, 65.f);
    }
    bool Step(uint32_t t, const Pose& live, Pose& o) {
        if (!on) return false;
        float w = Ease((t - at) / 1000.f), k = (t - at) / 9000.f; if (out) { float q = (t - out) / 800.f; if (q >= 1) { on = false; return false; } w *= 1 - Ease(q); }
        o = Mix(live, At(k > 1 ? 1 : k), w); return true;
    }
};

// Carinho: um botao so, que depende de onde os dois estao. Perto da porta de um restaurante, jantar;
// parados, beijo; andando, maos dadas. Quem mexe no jogo e o romance.h.
struct LoveConfig {
    int hands = 1, kiss = 1, dinner = 1, minHands = 35, minKiss = 50, minDinner = 25, price = 60;
    float perMinute = 2.f, kissPoints = 2.f, dinnerPoints = 8.f; int kissEvery = 180000, dinnerEvery = 720000; // perMinute: soma com o normal de estar junto; every: ms ate valer pontos de novo
};
struct LoveInput {
    uint32_t ms; bool key, twice, hold, with, playing, mission, date, outside, cj; // key: beijo ou jantar; twice: flores, danca ou conversa; hold: maos dadas; cj: o jogador e o CJ
    int stars; bool feet, armed, hurt, sprint, clear; float dist, speed, bond; int door, money; // clear: nada entre os dois; door: restaurante perto, ou -1
};
enum LoveAct { LV_NONE, LV_TAKE, LV_LET, LV_KISS, LV_DINNER, LV_FUN };
enum LoveMsg { LM_NONE, LM_TAKEN, LM_CALL, LM_NOT_NOW, LM_STARS, LM_FOOT, LM_FAR, LM_LOW, LM_MONEY, LM_ONLY_CJ, LM_OFF, LM_HINT, LM_DOOR };
struct LoveOut { LoveAct act; LoveMsg msg; int need; };
struct Love {
    LoveConfig cfg; bool on, told, inFeet, inSprint, inWith; uint32_t feetAt, sprintAt, withAt, doorAt, kissAt, dinnerAt; int lastDoor; // on: de maos dadas
    void Reset() { on = inFeet = inSprint = inWith = false; feetAt = sprintAt = withAt = doorAt = kissAt = dinnerAt = 0; lastDoor = -1; } // told continua: a explicacao aparece uma vez por jogo aberto
    static bool Since(bool now, bool& was, uint32_t& at, uint32_t ms, uint32_t wait) { if (!now) { was = false; return false; } if (!was) { was = true; at = ms; } return ms - at >= wait; }
    static int KissKind(float bond) { return bond < 50 ? 1 : bond < 75 ? 2 : 3; }
    float KissPoints(uint32_t ms) { if (kissAt && ms - kissAt < (uint32_t)cfg.kissEvery) return 0; kissAt = ms ? ms : 1; return cfg.kissPoints; }
    float DinnerPoints(uint32_t ms) { if (dinnerAt && ms - dinnerAt < (uint32_t)cfg.dinnerEvery) return 0; dinnerAt = ms ? ms : 1; return cfg.dinnerPoints; }
    LoveMsg Blocked(const LoveInput& in) const {
        if (!in.playing || in.mission || in.date) return LM_NOT_NOW;
        if (!in.with) return LM_CALL;
        if (in.stars) return LM_STARS;
        if (!in.feet) return LM_FOOT;
        return in.dist > 6.f || !in.clear ? LM_FAR : LM_NONE;
    }
    LoveOut Step(const LoveInput& in) {
        bool any = cfg.hands || cfg.kiss || cfg.dinner; if (!any) return {LV_NONE, LM_NONE, 0};
        bool noFeet = Since(!in.feet, inFeet, feetAt, in.ms, 1800), run = Since(in.sprint, inSprint, sprintAt, in.ms, 400), long_ = Since(in.with, inWith, withAt, in.ms, 25000);
        if (on && (!in.with || !in.playing || in.mission || in.date || in.stars || in.armed || in.hurt || in.dist > 12.f || noFeet || run)) { on = false; return {LV_LET, LM_NONE, 0}; }
        bool door = in.door >= 0 && cfg.dinner && in.outside;
        if (in.hold && on) { on = false; return {LV_LET, LM_NONE, 0}; }
        if (!in.key && !in.hold && !in.twice) {
            if (Blocked(in)) return {LV_NONE, LM_NONE, 0};
            if (door && in.cj && in.bond >= cfg.minDinner && in.money >= cfg.price && (in.door != lastDoor || in.ms - doorAt > 180000)) { lastDoor = in.door; doorAt = in.ms; return {LV_NONE, LM_DOOR, 0}; }
            if (long_ && !told && in.bond >= cfg.minHands && (cfg.hands || cfg.kiss)) { told = true; return {LV_NONE, LM_HINT, 0}; }
            return {LV_NONE, LM_NONE, 0};
        }
        if (LoveMsg m = Blocked(in)) return {LV_NONE, m, 0};
        if (in.hold) {
            if (!cfg.hands) return {LV_NONE, LM_OFF, 0};
            if (in.bond < cfg.minHands) return {LV_NONE, LM_LOW, cfg.minHands};
            on = true; return {LV_TAKE, LM_TAKEN, 0};
        }
        if (in.twice) {
            if (!cfg.kiss) return {LV_NONE, LM_OFF, 0};
            if (in.bond < cfg.minHands) return {LV_NONE, LM_LOW, cfg.minHands};
            on = false; return {LV_FUN, LM_NONE, 0};
        }
        if (door) {
            if (!in.cj) return {LV_NONE, LM_ONLY_CJ, 0};
            if (in.bond < cfg.minDinner) return {LV_NONE, LM_LOW, cfg.minDinner};
            if (in.money < cfg.price) return {LV_NONE, LM_MONEY, cfg.price};
            on = false; return {LV_DINNER, LM_NONE, 0};
        }
        if (!cfg.kiss) return {LV_NONE, LM_OFF, 0};
        if (in.bond < cfg.minKiss) return {LV_NONE, LM_LOW, cfg.minKiss};
        on = false; return {LV_KISS, LM_NONE, 0};
    }
};

// De maos dadas: o outro anda ao lado do jogador. O jogo so sabe "seguir", entao o ponto e o passo sao acertados a cada quadro.
struct Walk {
    enum Mode { NONE, WALK, STAND, FETCH };
    Mode mode; float ahead, trim, pace, x, y; bool started, run; // ahead: direcao do jogador, suavizada; x, y: para onde ele vai; pace: velocidade do passo
    void Reset() { mode = NONE; ahead = trim = 0; pace = 1; x = y = 0; started = run = false; }
    // side: 1 = o outro fica a direita. head: angulo do jogador no jogo (0 = norte). Devolve true quando a ordem muda
    bool Step(float dt, const float* me, float head, float speed, const float* it, float side, float gap) {
        if (dt > .1f) dt = .1f;
        if (!started) { started = true; ahead = head; } else ahead = Turn(ahead + Turn(head - ahead) * (1 - std::exp(-dt / .2f)));
        float fx = -std::sin(ahead), fy = std::cos(ahead), sx = me[0] + fy * side * gap - fx * .15f, sy = me[1] - fx * side * gap - fy * .15f; // meio passo atras, como no GTA VI
        float dx = sx - it[0], dy = sy - it[1], off = std::sqrt(dx * dx + dy * dy), back = dx * fx + dy * fy, far_ = std::sqrt((me[0] - it[0]) * (me[0] - it[0]) + (me[1] - it[1]) * (me[1] - it[1]));
        bool still = speed < .4f; Mode was = mode;
        if (mode == FETCH ? far_ > 2.f : far_ > 3.f) mode = FETCH; // alguem no caminho: em vez de andar em linha reta, ela desvia e alcanca
        else if (still && off < (mode == STAND ? .9f : .35f)) mode = STAND;
        else mode = WALK;
        float lead = still ? 0 : 2.f; x = sx + fx * lead; y = sy + fy * lead;
        run = !still && back > (run ? .8f : 1.6f);
        if (mode == WALK && !still && !run) {
            trim += back * dt * .4f; trim = trim > .3f ? .3f : trim < -.3f ? -.3f : trim;
            pace = 1 + trim + back * .8f; pace = pace > 1.5f ? 1.5f : pace < .6f ? .6f : pace;
        } else pace = 1;
        return mode != was;
    }
};

// Maos dadas: onde as duas maos se encontram. Tudo em relacao ao meio do casal; i = 0 jogador, 1 parceiro.
// O ajuste de braco do jogo nao chega exatamente no ponto pedido, entao o erro medido volta no pedido seguinte.
struct Clasp {
    float at[3], fix[2][3], age, bend[2]; bool on; // bend: dobra do cotovelo, em graus
    void Reset() { *this = Clasp(); }
    // bone[i]: tamanho do braco e do antebraco. wide: quanto cada pulso se afasta a mais, para roupas e bracos mais grossos
    void Step(float dt, const float shoulder[2][3], const float hand[2][3], const float bone[2][2], float aim[2][3], float wide = 0) {
        if (dt > .1f) dt = .1f;
        float want[3] = {(shoulder[0][0] + shoulder[1][0]) / 2, (shoulder[0][1] + shoulder[1][1]) / 2, -9}, low[2];
        for (int i = 0; i < 2; i++) { // o mais baixo que os dois bracos alcancam, quase esticados
            float x = want[0] - shoulder[i][0], y = want[1] - shoulder[i][1], r = (bone[i][0] + bone[i][1]) * .97f, down = r * r - x * x - y * y, z = shoulder[i][2] - std::sqrt(down > .01f ? down : .01f);
            low[i] = z; if (z > want[2]) want[2] = z;
        }
        if (!on) { Reset(); on = true; for (int k = 0; k < 3; k++) at[k] = want[k]; }
        age += dt; float soft = 1 - std::exp(-dt * 5);
        for (int k = 0; k < 3; k++) at[k] += (want[k] - at[k]) * soft;
        float ux = shoulder[1][0] - shoulder[0][0], uy = shoulder[1][1] - shoulder[0][1], n = std::sqrt(ux * ux + uy * uy); if (n < .01f) n = .01f;
        for (int i = 0; i < 2; i++) {
            float palm = (i ? .02f + wide : -.02f - wide) / n, goal[3] = {at[0] + ux * palm, at[1] + uy * palm, low[i] > at[2] - .07f ? low[i] : at[2] - .07f}, len = 0; // cada pulso do seu lado; num desnivel, o de quem esta mais baixo fica um pouco abaixo
            for (int k = 0; k < 3; k++) { if (age > .3f) fix[i][k] += (goal[k] - hand[i][k]) * soft; len += fix[i][k] * fix[i][k]; }
            // A dobra sai direto da distancia ate o ombro: esticado, o ajuste do jogo nao dobra o braco e a mao passa do ponto
            float far_ = 0, a = bone[i][0], b = bone[i][1]; for (int k = 0; k < 3; k++) far_ += (goal[k] - shoulder[i][k]) * (goal[k] - shoulder[i][k]);
            far_ = std::sqrt(far_) + .04f; far_ *= far_; // com uma folga, para o braco nao parecer dobrado no plano
            float c = (far_ - a * a - b * b) / (2 * a * b), turn = std::acos(c > 1 ? 1 : c < -1 ? -1 : c) * 57.29578f; turn = turn < 2 ? 2 : turn > 120 ? 120 : turn;
            bend[i] = age <= dt ? turn : bend[i] + (turn - bend[i]) * (1 - std::exp(-dt * 10));
            len = std::sqrt(len); for (int k = 0; k < 3; k++) { if (len > .12f) fix[i][k] *= .12f / len; aim[i][k] = goal[k] + fix[i][k]; }
        }
    }
};

// O braco de uma skin serve para dar as maos? Tamanhos em metros; o CJ tem 0,28 e 0,28. Esqueleto quebrado da zero, enorme ou NaN
inline bool ArmFits(float up, float fore) { return up > .12f && fore > .12f && up < .5f && fore < .5f && up + fore > .32f && up + fore < .82f; }
// Decide quando desistir de mexer os bracos. fit: 1 = medida boa, 0 = ainda sem medida, -1 = ruim
struct ArmGuard {
    bool off; int models[2]; uint32_t badAt;
    void Reset() { off = false; models[0] = models[1] = -1; badAt = 0; }
    void Pair(int a, int b) { if (a != models[0] || b != models[1]) { Reset(); models[0] = a; models[1] = b; } badAt = 0; } // skin nova: tenta outra vez
    // Devolve true uma vez, quando desiste
    bool Step(uint32_t ms, int fit) {
        if (off || fit > 0) { badAt = 0; return false; }
        if (!badAt) { badAt = ms ? ms : 1; return false; }
        if (ms - badAt < (fit < 0 ? 500u : 3000u)) return false;
        off = true; return true;
    }
};

// Restaurantes do jogo: a cena de encontro que combina com cada um e o lugar dela
struct Food { const char *scene, *a, *b; int area; float x, y, z; }; // a, b: objetos trocados na cena
static const Food FOOD[] = {
    {"DATE1A", "GFPIZ1", "GFPIZ2", 5, 370.f, -125.f, 1001.52f}, {"DATE1A", "BURG_PA", "BURG_GA", 10, 367.891f, -67.591f, 1001.516f}, {"DATE2A", nullptr, nullptr, 9, 374.478f, -8.415f, 1002.86f},
    {"DATE3A", nullptr, nullptr, 4, 449.41f, -86.72f, 1000.53f}, {"DATE4A", nullptr, nullptr, 5, 449.41f, -108.24f, 1000.528f}, {"DATE3A", nullptr, nullptr, 1, 678.028f, -452.9f, -24.444f},
    {"DATE5A", nullptr, nullptr, 1, 445.381f, -14.147f, 1001.731f}, {"DATE5A", nullptr, nullptr, 6, 441.871f, -60.839f, 1000.675f}};
enum { PIZZA, BURGER, CHICKEN, DINER1, DINER2, TRUCK, REST1, REST2 };
struct Door { int food; float x, y, z; };
static const Door DOOR[] = {
    {DINER2, -206, 1062.21f, 18.83f}, {DINER2, -53.87f, 1189.17f, 18.41f}, {DINER2, 291.97f, -195.46f, .85f}, {DINER2, 2863.23f, -1439.44f, 10.01f}, {DINER2, -1700.01f, 1380.49f, 6.2f}, {DINER2, -2524.11f, 1216.16f, 36.45f}, {DINER2, 2368.06f, 1983.19f, 10},
    {DINER1, -1941.72f, 2379.54f, 48.7f}, {DINER1, 386.92f, -1817.79f, 6.9f}, {DINER1, 1376.89f, 2327.79f, 9.82f}, {TRUCK, 681.58f, -473.42f, 15.59f}, {REST2, -857.94f, 1535.56f, 21.63f}, {REST2, -1887.43f, 749.59f, 44.47f},
    {REST1, 419.19f, -1428.71f, 31.9f}, {REST1, -2463.06f, 132.29f, 34.2f}, {REST1, 2489.87f, 2065.15f, 9.85f}, {REST1, 1693.19f, 2209.13f, 10.02f},
    {CHICKEN, 172.73f, 1176.68f, 13.77f}, {CHICKEN, -1213.71f, 1830.46f, 40.93f}, {CHICKEN, -2155.03f, -2460.28f, 29.85f}, {CHICKEN, 2419.95f, -1509.8f, 23.16f}, {CHICKEN, 2397.83f, -1898.65f, 12.71f}, {CHICKEN, 928.53f, -1352.77f, 12.43f},
    {CHICKEN, -1815.84f, 618.68f, 34.3f}, {CHICKEN, -2671.53f, 258.34f, 3.65f}, {CHICKEN, 2638.58f, 1671.18f, 10.02f}, {CHICKEN, 2393.18f, 2041.66f, 9.85f}, {CHICKEN, 2838.43f, 2407.26f, 10.06f}, {CHICKEN, 2102.69f, 2228.76f, 10.06f},
    {PIZZA, 1367.27f, 248.39f, 18.62f}, {PIZZA, 2333.43f, 75.05f, 25.73f}, {PIZZA, 203.33f, -202.53f, .6f}, {PIZZA, 2105.32f, -1806.49f, 12.69f}, {PIZZA, -1808.69f, 945.86f, 23.86f}, {PIZZA, -1721.13f, 1359.01f, 6.2f}, {PIZZA, 2638.58f, 1849.97f, 10.02f},
    {PIZZA, 2756.01f, 2477.05f, 10.06f}, {PIZZA, 2351.89f, 2532.19f, 9.82f}, {PIZZA, 2083.49f, 2224.2f, 10.06f}, {BURGER, 811.98f, -1616.02f, 12.62f}, {BURGER, 1199.13f, -918.07f, 42.32f}, {BURGER, -1912.27f, 828.03f, 34.56f}, {BURGER, -2336.95f, -166.65f, 34.36f},
    {BURGER, -2356.48f, 1008.01f, 49.9f}, {BURGER, 2366.74f, 2071.02f, 9.82f}, {BURGER, 2472.68f, 2033.88f, 9.82f}, {BURGER, 2169.86f, 2795.79f, 9.9f}, {BURGER, 1872.24f, 2072.07f, 9.82f}, {BURGER, 1158.43f, 2072.02f, 9.82f}};
inline int DoorNear(float x, float y, float z, float range) {
    int best = -1; float r = range * range;
    for (int i = 0; i < (int)(sizeof DOOR / sizeof *DOOR); i++) { float a = DOOR[i].x - x, b = DOOR[i].y - y, c = DOOR[i].z - z, d = a * a + b * b + c * c; if (d < r) { r = d; best = i; } }
    return best;
}

// O parceiro ao volante, com o jogador de passageiro. Regras do autor do mod: com estrelas ele foge;
// sem estrelas, vai ao ponto marcado no mapa e para la; sem ponto, passeia devagar.
struct PilotInput { uint32_t ms; bool driving; int stars; bool mark; float mx, my, x, y, speed; }; // speed em metros por segundo
enum PilotAct { PI_NONE, PI_WANDER, PI_FLEE, PI_GOTO, PI_STOP, PI_REVERSE, PI_RELEASE };
struct Pilot {
    PilotAct mode; uint32_t slowAt, reverseAt, backMs; int backs; bool slow; float tx, ty, left; // backs: res seguidas, para mudar de lado
    void Reset() { mode = PI_NONE; slowAt = reverseAt = backMs = 0; backs = 0; slow = false; tx = ty = left = 0; }
    PilotAct Order(PilotAct a) { mode = a; slow = false; return a; }
    PilotAct Step(const PilotInput& in) {
        if (!in.driving) { if (mode == PI_NONE) return PI_NONE; Reset(); return PI_RELEASE; }
        if (mode == PI_REVERSE && in.ms - reverseAt < backMs && in.ms >= reverseAt) return PI_NONE;
        float d = std::sqrt((in.mx - in.x) * (in.mx - in.x) + (in.my - in.y) * (in.my - in.y));
        bool moved = std::fabs(in.mx - tx) + std::fabs(in.my - ty) > 5.f; PilotAct want;
        if (in.stars) want = PI_FLEE;
        else if (in.mark) want = d < 20.f || (mode == PI_STOP && !moved) ? PI_STOP : PI_GOTO;
        else want = mode == PI_STOP || (mode == PI_GOTO && left < 60.f) ? PI_STOP : PI_WANDER; // o jogo pode apagar o ponto na chegada
        if (want == PI_GOTO) left = d;
        if (want != mode || (want == PI_GOTO && moved)) { if (in.mark) { tx = in.mx; ty = in.my; } return Order(want); }
        if (mode == PI_STOP || in.speed > (mode == PI_FLEE ? 2.5f : 1.5f)) { slow = false; return PI_NONE; }
        if (!slow) { slow = true; slowAt = in.ms; return PI_NONE; }
        if (in.ms - slowAt >= (mode == PI_FLEE ? 1750u : 7000u)) { // preso: da re e tenta de novo; se prender outra vez logo depois, para um lado e depois para o outro
            backs = reverseAt && in.ms - reverseAt < 12000 ? backs + 1 : 0; backMs = backs ? 2250 : 1500; reverseAt = in.ms; return Order(PI_REVERSE);
        }
        return PI_NONE;
    }
};

// Na fuga, uma ajuda para ganhar velocidade: so andando para a frente, ja acelerando e abaixo de 26 m/s. Devolve o fator da velocidade.
inline float FleePush(float speed, float before, float ahead) { return speed > 3.f && speed < 26.f && speed >= before - .3f && ahead > .95f ? 1.06f : 1.f; }

// Parceiro a pe longe demais para o grupo do jogo: vem correndo ate chegar perto
struct Fetch {
    float from = 40.f, to = 15.f, close = 3.f; // a partir de quantos metros ela vem correndo, e ate quantos
    bool on, asked; uint32_t at, start; // asked: o jogador chamou; ela vem ate mais perto
    void Reset() { on = asked = false; at = start = 0; }
    void Ask(uint32_t ms) { on = asked = true; at = ms - 5000; start = ms; }
    enum Act { NONE, GO, NEAR_ };
    Act Step(uint32_t ms, bool can, float dist) {
        if (!can) { bool was = on; Reset(); return was ? NEAR_ : NONE; }
        float stop = !asked ? to : ms - start > 20000 ? 40.f : close; // sem caminho ate aqui, o grupo cuida do resto
        if (!on ? dist <= from : dist > stop && ms - at < 5000) return NONE;
        if (on && dist <= stop) { Reset(); return NEAR_; }
        on = true; at = ms; return GO;
    }
};

// Vem correndo mas nao sai do lugar, ou passa tempo demais em outro piso: nao ha caminho em linha reta
struct Lost {
    bool on; uint32_t at, since; float x, y;
    void Reset() { on = false; at = since = 0; x = y = 0; }
    bool Step(uint32_t ms, bool coming, float dist, float px, float py, float pz, float goalZ) {
        if (!coming || dist < 15.f) { Reset(); return false; }
        if (!on) { on = true; since = at = ms; x = px; y = py; return false; }
        if ((px - x) * (px - x) + (py - y) * (py - y) > 36.f) { at = ms; x = px; y = py; }
        return ms - at >= 6000 || (ms - since >= 15000 && std::fabs(pz - goalZ) > 4.f);
    }
};

// O lugar do jogador no mapa da cidade. Dentro de uma loja ou casa, vale a porta: os interiores ficam em outras coordenadas, longe dali
struct Street {
    bool known; float x, y;
    void Reset() { known = false; x = y = 0; }
    // outside: na rua, sem estar passando por uma porta. Devolve false quando a porta ainda nao e conhecida
    bool Step(bool outside, float px, float py) { if (outside) { known = true; x = px; y = py; } return known; }
};

// Portas: o interior fica em outro lugar do mapa, com outro numero de area. Quem estava perto quando o jogador entrou ou saiu passa junto.
struct Doors {
    bool on, near_, passed; uint32_t tryAt, since; int area;
    void Reset() { on = near_ = passed = false; tryAt = since = 0; area = -1; }
    // moving: o jogo ainda esta passando pela porta. free_: junto, a pe, sem ordem de esperar. Devolve true quando e hora de tentar traze-lo
    bool Step(uint32_t ms, bool moving, int mine, int his, bool free_, float dist) {
        if (area < 0) area = mine;
        bool apart = mine != his || (passed && near_ && dist > 30.f); // de um interior para outro, o numero da area pode ser o mesmo
        if (!free_) { near_ = on = passed = false; if (!moving) area = mine; return false; }
        if (!moving && !apart) { area = mine; on = passed = false; near_ = dist < 40.f; return false; }
        if (moving) { passed = true; return false; }
        if (!on) { on = near_ || !mine; since = ms; tryAt = 0; if (!on) return false; } // longe na hora de entrar: espera do lado de fora, como antes. Na rua, quem ficou dentro sempre sai
        if (tryAt && ms - tryAt < 300) return false;
        tryAt = ms ? ms : 1; return true;
    }
};

// O R3 do jogo. A pe, olha para tras; num veiculo, comeca os bicos (taxi, ambulancia, bombeiros, vigilante...), e a missao desfaz a troca.
// Num atalho ele nunca chega ao jogo. No veiculo, sozinho: um toque curto; com companhia: so segurando, de proposito; com a namorada: nunca.
struct Shock {
    enum Who { ALONE, COMPANY, GIRL };
    uint32_t at, tapUntil, comboAt; bool down, combo;
    void Reset() { *this = Shock(); }
    // Devolve true quando o jogo deve receber o botao
    bool Step(uint32_t ms, bool r3, bool arrow, bool inCar, Who who) {
        if (r3) {
            if (!down) { down = true; combo = false; at = ms; tapUntil = 0; }
            if (arrow) { combo = true; comboAt = ms ? ms : 1; }
            if (combo) return false;
            return inCar ? who != GIRL && ms - at >= 1500 : ms - at >= 300;
        }
        if (down) { down = false; if (inCar && who == ALONE && !combo && ms - at < 400 && (!comboAt || ms - comboAt > 3000)) tapUntil = ms + 300; }
        if (tapUntil && (int)(tapUntil - ms) > 0 && inCar && who == ALONE) return true;
        tapUntil = 0; return false;
    }
};

// Quem estava no mesmo carro desce junto. Ficar so vale quando a troca de personagem deixou cada um no seu lugar
struct GetOff {
    bool shared, on; uint32_t at, since; // shared: estavam no mesmo carro; on: a ordem de descer foi dada
    void Reset() { shared = on = false; at = since = 0; }
    enum Act { NONE, ORDER, OUT_, CANCEL };
    void Ask(uint32_t ms) { on = true; at = ms - 4000; } // o jogador chamou
    Act Step(uint32_t ms, bool playerIn, bool mateIn, bool together) {
        if (!mateIn) { bool was = on; Reset(); return was ? OUT_ : NONE; }
        if (together) { bool was = on; Reset(); shared = true; since = ms; return was ? CANCEL : NONE; }
        if (!on && shared && !playerIn && ms - since >= 300) { on = true; at = ms - 4000; }
        if (!on || ms - at < 4000) return NONE;
        at = ms; return ORDER;
    }
};

// Afastar e chamar: key manda ela se afastar e esperar (ou desfaz), call chama de volta
struct StayInput { uint32_t ms; bool key, call, with, can, feet, inCar, hurt; float dist, toGoal; };
enum StayAct { ST_NONE, ST_AWAY, ST_STAND, ST_COME };
enum StayMsg { SY_NONE, SY_WAIT, SY_COME, SY_HURT, SY_CAR, SY_NOT_NOW };
struct StayOut { StayAct act; StayMsg msg; };
struct Stay {
    enum State { FOLLOW, GOING, WAIT };
    State st; uint32_t since;
    void Reset() { st = FOLLOW; since = 0; }
    StayOut Step(const StayInput& in) {
        if (!in.with) { Reset(); return {ST_NONE, SY_NONE}; }
        if (st != FOLLOW && in.inCar) Reset(); // alguem a pos num veiculo
        if (in.key || in.call) {
            if (!in.can) return {ST_NONE, SY_NOT_NOW};
            if (in.call || st != FOLLOW) { Reset(); return {ST_COME, SY_COME}; }
            if (in.inCar) return {ST_NONE, SY_CAR};
            if (!in.feet) return {ST_NONE, SY_NOT_NOW};
            st = GOING; since = in.ms; return {ST_AWAY, SY_WAIT};
        }
        if (st != FOLLOW && in.hurt) { Reset(); return {ST_COME, SY_HURT}; }
        if (st == GOING && (in.toGoal < 1.2f || in.ms - since > 10000)) { st = WAIT; since = in.ms; return {ST_STAND, SY_NONE}; }
        return {ST_NONE, SY_NONE};
    }
};
// O toque curto e o segurado no mesmo botao. now: sem ninguem junto, o toque vale na hora
struct Press {
    bool down, used; uint32_t at;
    enum Kind { NONE, SHORT, LONG_ };
    Kind Step(uint32_t ms, bool is, bool now) {
        bool was = down; down = is;
        if (is && !was) { at = ms; used = now; return now ? SHORT : NONE; }
        if (used) return NONE;
        if (is && ms - at >= 3000) { used = true; return LONG_; }
        return !is && was ? SHORT : NONE;
    }
};

// Um toque ou dois. O primeiro so espera um instante para saber se vem o segundo
struct Taps {
    bool down, open; uint32_t at;
    int Step(uint32_t ms, bool is) {
        bool hit = is && !down; down = is;
        if (hit && open && ms - at <= 350) { open = false; return 2; }
        if (hit) { open = true; at = ms; return 0; }
        if (open && ms - at > 350) { open = false; return 1; }
        return 0;
    }
};
// Segurar o botao de entrar no carro: banco do passageiro. O toque curto chega ao jogo ao soltar
struct Ride {
    bool down, used; uint32_t at, tapUntil;
    enum Out { PASS, HIDE, SEAT, TAP }; // TAP: o jogo recebe o toque
    Out Step(uint32_t ms, bool is, bool can) {
        if (!can && !down) { tapUntil = 0; return PASS; }
        if (is) {
            tapUntil = 0; if (!down) { down = true; used = false; at = ms; }
            if (!used && can && ms - at >= 450) { used = true; return SEAT; }
            return HIDE;
        }
        if (down) { down = false; tapUntil = used ? 0 : ms + 100; }
        if (tapUntil && (int)(tapUntil - ms) > 0) return TAP;
        tapUntil = 0; return PASS;
    }
};

// Carro pegando fogo com o motorista do jogo ao volante: freia, os dois saem e se afastam. O pavio (5 s no jogo) espera a saida.
// Com o jogador ao volante, nada muda.
struct FireInput { uint32_t ms; bool burning, playerIn, mateIn, aiDrove; float speed; };
enum FireAct { FI_NONE, FI_BRAKE, FI_EXIT, FI_AWAY, FI_DONE };
struct Fire {
    enum State { OFF, BRAKE, EXIT, AWAY };
    State st; uint32_t start, since;
    void Reset() { st = OFF; start = since = 0; }
    bool Active() const { return st >= BRAKE; }
    bool HoldFuse(uint32_t ms) const { return (st == BRAKE || st == EXIT) && ms - start < 9000; }
    FireAct To(State s, FireAct a, uint32_t ms) { st = s; since = ms; return a; }
    FireAct Step(const FireInput& in) {
        switch (st) {
        case OFF:
            if (!in.burning || !in.playerIn || !in.aiDrove) break;
            start = in.ms; return To(BRAKE, FI_BRAKE, in.ms);
        case BRAKE:
            if (!in.burning || (!in.playerIn && !in.mateIn)) return To(AWAY, FI_AWAY, in.ms);
            if (in.speed < 2.f || in.ms - since >= 2500) return To(EXIT, FI_EXIT, in.ms);
            break;
        case EXIT:
            if (!in.burning || (!in.playerIn && !in.mateIn) || in.ms - start >= 9000) return To(AWAY, FI_AWAY, in.ms);
            if (in.ms - since >= 3000) return To(EXIT, FI_EXIT, in.ms); // alguem nao saiu: pede de novo
            break;
        case AWAY: if (in.ms - since >= 6000) { Reset(); return FI_DONE; } break;
        }
        return FI_NONE;
    }
};

// Atalho do controle: nomes separados por + ("R3+ESQUERDA"). Devolve 0 se desligado e -1 se houver nome desconhecido.
enum { PAD_LT = 0x10000, PAD_RT = 0x20000 }; // gatilhos nao tem bit proprio no XInput
inline int ParsePad(const char* s) {
    static const struct { const char* name; int bit; } names[] = {
        {"CIMA", 1}, {"BAIXO", 2}, {"ESQUERDA", 4}, {"DIREITA", 8}, {"START", 0x10}, {"BACK", 0x20}, {"L3", 0x40}, {"R3", 0x80},
        {"LB", 0x100}, {"RB", 0x200}, {"L1", 0x100}, {"R1", 0x200}, {"L2", PAD_LT}, {"R2", PAD_RT}, {"SHARE", 0x20}, {"A", 0x1000}, {"B", 0x2000}, {"X", 0x4000}, {"Y", 0x8000}, {"LT", PAD_LT}, {"RT", PAD_RT}, {"NAO", 0},
        {"UP", 1}, {"DOWN", 2}, {"LEFT", 4}, {"RIGHT", 8}, {"ARRIBA", 1}, {"ABAJO", 2}, {"IZQUIERDA", 4}, {"DERECHA", 8}, {"NO", 0}, {"NONE", 0}};
    int mask = 0;
    while (*s) {
        char w[12]; int n = 0;
        for (; *s && *s != '+'; s++) if (*s != ' ' && *s != '\t') { if (n == 11) return -1; w[n++] = *s >= 'a' && *s <= 'z' ? *s - 32 : *s; }
        w[n] = 0; if (*s) s++;
        int bit = -1;
        for (auto& k : names) { int i = 0; while (w[i] && w[i] == k.name[i]) i++; if (!w[i] && !k.name[i]) { bit = k.bit; break; } }
        if (bit < 0) return -1;
        mask |= bit;
    }
    return mask;
}

// Testemunhas: sem policial vendo, um crime so vira estrela se alguem viu e conseguiu ligar
enum CrimeKind { CRIME_PASS, CRIME_SERIOUS, CRIME_MINOR }; // PASS: o jogo cuida como sempre; MINOR: conta, mas ninguem liga por isso
static CrimeKind KindOf(int type) {
    switch (type) {
    case 2: case 4: case 6: case 10: case 12: case 13: case 15: case 16: case 17: case 18: case 20: return CRIME_SERIOUS; // ferir, atirar, roubar carro, atropelar, incendiar, explodir
    case 7: case 8: case 9: case 21: case 22: return CRIME_MINOR; // sinal vermelho, batidas, velocidade, apontar a arma
    default: return CRIME_PASS; // contra policiais, ou so o barulho do tiro
    }
}
struct WitnessConfig { int on = 1; float range = 30.f, secFlee = 3.f, secCall = 8.f, secScare = 1.5f; int most = 3, unseen = 0; }; // unseen: 0 = nenhuma estrela, 1 = menos estrelas, 2 = como no jogo
enum WitnessAct { WA_NONE, WA_CALL, WA_DONE, WA_QUIET, WA_DOWN, WA_AIM, WA_RUN };
struct Witness {
    enum { FREE, FLEE, CALL };
    int st, ref; float t, scare; bool aimed; Saw saw;
    // present: ainda existe no mapa. Quem fugiu para longe termina a ligacao
    WitnessAct Step(const WitnessConfig& c, float dt, bool present, bool alive, bool aim, bool hurt) {
        if (st == FREE) return WA_NONE;
        if (present && !alive) { st = FREE; return WA_DOWN; }
        if (hurt && st == CALL) t = 0; // apanhou: comeca a ligacao de novo
        if (present && aim) { // com a arma apontada ninguem liga
            scare += dt; if (scare >= c.secScare) { st = FREE; return WA_QUIET; }
            if (!aimed) { aimed = true; return WA_AIM; }
            return WA_NONE;
        }
        if (aimed) { aimed = false; return WA_RUN; }
        scare -= dt / 2; if (scare < 0) scare = 0;
        t += dt;
        if (st == FLEE && t >= c.secFlee) { st = CALL; t = 0; return WA_CALL; }
        if (st == CALL && t >= c.secCall) { st = FREE; return WA_DONE; }
        return WA_NONE;
    }
};
struct Crime { bool on; int type; uint32_t id; float x, y, z; bool care; uint32_t ms, look; int seen; }; // care: a policia quase nao liga; seen: bit n = a testemunha n viu
struct CrimeList {
    static const int MAX = 12;
    static uint32_t Open(int type) { return type == 6 ? 4500 : 2000; } // por este tempo, quem se virar para o lugar ainda ve; no roubo de carro, o motorista precisa sair primeiro
    Crime c[MAX];
    void Reset() { for (auto& i : c) i = Crime(); }
    Crime* Add(int type, uint32_t id, float x, float y, float z, bool care, uint32_t ms) { // repetido ou sem vaga: nada novo
        Crime* f = nullptr;
        for (auto& i : c) { if (i.on && i.type == type && i.id == id) return nullptr; if (!i.on && !f) f = &i; }
        if (f) *f = Crime{true, type, id, x, y, z, care, ms, ms, 0};
        return f;
    }
    void Leave(int who) { for (auto& i : c) if (i.on && i.seen) { i.seen &= ~(1 << who); if (!i.seen) i.on = false; } } // a ultima que viu se calou
    int Of(int who) const { int m = 0; for (int i = 0; i < MAX; i++) if (c[i].on && (c[i].seen >> who & 1)) m |= 1 << i; return m; }
};

// Vem correndo e parou de andar: ha algo na frente. Primeiro escalar, depois dar a volta, depois as calcadas do jogo; so entao ela pode reaparecer perto
struct Detour {
    enum State { RUN, CLIMB, ROUND, NODES }; enum Act { NONE, TRY, AGAIN }; // TRY: escolher outra saida (Begin diz qual); AGAIN: voltar a correr ate o jogador
    bool on; State st; uint32_t last, since, at, slideAt; float x, y, ax, ay, lx, ly, gain; int tries, all, still; // still: ordens seguidas sem sair do lugar
    void Reset() { on = false; still = 0; st = RUN; last = since = at = slideAt = 0; x = y = ax = ay = lx = ly = gain = 0; tries = all = 0; }
    void Begin(State s, uint32_t ms) { st = s; since = at = slideAt = ms; gain = 0; }
    bool Tired() const { return on && (tries >= 6 || all >= 8); } // all: tentativas seguidas, mesmo andando de um lado para o outro
    bool Jammed() const { return still >= 2 && still % 2 == 0; } // duas ordens e nem um passo: nao e um muro. Alguem encostado ou outra tarefa por cima da ordem
    // task: ainda esta escalando; left: quanto falta para o ponto da volta
    // gx, gy: o jogador. Correr sem chegar mais perto por 4 segundos (raspando num muro) tambem e estar presa
    Act Step(uint32_t ms, bool coming, bool task, float px, float py, float left, float gx, float gy) {
        if (!coming) { Reset(); return NONE; }
        if (!on) { Reset(); on = true; at = slideAt = ms; x = ax = lx = px; y = ay = ly = py; return NONE; }
        auto Far = [&](float fx, float fy, float d) { return (px - fx) * (px - fx) + (py - fy) * (py - fy) > d * d; };
        float dx = gx - px, dy = gy - py, len = std::sqrt(dx * dx + dy * dy); if (len > .1f) gain += ((px - lx) * dx + (py - ly) * dy) / len;
        lx = px; ly = py;
        if (Far(ax, ay, 12.f)) { ax = px; ay = py; tries = 0; }
        if (st == CLIMB) { if (ms - since < 700 || (task && ms - since < 7000)) return NONE; Begin(RUN, ms); x = px; y = py; return AGAIN; }
        if ((st == ROUND && (left < 1.6f || ms - since > 6000)) || (st == NODES && ms - since > (len > 45.f ? 20000u : 9000u))) { Begin(RUN, ms); x = px; y = py; return AGAIN; }
        bool slides = false;
        if (st == RUN && ms - slideAt >= 4000) { slides = gain < 6.f && len > 12.f; slideAt = ms; gain = 0; }
        if (Far(x, y, .8f)) { x = px; y = py; at = ms; still = 0; if (!slides) return NONE; }
        if (!slides && ms - at < (still > 1 ? 1800u : 1000u)) return NONE; // depois de duas ordens sem efeito, mais tempo para a proxima
        if (ms - last > 15000) all = 0;
        at = last = ms; tries++; all++; still = slides ? 0 : still + 1; return TRY;
    }
};

// Ficou para tras e o jogador foi de carro: pega um carro e vai atras
struct HuntInput { uint32_t ms; bool can, feet, driver, player, seen, gone; float dist, speed, x, y, px, py; }; // driver: ela esta ao volante; player: o jogador esta num veiculo; speed: do jogador, em m/s; gone: o jogo ja tirou o chao de perto dela
struct Hunt {
    enum State { OFF, ENTER, DRIVE, LEAVE };
    enum Act { NONE, FIND, GO, BACK, CLOSER, STOP, DONE, DROP }; // FIND: procurar carro (o resultado chega em Found); BACK: dar re; CLOSER: por o carro mais perto; DROP: largar tudo sem ordem
    State st; uint32_t since, at, movedAt, wait; float x, y, gx, gy; int stuck;
    void Reset() { st = OFF; since = at = movedAt = wait = 0; x = y = gx = gy = 0; stuck = 0; }
    void Go(State s, uint32_t ms) { st = s; since = ms; at = 0; movedAt = ms; stuck = 0; }
    void Found(bool yes, uint32_t ms) { if (yes) Go(ENTER, ms); else at = ms; }
    Act Step(const HuntInput& in) {
        if (!in.can) { bool was = st != OFF; Reset(); return was ? DROP : NONE; }
        if (st == OFF) {
            bool away = in.player && in.speed > 6.f; // numeros do autor do mod: 100 m se ele sai dirigindo, 200 m a pe
            bool want = in.feet && (in.dist > (away ? 100.f : 200.f) || in.gone);
            if (!want) { if (!since || !in.player || in.dist < 100.f) since = 0; return NONE; } // um semaforo no caminho nao recomeca a conta
            if (!since) since = in.ms;
            if (in.ms - since < 1500 || in.ms - at < 1500 || (wait && in.ms - wait < 6000)) return NONE;
            return FIND;
        }
        if (st == ENTER) {
            if (in.driver) { Go(DRIVE, in.ms); x = in.x; y = in.y; }
            else if (in.ms - since > 14000 || (in.dist < 20.f && in.speed < 2.f)) { Reset(); wait = in.ms; return DONE; }
            else return NONE;
        }
        if (st == DRIVE) {
            if (!in.driver) { Reset(); wait = in.ms; return DONE; } // tiraram ela do carro
            if (in.dist < 16.f && (in.speed < 3.f || !in.player)) { Go(LEAVE, in.ms); return STOP; }
            float mx = in.x - x, my = in.y - y;
            if (mx * mx + my * my > 9.f || (in.speed < 3.f && in.dist < 22.f)) { x = in.x; y = in.y; movedAt = in.ms; stuck = stuck > 0 && mx * mx + my * my > 400.f ? 0 : stuck; }
            if (!in.seen && (in.dist > 170.f || stuck >= 3) && in.ms - since > 3000) { since = movedAt = in.ms; stuck = 0; at = 0; return CLOSER; }
            if (in.ms - movedAt > 5000) { movedAt = in.ms; at = in.ms; stuck++; return BACK; }
            float tx = in.px - gx, ty = in.py - gy;
            if (!at || (in.ms - at > 1500 && tx * tx + ty * ty > 100.f) || in.ms - at > 6000) { at = in.ms; gx = in.px; gy = in.py; return GO; }
            return NONE;
        }
        if (!in.driver || in.ms - since > 6000) { Reset(); return DONE; }
        return NONE;
    }
    // Perto, acompanha; longe, corre
    static float Speed(float dist, float target) { float v = dist > 70.f ? std::max(target + 14.f, 24.f) : dist > 30.f ? std::max(target + 6.f, 15.f) : target * .85f; return v < 10.f ? 10.f : v > 45.f ? 45.f : v; }
};
