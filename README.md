# HeatSA

Mod para GTA San Andreas (PC, versão 1.0 US) em que a polícia lembra do jogador depois da fuga e as namoradas do CJ podem ser chamadas, controladas e levadas junto.

*A GTA San Andreas mod (PC, 1.0 US) that gives the police a memory and makes CJ's girlfriends playable. In-game text in English, Spanish and Portuguese. Manuals: [English](docs/README.txt), [Español](docs/LEEME.txt).*

**[Vídeo da v1.1](https://youtu.be/DBEk7YB8IVA)** · **[Baixar no LibertyCity](https://libertycity.net/files/file251197.html)** · **[Baixar no Nexus Mods](https://www.nexusmods.com/gtasanandreas/mods/3287)**

| | |
| --- | --- |
| ![Estrelas e ícones das pistas](docs/imagens/estrelas-e-icones.jpg) | ![Zona vermelha no mapa](docs/imagens/zona-vermelha-no-mapa.jpg) |
| ![Troca de personagem](docs/imagens/troca-de-personagem.jpg) | ![Mãos dadas](docs/imagens/maos-dadas.jpg) |

## O que faz

- **Zonas quentes:** a área do crime fica marcada no mapa, com tamanho e duração conforme as estrelas.
- **Pistas:** a polícia reconhece rosto, roupa, carro, arma e cúmplice. Trocar de roupa ou pintar o carro apaga a pista correspondente.
- **Parceira jogável:** dá para trocar de personagem a pé ou no carro, e o CJ dirige a fuga.
- **Três idiomas:** textos do jogo em português, inglês e espanhol.
- **Progresso por save:** o estado do mod fica em um arquivo próprio para cada save do jogo.

A lista completa, os comandos e os limites conhecidos estão no [LEIA-ME](docs/LEIA-ME.txt).

## Como o código está organizado

O mod é um `.asi` (uma DLL de 32 bits carregada pelo jogo), escrito em C++17 e sem depender de CLEO.

| Arquivo | Conteúdo |
| --- | --- |
| `src/logic.h` | Regras do mod, sem dependência do jogo |
| `src/HeatSA.cpp` | Ligação com o jogo: memória, desvios de função, desenho, comandos e saves |
| `src/romance.h` | Mãos dadas, beijo, jantar e outras interações no jogo |
| `src/texts.h` | Textos do jogo em português, inglês e espanhol |
| `src/test.cpp` | Testes automáticos das regras e dos textos |
| `src/icons.py` | Gera `icons.h`, com os ícones do mod |
| `src/HeatSA.ini` | Configurações |

## Compilar e testar

Testes das regras, em qualquer sistema com g++:

```sh
cd src
g++ test.cpp -o testes && ./testes
```

O mod, com MinGW de 32 bits:

```sh
cd src
i686-w64-mingw32-g++ -std=c++17 -O2 -shared -static -mstackrealign -fno-exceptions -fno-rtti -s HeatSA.cpp -o HeatSA.asi -Wl,--kill-at
```

Para instalar, copie `HeatSA.asi` e `HeatSA.ini` para `modloader\HeatSA`, na pasta do jogo. É preciso ter um ASI Loader e o Mod Loader.

## Estado dos testes

A versão publicada é a v1.1.15. O mod foi testado em um só computador. Parte das funções só rodou em simulação, e o [LEIA-ME](docs/LEIA-ME.txt) diz quais.

## Autoria e uso de IA

O código, os ícones e os textos foram feitos com inteligência artificial (Claude, da Anthropic). As ideias, as decisões e os testes no jogo são de theosx, autor do mod.

As novidades românticas e a câmera da troca partiram de sugestões de Junnin Fixed, nos comentários do LibertyCity.

Este repositório não contém arquivos do jogo nem de outros mods. As imagens são capturas de tela do jogo. Projeto gratuito de fã, sem ligação com a Rockstar Games nem com a Take-Two.
