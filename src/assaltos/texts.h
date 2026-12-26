// Textos que aparecem na tela. A chave e o portugues: T("...") devolve o texto no idioma escolhido. Sem acentos, por causa da fonte do jogo.
// Os %s e %d precisam ser os mesmos, na mesma ordem, nas tres colunas (test.cpp confere)
#pragma once
enum Lang { LANG_PT, LANG_EN, LANG_ES, LANGS };
static int lang = LANG_PT;
static const char* const TEXTS[][LANGS] = {
    {"hora", "hour", "hora"},
    {"horas", "hours", "horas"},
    {"CIMA", "UP", "ARRIBA"},
    {"BAIXO", "DOWN", "ABAJO"},
    {"ESQUERDA", "LEFT", "IZQUIERDA"},
    {"DIREITA", "RIGHT", "DERECHA"},
    {"Esta lanchonete ja foi assaltada. O caixa volta a encher em ~y~%d %s~w~.", "This place was already robbed. The register fills up again in ~y~%d %s~w~.", "Este local ya fue asaltado. La caja se vuelve a llenar en ~y~%d %s~w~."},
    {"~r~Assalto!~w~ Mantenha a mira no atendente. %s", "~r~Robbery!~w~ Keep aiming at the clerk. %s", "~r~Asalto!~w~ Sigue apuntando al empleado. %s"},
    {"Ela cobre voce, e o alarme demora mais.", "She covers you, and the alarm takes longer.", "Ella te cubre y la alarma tarda mas."},
    {"~r~O alarme tocou!~w~ ~g~$%d~w~ no bolso. Fuja: a ~g~%s~w~%s", "~r~The alarm went off!~w~ You got ~g~$%d~w~. Run: ~g~%s~w~%s", "~r~Sono la alarma!~w~ Tienes ~g~$%d~w~. Huye: ~g~%s~w~%s"},
    {"~r~O alarme tocou!~w~ Dinheiro no bolso: ~g~$%d~w~. Fuja!", "~r~The alarm went off!~w~ Money taken: ~g~$%d~w~. Run!", "~r~Sono la alarma!~w~ Dinero en el bolsillo: ~g~$%d~w~. Huye!"},
    {"Voce tirou a mira do atendente e ele parou de entregar: ~g~$%d~w~. Saia antes que chamem a policia.", "You stopped aiming at the clerk, so no more money: ~g~$%d~w~. Leave before they call the police.", "Dejaste de apuntar al empleado y ya no entrega mas: ~g~$%d~w~. Sal antes de que llamen a la policia."},
    {"O caixa esta vazio: ~g~$%d~w~. Saia antes que chamem a policia.", "The register is empty: ~g~$%d~w~. Leave before they call the police.", "La caja esta vacia: ~g~$%d~w~. Sal antes de que llamen a la policia."},
    {"O atendente ligou para a policia.", "The clerk called the police.", "El empleado llamo a la policia."},
    {"Segure a seta ~y~%s~w~ para tirar a bandana.", "Hold D-pad ~y~%s~w~ to take off the bandana.", "Manten la cruceta ~y~%s~w~ para quitarte la bandana."},
    {"Aperte ~y~%c~w~ para tirar a bandana.", "Press ~y~%c~w~ to take off the bandana.", "Pulsa ~y~%c~w~ para quitarte la bandana."},
    {"A ~g~Barbara~w~ segura a policia: o alarme demora mais.", "~g~Barbara~w~ holds off the police: the alarm takes longer.", "~g~Barbara~w~ retiene a la policia: la alarma tarda mas."},
    {"A ~g~Helena~w~ sobe num telhado com a sniper.", "~g~Helena~w~ takes a rooftop with the sniper rifle.", "~g~Helena~w~ sube a un tejado con el rifle de francotirador."},
    {"A ~g~Helena~w~ cobre a saida de longe.", "~g~Helena~w~ covers the exit from a distance.", "~g~Helena~w~ cubre la salida desde lejos."},
    {"A ~g~Michelle~w~ vai esperar no carro de fuga.", "~g~Michelle~w~ will wait in the getaway car.", "~g~Michelle~w~ va a esperar en el auto de fuga."},
    {"A ~g~Katie~w~ espera la fora para cuidar de voce.", "~g~Katie~w~ waits outside to patch you up.", "~g~Katie~w~ espera afuera para curarte."},
    {"A ~g~Millie~w~ sabe onde fica o dinheiro: rende mais.", "~g~Millie~w~ knows where the money is: you get more.", "~g~Millie~w~ sabe donde esta el dinero: ganas mas."},
    {"A ~g~Denise~w~ segura a porta.", "~g~Denise~w~ holds the door.", "~g~Denise~w~ vigila la puerta."},
    {"Saia antes do alarme.", "Leave before the alarm.", "Sal antes de la alarma."},
    {" esta no telhado.", " is on the roof.", " esta en el tejado."},
    {" cobre a saida.", " covers the exit.", " cubre la salida."},
    {" espera no carro.", " waits in the car.", " espera en el auto."},
    {" espera para cuidar de voce.", " waits to patch you up.", " espera para curarte."},
    {"A ~g~Helena~w~ esta no telhado com a sniper. Ela so desce quando voce estiver longe.", "~g~Helena~w~ is on the roof with the sniper rifle. She only comes down when you are far away.", "~g~Helena~w~ esta en el tejado con el rifle de francotirador. Solo baja cuando estes lejos."},
    {"A ~g~%s~w~ esta segurando a policia. Fuja!", "~g~%s~w~ is holding off the police. Run!", "~g~%s~w~ esta frenando a la policia. Huye!"},
    {"A ~g~Michelle~w~ espera no carro ligado, a %d metros. Siga a marca no mapa.", "~g~Michelle~w~ is in the car with the engine on, %d meters away. Follow the mark on the map.", "~g~Michelle~w~ espera en el auto en marcha, a %d metros. Sigue la marca del mapa."},
    {"A ~g~Michelle~w~ deixou um carro ligado na rua, a %d metros. Siga a marca no mapa.", "~g~Michelle~w~ left a car running on the street, %d meters away. Follow the mark on the map.", "~g~Michelle~w~ dejo un auto en marcha en la calle, a %d metros. Sigue la marca del mapa."},
    {"A ~g~Katie~w~ cuidou dos ferimentos e trouxe um colete.", "~g~Katie~w~ treated your wounds and brought you body armor.", "~g~Katie~w~ curo tus heridas y te trajo un chaleco."},
};
static const char* T(const char* pt) {
    if (lang == LANG_PT) return pt;
    for (auto& t : TEXTS) { const char *a = t[LANG_PT], *b = pt; while (*a && *a == *b) a++, b++; if (*a == *b) return t[lang]; }
    return pt;
}
// PT, EN, ES ou AUTO, que segue o idioma do Windows e usa ingles quando nao e nenhum dos tres. system: numero primario do idioma do Windows
static int ParseLang(const char* v, int system) {
    char a = v[0] & ~32, b = a ? v[1] & ~32 : 0;
    return a == 'P' && b == 'T' ? LANG_PT : a == 'E' && b == 'N' ? LANG_EN : a == 'E' && b == 'S' ? LANG_ES : system == 0x16 ? LANG_PT : system == 0x0A ? LANG_ES : LANG_EN;
}
