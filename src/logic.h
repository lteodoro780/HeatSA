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
enum Event { EV_NONE, EV_ZONE, EV_CAR_MARKED, EV_CAR_CLEAN, EV_RECOGNISED_CAR, EV_RECOGNISED_LOOK, EV_LOOK_CLEAN, EV_PARTNER };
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
    uint32_t lastMs, lostAt, skipUntil; int lookHold; bool started, caught, missionChase;

    void Reset() {
        for (auto& i : z) i = Zone();
        for (auto& i : c) i = HotCar();
        for (auto& i : k) i = Clue();
        mate = Clue();
        for (int i = 0; i < ICONS; i++) { known[i] = seen[i] = false; cleaned[i] = 0; }
        suspicion = 0; prevStars = maxStars = 0; lastClock = -1; crimeX = crimeY = 0;
        lastMs = lostAt = skipUntil = 0; lookHold = 0; started = caught = missionChase = false;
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
            h->on = false; h = nullptr; o.ev = EV_CAR_CLEAN; if (known[SEEN_CAR]) cleaned[SEEN_CAR]++;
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
            if (in.stars > maxStars) { maxStars = in.stars; crimeX = in.x; crimeY = in.y; }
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
                else { Escape(); if (cfg.useZone) o.ev = EV_ZONE; o.end = END_ESCAPED; }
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
        prevStars = in.stars;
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
            if (in.dist <= cfg.leaveDist) far_ = false;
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
            if (!in.ok || !in.otherOk || in.dist > cfg.maxDist) return To(CJ, SW_HERE, SM_IS_CJ, in.ms);
            return To(CJ, SW_CJ, SM_IS_CJ, in.ms);
        }
        return {SW_NONE, SM_NONE};
    }
};

// Onde comeca a fileira de icones, nas medidas da tela original (640x448): logo abaixo das estrelas, com folga de 3.
// O jogo sobe as estrelas em 12 enquanto a vida maxima for menor que 101 (0x588B60). A letra do jogo tem 18 de altura por escala.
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

// Camera da troca: sai de onde esta e vai para tras do outro personagem
struct GlideConfig { int on = 1; float slow = .45f; }; // slow: velocidade do jogo durante a passagem
struct GlidePlan { float pos[3], look[3]; int ms; };    // ms do relogio do jogo, que anda mais devagar na camera lenta
inline GlidePlan PlanGlide(const GlideConfig& c, const float* from, const float* at, const float* ahead, const float* speed, bool car) { // ahead: direcao de frente; speed em m/s
    float dx = at[0] - from[0], dy = at[1] - from[1], dz = at[2] - from[2], d = std::sqrt(dx * dx + dy * dy + dz * dz);
    float real = 450.f + 9.f * d; float top = d > 60.f ? 1200.f : 950.f; if (real > top) real = top;
    GlidePlan p; p.ms = (int)(real * c.slow); float t = p.ms / 1000.f, back = car ? 7.f : 3.4f;
    for (int i = 0; i < 3; i++) p.look[i] = at[i] + speed[i] * t; // no carro, a camera chega onde ele vai estar
    p.pos[0] = p.look[0] - ahead[0] * back; p.pos[1] = p.look[1] - ahead[1] * back; p.pos[2] = p.look[2] + (car ? 2.3f : 1.1f);
    p.look[2] += car ? .9f : .6f; return p;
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
    bool on; uint32_t at;
    void Reset() { on = false; at = 0; }
    enum Act { NONE, GO, NEAR_ };
    Act Step(uint32_t ms, bool can, float dist) {
        if (!can) { bool was = on; Reset(); return was ? NEAR_ : NONE; }
        if (!on ? dist <= 40.f : dist > 15.f && ms - at < 5000) return NONE;
        if (on && dist <= 15.f) { Reset(); return NEAR_; }
        on = true; at = ms; return GO;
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
        {"LB", 0x100}, {"RB", 0x200}, {"A", 0x1000}, {"B", 0x2000}, {"X", 0x4000}, {"Y", 0x8000}, {"LT", PAD_LT}, {"RT", PAD_RT}, {"NAO", 0}};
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
