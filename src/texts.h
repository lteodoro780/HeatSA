// Textos que aparecem na tela. O codigo usa sempre o portugues como chave: T("...") devolve o texto no idioma escolhido.
// Um idioma novo e mais uma coluna aqui e mais um nome em ParseLang. Sem acentos: a fonte do jogo usa outra tabela de caracteres.
// Os %s e %d precisam ser os mesmos, na mesma ordem, em todas as colunas (test.cpp confere).
#pragma once

enum Lang { LANG_PT, LANG_EN, LANG_ES, LANGS };
static int lang = LANG_PT;

static const char* const TEXTS[][LANGS] = {
    // palavras soltas
    {"A ", "", ""}, {"O ", "", ""}, {"O CJ", "CJ", "CJ"}, {"a ~r~%s~w~", "~r~%s~w~", "~r~%s~w~"}, {"o ~r~CJ~w~", "~r~CJ~w~", "~r~CJ~w~"}, {" e ", " and ", " y "},
    {"distante", "distant", "distante"}, {"proxima", "close", "cercana"}, {"apaixonada", "in love", "enamorada"}, {"inseparavel", "inseparable", "inseparable"},
    // vinculo
    {"Vinculo com a %s: ~g~%d~w~ de 100. Passe tempo com ela para aumentar.", "Bond with %s: ~g~%d~w~ of 100. Spend time with her to raise it.", "Vinculo con %s: ~g~%d~w~ de 100. Pasa tiempo con ella para subirlo."},
    {"Agora cada namorada tem o seu ~g~vinculo~w~ e pode ser chamada pela lista.", "Each girlfriend now has her own ~g~bond~w~ and can be called from the list.", "Ahora cada novia tiene su ~g~vinculo~w~ y puedes llamarla desde la lista."},
    {"Vinculo com a %s: ~g~%d~w~ de 100 (%s).", "Bond with %s: ~g~%d~w~ of 100 (%s).", "Vinculo con %s: ~g~%d~w~ de 100 (%s)."},
    {"Vinculo com a %s: ~g~%d~w~ de 100 (+%d).", "Bond with %s: ~g~%d~w~ of 100 (+%d).", "Vinculo con %s: ~g~%d~w~ de 100 (+%d)."},
    {"A %s sente a sua falta. Saia com ela em ate ~r~%d horas~w~ ou o vinculo vai cair.", "%s misses you. See her within ~r~%d hours~w~ or the bond will drop.", "%s te echa de menos. Queda con ella antes de ~r~%d horas~w~ o el vinculo bajara."},
    {"%s sentem a sua falta. Saia com elas ou o vinculo ~r~vai cair~w~.", "%s miss you. See them or the bond ~r~will drop~w~.", "%s te echan de menos. Queda con ellas o el vinculo ~r~bajara~w~."},
    {"O vinculo com a %s caiu para ~r~%d~w~. Faz tempo que voces nao saem.", "The bond with %s dropped to ~r~%d~w~. You have not gone out in a while.", "El vinculo con %s bajo a ~r~%d~w~. Hace tiempo que no salen."},
    {"O vinculo ~r~caiu~w~ com %s. Faz tempo que voces nao saem.", "The bond ~r~dropped~w~ with %s. You have not gone out in a while.", "El vinculo ~r~bajo~w~ con %s. Hace tiempo que no salen."},
    // chamar
    {"%s: ~g~ja estou indo~w~! Espere por perto.", "%s: ~g~on my way~w~! Wait nearby.", "%s: ~g~ya voy~w~! Espera cerca."},
    {"A ~g~%s~w~ chegou. ~y~%s~w~: ela espera; segurando, vai embora.", "~g~%s~w~ is here. ~y~%s~w~: she waits; hold it and she leaves.", "~g~%s~w~ ya llego. ~y~%s~w~: ella espera; si lo mantienes, se va."},
    {"A %s foi embora.", "%s left.", "%s se fue."},
    {"A %s ficou para tras e foi embora.", "%s was left behind and went home.", "%s se quedo atras y se fue."},
    {"A %s foi embora por causa da missao.", "%s left because of the mission.", "%s se fue por la mision."},
    {"A %s foi parar no hospital. Ela volta a atender em ~r~%d horas~w~.", "%s is in the hospital. She will answer again in ~r~%d hours~w~.", "%s esta en el hospital. Volvera a contestar en ~r~%d horas~w~."},
    {"Voce ainda nao tem namorada para chamar.", "You have no girlfriend to call yet.", "Aun no tienes novia a quien llamar."},
    {"A %s nao quer sair agora. Vinculo: ~r~%d~w~, precisa de %d.", "%s does not want to go out now. Bond: ~r~%d~w~, needs %d.", "%s no quiere salir ahora. Vinculo: ~r~%d~w~, necesita %d."},
    {"A %s nao conseguiu chegar ate aqui. Ligue de um lugar com calcada.", "%s could not get here. Call from a place with a sidewalk.", "%s no pudo llegar hasta aqui. Llama desde un lugar con acera."},
    {"A %s ainda esta se recuperando. Faltam ~r~%d horas~w~.", "%s is still recovering. ~r~%d hours~w~ left.", "%s aun se esta recuperando. Faltan ~r~%d horas~w~."},
    {"A %s ja esta com voce.", "%s is already with you.", "%s ya esta contigo."},
    {"Nao da para ligar agora.", "You cannot call right now.", "No puedes llamar ahora."},
    {"A %s ja esta vindo.", "%s is already on her way.", "%s ya viene en camino."},
    {"Ligar para", "Call", "Llamar a"},
    {"Cima e baixo escolhe, direita liga", "Up and down to pick, right to call", "Arriba y abajo elige, derecha llama"},
    {"Numero liga, a mesma tecla fecha", "Number to call, same key to close", "Numero llama, la misma tecla cierra"},
    // trocar de personagem
    {"O CJ dirige e voce atira da janela. ~y~%s~w~ volta para ele.", "CJ drives and you shoot from the window. ~y~%s~w~ switches back to him.", "CJ conduce y tu disparas desde la ventana. ~y~%s~w~ vuelve a el."},
    {"Voce e a ~g~%s~w~. ~y~%s~w~ volta para o CJ.", "You are ~g~%s~w~. ~y~%s~w~ switches back to CJ.", "Eres ~g~%s~w~. ~y~%s~w~ vuelve a CJ."},
    {"Chame uma namorada primeiro, com ~y~%s~w~.", "Call a girlfriend first, with ~y~%s~w~.", "Llama primero a una novia, con ~y~%s~w~."},
    {"Para jogar com a %s o vinculo precisa ser %d. Agora: ~r~%d~w~.", "To play as %s the bond must be %d. Now: ~r~%d~w~.", "Para jugar con %s el vinculo debe ser %d. Ahora: ~r~%d~w~."},
    {"Neste veiculo nao da para trocar.", "You cannot switch in this vehicle.", "En este vehiculo no se puede cambiar."},
    {"Para trocar, os dois precisam estar no chao ou sentados no carro.", "To switch, both must be on the ground or seated in the car.", "Para cambiar, los dos deben estar en el suelo o sentados en el auto."},
    {"A %s esta longe demais para trocar.", "%s is too far away to switch.", "%s esta demasiado lejos para cambiar."},
    {"Voce voltou para o CJ: missoes e encontros sao so com ele.", "You are CJ again: missions and dates are only for him.", "Volviste a CJ: las misiones y las citas son solo con el."},
    {"Voce voltou para o CJ. So da para salvar com ele.", "You are CJ again. Only he can save the game.", "Volviste a CJ. Solo se puede guardar con el."},
    {"A %s vai ficar ~r~%d horas~w~ sem atender. Voce voltou para o CJ.", "%s will not answer for ~r~%d hours~w~. You are CJ again.", "%s no contestara durante ~r~%d horas~w~. Volviste a CJ."},
    {"O CJ caiu! Voce voltou para ele, muito ferido.", "CJ went down! You are him again, badly hurt.", "CJ cayo! Volviste a el, muy herido."},
    {"O CJ esta muito ferido! Voltando para ele.", "CJ is badly hurt! Switching back to him.", "CJ esta muy herido! Volviendo a el."},
    {"Nao da para trocar agora.", "You cannot switch right now.", "No se puede cambiar ahora."},
    // esperar e seguir
    {"%s%s vai esperar aqui.", "%s%s will wait here.", "%s%s va a esperar aqui."},
    {"%s%s esta vindo.", "%s%s is coming.", "%s%s ya viene."},
    {"%s%s foi ~r~atacado~w~ e esta voltando.", "%s%s was ~r~attacked~w~ and is coming back.", "%s%s fue ~r~atacado~w~ y esta volviendo."},
    {"%s%s foi ~r~atacada~w~ e esta voltando.", "%s%s was ~r~attacked~w~ and is coming back.", "%s%s fue ~r~atacada~w~ y esta volviendo."},
    {"Dentro do carro nao da para afastar.", "You cannot do that inside the car.", "Dentro del auto no se puede hacer eso."},
    {"%s%s ja espera no carro. ~y~%s~w~ chama.", "%s%s is already waiting in the car. ~y~%s~w~ to call.", "%s%s ya espera en el auto. ~y~%s~w~ llama."},
    {"Agora nao da.", "Not right now.", "Ahora no se puede."},
    // ajuda de cada uma
    {"A ~g~Denise~w~ atira mais longe e com melhor mira da janela do carro.", "~g~Denise~w~ shoots farther and more accurately from the car window.", "~g~Denise~w~ dispara mas lejos y con mejor punteria desde la ventana del auto."},
    {"A ~g~Michelle~w~ conserta o carro: com ela junto, fique parado por 3 segundos sem estrelas.", "~g~Michelle~w~ repairs the car: with her along, stay still for 3 seconds with no stars.", "~g~Michelle~w~ repara el auto: con ella al lado, quedate quieto 3 segundos sin estrellas."},
    {"A ~g~Helena~w~ traz municao para as suas armas quando chega.", "~g~Helena~w~ brings ammo for your weapons when she arrives.", "~g~Helena~w~ trae municion para tus armas cuando llega."},
    {"Com a ~g~Barbara~w~ por perto, a policia esquece voce mais rapido.", "With ~g~Barbara~w~ nearby, the police forget you faster.", "Con ~g~Barbara~w~ cerca, la policia te olvida mas rapido."},
    {"A ~g~Katie~w~ cura voce aos poucos quando nao ha luta nem policia.", "~g~Katie~w~ slowly heals you when there is no fighting and no police.", "~g~Katie~w~ te cura poco a poco cuando no hay pelea ni policia."},
    {"A ~g~Millie~w~ consegue dinheiro de vez em quando.", "~g~Millie~w~ gets you some money now and then.", "~g~Millie~w~ consigue dinero de vez en cuando."},
    {"Este carro esta mal. Pare por 3 segundos e a ~g~Michelle~w~ conserta.", "This car is in bad shape. Stop for 3 seconds and ~g~Michelle~w~ will repair it.", "Este auto esta mal. Para 3 segundos y ~g~Michelle~w~ lo repara."},
    {"A ~g~Michelle~w~ consertou o carro.", "~g~Michelle~w~ repaired the car.", "~g~Michelle~w~ reparo el auto."},
    {"A Millie conseguiu ~g~$%d~w~ para voce.", "Millie got you ~g~$%d~w~.", "Millie consiguio ~g~$%d~w~ para ti."},
    {"A ~g~Helena~w~ trouxe municao para as suas armas.", "~g~Helena~w~ brought ammo for your weapons.", "~g~Helena~w~ trajo municion para tus armas."},
    // salvar
    {"O jogo ~r~nao foi salvo~w~: salve com o CJ.", "The game ~r~was not saved~w~: save as CJ.", "El juego ~r~no se guardo~w~: guarda con CJ."},
    {"HeatSA: o Heat ~r~nao foi salvo~w~ neste save.", "HeatSA: the Heat ~r~was not saved~w~ with this save.", "HeatSA: el Heat ~r~no se guardo~w~ en esta partida."},
    // policia
    {"Os tiras marcaram este ~r~carro~w~ e viram voce com %s.", "The cops marked this ~r~car~w~ and saw you with %s.", "La policia marco este ~r~auto~w~ y te vio con %s."},
    {"Os tiras viram voce com %s. Juntos, voces sao reconhecidos mais rapido.", "The cops saw you with %s. Together you are recognized faster.", "La policia te vio con %s. Juntos, los reconocen mas rapido."},
    {"Zona quente em ~r~vermelho~w~ no mapa. Troque de roupa e de carro antes de voltar.", "Hot zone in ~r~red~w~ on the map. Change your clothes and your car before going back.", "Zona caliente en ~r~rojo~w~ en el mapa. Cambia de ropa y de auto antes de volver."},
    {"O carro esta ~g~limpo~w~, mas os tiras ainda lembram de ~r~voce~w~. Troque de roupa antes de voltar a zona em ~r~vermelho~w~.", "The car is ~g~clean~w~, but the cops still remember ~r~you~w~. Change your clothes before going back to the ~r~red~w~ zone.", "El auto esta ~g~limpio~w~, pero la policia aun ~r~te~w~ recuerda. Cambia de ropa antes de volver a la zona en ~r~rojo~w~."},
    {"Os tiras marcaram este ~r~carro~w~.", "The cops marked this ~r~car~w~.", "La policia marco este ~r~auto~w~."},
    {"Pintura nova: este carro esta ~g~limpo~w~.", "New paint: this car is ~g~clean~w~.", "Pintura nueva: este auto esta ~g~limpio~w~."},
    {"Os tiras reconheceram o seu ~r~carro~w~!", "The cops recognized your ~r~car~w~!", "La policia reconocio tu ~r~auto~w~!"},
    {"Os tiras ~r~reconheceram~w~ voce!", "The cops ~r~recognized~w~ you!", "La policia te ~r~reconocio~w~!"},
    {"Visual novo: os tiras perderam uma ~g~pista~w~.", "New look: the cops lost a ~g~clue~w~.", "Nuevo aspecto: la policia perdio una ~g~pista~w~."},
    // testemunhas
    {"rosto", "face", "cara"},
    {"roupa", "clothes", "ropa"},
    {"carro", "car", "auto"},
    {"arma", "weapon", "arma"},
    {"A testemunha ~r~ligou~w~ para a policia. Ela viu: ~y~%s~w~.", "The witness ~r~called~w~ the police. They saw your: ~y~%s~w~.", "El testigo ~r~llamo~w~ a la policia. Vio: ~y~%s~w~."},
    {"A testemunha ~r~ligou~w~ para a policia, mas nao viu voce direito.", "The witness ~r~called~w~ the police, but did not see you well.", "El testigo ~r~llamo~w~ a la policia, pero no te vio bien."},
    {"Alguem viu o crime e vai ~r~ligar~w~ para a policia. Mire na testemunha para ela ficar quieta.", "Someone saw the crime and will ~r~call~w~ the police. Aim at the witness to keep them quiet.", "Alguien vio el crimen y va a ~r~llamar~w~ a la policia. Apunta al testigo para que se calle."},
    {"Alguem viu o crime e vai ~r~ligar~w~ para a policia. Impeca a ligacao ou fuja.", "Someone saw the crime and will ~r~call~w~ the police. Stop the call or get away.", "Alguien vio el crimen y va a ~r~llamar~w~ a la policia. Evita la llamada o huye."},
    {"Uma testemunha vai ~r~ligar~w~ para a policia!", "A witness is going to ~r~call~w~ the police!", "Un testigo va a ~r~llamar~w~ a la policia!"},
    {"Ninguem mais vai contar: a policia ~g~nao foi chamada~w~.", "Nobody is going to tell: the police ~g~were not called~w~.", "Nadie va a contar nada: la policia ~g~no fue llamada~w~."},
    // carinho
    {"Os bracos desta ~y~skin~w~ nao permitem dar as maos. Voces andam lado a lado.", "The arms of this ~y~skin~w~ do not allow holding hands. You walk side by side.", "Los brazos de esta ~y~skin~w~ no permiten darse la mano. Caminan lado a lado."},
    {"O restaurante nao abriu agora. Tente de novo mais tarde.", "The restaurant did not open now. Try again later.", "El restaurante no abrio ahora. Intentalo mas tarde."},
    {"O jantar foi otimo.", "Dinner was great.", "La cena estuvo genial."},
    {"~y~%s~w~ de novo solta as maos.", "~y~%s~w~ again to let go.", "~y~%s~w~ otra vez para soltar."},
    {"~y~%s~w~: beijo; dois toques, surpresa. ~y~%s~w~: maos dadas.", "~y~%s~w~: kiss; tap twice for a surprise. ~y~%s~w~: hold hands.", "~y~%s~w~: beso; dos toques, sorpresa. ~y~%s~w~: tomarse de la mano."},
    {"~y~%s~w~: jantar com a %s por ~g~$%d~w~.", "~y~%s~w~: dinner with %s for ~g~$%d~w~.", "~y~%s~w~: cena con %s por ~g~$%d~w~."},
    {"O CJ esta longe ou ocupado agora.", "CJ is far away or busy right now.", "CJ esta lejos u ocupado ahora."},
    {"A %s esta longe ou ocupada agora. ~y~%s~w~ chama.", "%s is far away or busy right now. ~y~%s~w~ to call.", "%s esta lejos u ocupada ahora. ~y~%s~w~ llama."},
    {"Com a policia atras, agora nao.", "Not now, the police are after you.", "Ahora no, la policia te persigue."},
    {"Os dois precisam estar a pe.", "Both of you must be on foot.", "Los dos deben estar a pie."},
    {"Tem algo entre voces.", "Something is between you.", "Hay algo entre ustedes."},
    {"%s esta longe demais.", "%s is too far away.", "%s esta demasiado lejos."},
    {"A %s ainda nao quer. Vinculo: ~r~%d~w~, precisa de %d.", "%s does not want to yet. Bond: ~r~%d~w~, needs %d.", "%s aun no quiere. Vinculo: ~r~%d~w~, necesita %d."},
    {"O jantar custa ~r~$%d~w~.", "Dinner costs ~r~$%d~w~.", "La cena cuesta ~r~$%d~w~."},
    {"Para jantar, volte para o CJ.", "To have dinner, switch back to CJ.", "Para cenar, vuelve a CJ."},
};
static const char* const DIRECTIONS[][LANGS] = {{"CIMA", "UP", "ARRIBA"}, {"BAIXO", "DOWN", "ABAJO"}, {"ESQUERDA", "LEFT", "IZQUIERDA"}, {"DIREITA", "RIGHT", "DERECHA"}};

static const char* T(const char* pt) __attribute__((format_arg(1)));
static const char* T(const char* pt) {
    if (lang == LANG_PT) return pt;
    for (auto& t : TEXTS) { const char *a = t[LANG_PT], *b = pt; while (*a && *a == *b) a++, b++; if (*a == *b) return t[lang]; }
    return pt; // sem traducao, melhor o portugues do que nada
}
// PT, EN, ES ou AUTO, que segue o idioma do Windows e usa ingles quando nao e nenhum dos tres. system: numero primario do idioma do Windows
static int ParseLang(const char* v, int system) {
    char a = v[0] & ~32, b = a ? v[1] & ~32 : 0;
    return a == 'P' && b == 'T' ? LANG_PT : a == 'E' && b == 'N' ? LANG_EN : a == 'E' && b == 'S' ? LANG_ES : system == 0x16 ? LANG_PT : system == 0x0A ? LANG_ES : LANG_EN;
}
// Nome do atalho como aparece na tela: "R3+BAIXO" ou "R3+DOWN", qualquer que seja o idioma usado no ini
static const char* PadName(const char* typed) {
    static char out[64]; int n = 0, start = 0; // start: onde comeca a palavra atual
    for (;; typed++) {
        char c = *typed; if (c == ' ' || c == '\t') continue;
        if (c && c != '+') { if (n < 50) out[n++] = c >= 'a' && c <= 'z' ? c - 32 : c; continue; }
        const char* word = nullptr;
        for (auto& d : DIRECTIONS) for (auto w : d) { int i = 0; while (w[i] && start + i < n && w[i] == out[start + i]) i++; if (!w[i] && start + i == n) word = d[lang]; }
        if (word) for (n = start; *word; ) out[n++] = *word++;
        if (!c || n >= 50) break;
        out[n++] = '+'; start = n;
    }
    out[n] = 0; return out;
}
