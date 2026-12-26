// Escolhe um telhado perto da porta para quem cobre a saida de longe. Nao usa nada do jogo: World diz o que ha embaixo e se ha linha livre
#pragma once
struct RoofPick { bool ok = false; Vec at = {}; float height = 0, dist = 0, score = 0; int seen = 0, rays = 0; }; // at: no telhado, na altura dos pes
struct RoofRules { float minH = 4.f, maxH = 22.f, minD = 14.f, maxD = 60.f; };

// World: bool Top(x, y, altoZ, baixoZ, float& z) = a superficie mais alta; bool Clear(a, b); bool Road(p) = pista elevada
template <class World> RoofPick FindRoof(World& w, const Vec& street, float deg, const RoofRules& r = RoofRules()) {
    RoofPick best; float a = deg / 57.29578f, fx = -__builtin_sinf(a), fy = __builtin_cosf(a), up = street.z + 100.f;
    // De onde o jogador deve conseguir ver: a porta, a camera atras dele e a rua em frente
    Vec eyes[6]; const float at[6][3] = {{0, 0, 1.6f}, {1.f, 0, 2.6f}, {6.f, 0, 1.6f}, {12.f, 0, 1.6f}, {6.f, 8.f, 1.6f}, {6.f, -8.f, 1.6f}};
    for (int i = 0; i < 6; i++) eyes[i] = {street.x + fx * at[i][0] - fy * at[i][1], street.y + fy * at[i][0] + fx * at[i][1], street.z + at[i][2]};
    for (float d = r.minD; d <= r.maxD; d += 2.f) for (int n = (int)(6.283f * d / 2.2f), i = 0; i < n; i++) {
        float t = 6.2832f * i / n, x = __builtin_cosf(t), y = __builtin_sinf(t), front = x * fx + y * fy; Vec p = {street.x + x * d, street.y + y * d, 0};
        w.rays++; if (!w.Top(p.x, p.y, up, street.z + r.minH, p.z)) continue;
        float h = p.z - street.z; if (h > r.maxH || h * 1.1f > d) continue;
        // De frente para quem sai, nem alto nem longe demais. A conta so vale os testes caros se puder ganhar
        float score = front * 4.f - (d > 25.f ? (d - 25.f) / 6.f : 0) - (h > 12.f ? (h - 12.f) / 4.f : 0) - (h < 5.f ? 1.f : 0);
        if (best.ok && score + 9.f <= best.score) continue;
        bool flat = true; for (int k = 0; flat && k < 8; k++) { float z, c = .8f * __builtin_cosf(k * .7854f), s = .8f * __builtin_sinf(k * .7854f); w.rays++; flat = w.Top(p.x + c, p.y + s, up, street.z + r.minH, z) && z - p.z < .35f && p.z - z < .35f; }
        if (!flat) continue;
        bool edge = false; float z0 = p.z; // telhado acaba em parede; morro e ladeira descem aos poucos
        for (float k = 1.f; !edge && k <= 14.f; k += 1.f) { float z; w.rays++; if (!w.Top(p.x - x * k, p.y - y * k, up, street.z - 6.f, z)) z = street.z - 6.f; edge = z0 - z > 2.5f; z0 = z; }
        if (!edge) continue;
        int seen = 0; Vec chest = {p.x, p.y, p.z + 1.2f}, head = {p.x, p.y, p.z + 1.6f};
        for (int k = 0; k < 6; k++) { w.rays += 2; if (w.Clear(eyes[k], chest) && w.Clear(eyes[k], head)) seen++; else if (k == 0) break; } // da porta e obrigatorio
        if (!seen) continue;
        score += seen * 1.5f; if ((!best.ok || score > best.score) && !w.Road(p)) { best.ok = true; best.at = p; best.height = h; best.dist = d; best.score = score; best.seen = seen; }
    }
    best.rays = w.rays; return best;
}
