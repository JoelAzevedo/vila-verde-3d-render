# Vila Verde 3D render

O centro de Vila Verde, no distrito de Braga, em 3D e à escala real.<br>
The centre of Vila Verde, in the district of Braga, Portugal, in 3D at real size.

**[Português](#português)** · **[English](#english)**

**Descarregar / Download:** [Windows (.exe)](https://github.com/JoelAzevedo/vila-verde-3d-render/raw/downloads/latest/vila-verde-windows.exe) ·
[browser (.zip)](https://github.com/JoelAzevedo/vila-verde-3d-render/raw/downloads/latest/vila-verde-browser.zip) ·
[todas as versões / all versions](CHANGELOG.md)

![A biblioteca e a praça a norte dela / The library and the square to the north of it](docs/images/library.jpg)

| | |
|---|---|
| ![A igreja matriz no seu adro elevado / The parish church on its terrace](docs/images/church.jpg) | ![Os plátanos antigos da avenida / The old plane trees of the avenue](docs/images/avenue.jpg) |
| ![A Praça do Município com os canteiros, a câmara municipal e a biblioteca / Praça do Município with its beds, the town hall and the library](docs/images/town.jpg) | ![A praça à luz dos candeeiros / The square by lamp light](docs/images/evening.jpg) |
| ![Casas da Praça da República / Houses on Praça da República](docs/images/houses.jpg) | ![A rotunda junto à biblioteca, com os muros, as sebes e os jardins das casas / The roundabout by the library with the walls, hedges and gardens of the houses](docs/images/crossing.jpg) |
| ![Uma casa antiga com a pintura a cair, na Praça de Santo António / An old house losing its paint on Praça de Santo António](docs/images/street.jpg) | ![A Praça da República vista de cima / Praça da República from above](docs/images/roofs.jpg) |

![O círculo completo de 2 km / The whole 2 km circle](docs/images/overview.jpg)

## Português

O centro de Vila Verde como modelo 3D à escala real: uma unidade no programa é um metro na vila. O modelo tem o centro na
biblioteca municipal e termina exatamente a 2000 m dela.

Está escrito em C++17 com OpenGL. Pode sobrevoar a vila ou andar pelas ruas, mudar a hora e a data e medir distâncias.

Ao abrir, o programa pergunta se quer continuar em português ou em inglês. Enquanto carrega, mostra factos da história da
vila; as fontes de cada um estão em [docs/DATA.md](docs/DATA.md#history-on-the-start-screen).

![O programa a carregar, com um facto da história da vila](docs/images/start-pt.jpg)

### Descarregar

| | Ficheiro | Como se abre |
|---|---|---|
| **Windows** | [vila-verde-windows.exe](https://github.com/JoelAzevedo/vila-verde-3d-render/raw/downloads/latest/vila-verde-windows.exe), 24 MB | Duplo clique. Não se instala nada. Precisa do Windows 10 ou 11 de 64 bits e de uma placa gráfica com OpenGL 3.3. |
| **Navegador** | [vila-verde-browser.zip](https://github.com/JoelAzevedo/vila-verde-3d-render/raw/downloads/latest/vila-verde-browser.zip), 18 MB | Abra o `.zip` e faça duplo clique na página que está lá dentro. Funciona no Chrome, no Edge e no Firefox, mesmo sem internet. O Safari ainda não foi experimentado. |

Estes dois links dão sempre a versão mais recente. As versões numeradas, com os links de cada uma e o que mudou, estão em
[CHANGELOG.md](CHANGELOG.md). O número da versão aparece no programa ao carregar em `H`.

- O repositório é privado, por isso os links só funcionam com sessão iniciada no GitHub, numa conta com acesso a ele.
- O programa não tem assinatura digital. Na primeira vez, o Windows pode avisar que protegeu o PC: carregue em «Mais
  informações» e depois em «Executar mesmo assim».

### O que é real e o que é estimado

| Parte do modelo | De onde vem |
|---|---|
| Ruas, caminhos, ribeiros, campos de jogos, linhas elétricas, paragens de autocarro, nomes | **Do mapa.** OpenStreetMap. A largura das ruas segue o tipo de rua, menos em 11 ruas do centro, medidas na fotografia aérea oficial de 2025 e em imagens ao nível da rua. Sobreposta a essa fotografia, acerta nos lancis do centro em quase todo o lado. Dois cruzamentos da avenida dos plátanos estão tapados pelas árvores na fotografia aérea e foram deslocados cerca de 4 m, com base em imagens ao nível da rua. |
| Contornos de 4736 edifícios | **Do mapa.** 109 vêm do OpenStreetMap, 1118 foram traçados à vista sobre a fotografia aérea de 2025, sobretudo no centro e onde faltavam nas outras fontes, e 3509 foram traçados automaticamente pela Microsoft e publicados pela Overture Maps. Os automáticos podem ter um desvio de 3 ou 4 m. |
| Biblioteca, câmara municipal, tribunal, solar, capela, igreja matriz, Praça do Município e avenida dos plátanos | **Modelados um a um** a partir de imagens do Street View de 2024 e 2026. As posições vêm do mapa e da fotografia aérea. As alturas e os pormenores foram medidos à vista, com um erro de cerca de meio metro junto ao chão e de um ou dois metros nas torres. |
| Fachadas de cerca de 170 edifícios do centro | **Vistas uma a uma no Street View** e apontadas abertura a abertura: pisos e respetivas alturas, janelas, portas, montras, varandas e o tipo de guarda, molduras de granito, azulejos, cores, beirais, toldos, desgaste. As traseiras que não se veem da rua são estimadas. |
| Pavimento, passeios e lugares de estacionamento das ruas do centro; muros, gradeamentos, sebes, portões e jardins à volta da biblioteca | **Vistos em imagens ao nível da rua** e colocados sobre a fotografia aérea. No resto da vila seguem o que é habitual na região. |
| Alturas, fachadas e cores de todos os outros edifícios | **Estimadas** a partir do tamanho, da posição e, nos edifícios traçados à vista, da cor e da forma do telhado na fotografia. |
| Bosques, campos, vinhas, pomares, áreas construídas | **Oficiais.** Carta de Uso e Ocupação do Solo de 2025 (COS2025), da Direção-Geral do Território, completada com cerca de 1150 árvores isoladas e com campos, jardins, piscinas e parques de estacionamento traçados sobre a fotografia. |
| Terreno | **Medido, mas com pouco detalhe.** Dados de altitude da NASA, com um ponto a cada 30 m, mais ou menos. As cotas podem falhar por alguns metros. Três zonas do centro foram corrigidas à vista, e só existem os muros e os socalcos do centro. |
| Carros estacionados e em movimento, mobiliário urbano, plantas dos jardins privados | **Estimados.** É o programa que os coloca. |

Carregue em `V` no programa para ver isto a cores: os contornos que vêm do mapa ou da fotografia aparecem a azul e os
colocados à vista a laranja.

![Contornos do mapa a azul, os colocados à vista a laranja](docs/images/mapped-estimated.jpg)

### Como é desenhado

Os materiais são digitalizações fotográficas: reboco, granito, telhas, azulejos, calçada, asfalto, casca de árvore,
folhas, terra. Seguem modelos físicos (PBR): cada um tem cor, relevo e rugosidade próprios, os metais refletem com a sua
cor e a pintura dos carros tem verniz por cima. Nada está novo em folha. A água escorre por baixo dos parapeitos, a tinta
velha descasca e mostra a pedra, há humidade ao pé das paredes, líquenes nas telhas, óleo e musgo na calçada, remendos no
asfalto e tinta gasta nas passadeiras.

A luz vem de um modelo físico da atmosfera sobre Vila Verde, com o sol na posição certa para a data e a hora escolhidas.
As nuvens têm volume e fazem sombra na vila. As paredes e as ruas devolvem luz umas às outras. Os vidros, os azulejos, a
pedra polida, a pintura dos carros e a água refletem o céu e as casas que têm mesmo à frente, e as sombras ficam mais
suaves com a distância. Ao anoitecer acendem-se os candeeiros, as janelas e os faróis.

Há três níveis de qualidade: 0 para máquinas modestas, 1 para o uso normal e 2 para placas gráficas rápidas. O programa
escolhe o nível pela placa gráfica e baixa a resolução quando ela não acompanha. Para o escolher, inicie-o com `--quality 0`,
`1` ou `2`.

### Compilar e executar

Precisa do CMake 3.16 ou mais recente, de um compilador de C++17 e de uma placa gráfica com OpenGL 3.3. A única biblioteca
externa é a GLFW, que o CMake descarrega se não estiver instalada.

**Windows**, com o Visual Studio e a componente «Desktop development with C++»:

```bat
cmake -S . -B build
cmake --build build --config Release
build\Release\vila_verde.exe
```

**macOS e Linux**:

```sh
cmake -S . -B build
cmake --build build -j
./build/vila_verde
```

No Ubuntu ou no Debian, instale primeiro as ferramentas com `sudo apt install build-essential cmake libglfw3-dev`. No
macOS, use `xcode-select --install` e `brew install cmake`.

O programa foi compilado e executado em Linux com o GCC. A versão para o navegador, compilada com o Clang, foi testada no
Chrome em Windows e no Chromium e no Firefox em Linux. O `.exe` para descarregar é compilado em Linux com o MinGW e foi
testado com o Wine, ainda não num PC com Windows. Em macOS ainda não foi experimentado.

### Controlos

Os textos do programa estão em inglês.

| Tecla | Ação |
|---|---|
| `W` `A` `S` `D` ou setas | Mover |
| Arrastar com o rato | Olhar em volta |
| `Q` `E` | Descer e subir |
| `Shift` | Mais depressa |
| Roda do rato | Avançar ou recuar; a andar a pé, faz zoom |
| `F` | Andar a pé ou voar. A pé, os olhos ficam a 1,70 m do chão e não se passa através das paredes |
| `1` a `9`, `0` | Ir para um ponto de interesse; `0` mostra tudo |
| `T`, `Shift` `T` | Mais tarde ou mais cedo no dia |
| `Y`, `Shift` `Y` | Uma semana depois ou antes. O sol fica onde está em Vila Verde nessa data |
| `N`, `K` | Noite ou dia; pôr o relógio a andar |
| `L` | Nomes: pontos de interesse e ruas, também lojas, ou nenhuns |
| `R` | Medir: clique em dois pontos |
| `V` | Mostrar que contornos de edifícios vêm do mapa |
| `M`, `U` | Minimapa; esconder todos os painéis |
| `P` | Guardar uma imagem |
| `G` | Velocidade do desenho, em imagens por segundo |
| `H` | Mostrar estes controlos |
| `F11`, `Esc` | Ecrã inteiro; sair |

Os pontos de interesse são a biblioteca (1), a Praça do Município (2), a igreja matriz (3), a capela de Santo António (4),
a Praça da República (5), a igreja velha de São Paio (6), o estádio do Vilaverdense (7), a igreja de Barbudo (8) e o rio
Homem (9).

### Verificar a escala

```sh
./build/vila_verde --check
```

Este comando compara o modelo com as distâncias no elipsoide WGS84, o mesmo que o GPS usa, para os 8555 pontos do mapa
dentro do círculo. O maior erro é de 10,6 cm, no limite do modelo. `ctest --test-dir build` faz a mesma verificação.

| Da biblioteca até | Modelo | Real |
|---|---|---|
| Câmara municipal | 81,29 m | 81,29 m |
| Igreja matriz | 153,03 m | 153,03 m |
| Igreja velha de São Paio | 790,88 m | 790,89 m |
| Quinta da Praia Verde | 1659,68 m | 1659,71 m |

Isto diz respeito às posições no mapa. A fidelidade do mapa ao terreno depende do OpenStreetMap.

### Imagens sem abrir uma janela

```sh
./build/vila_verde --shot church.png --view 3 --time 18:30 --size 1920x1080 --no-ui
./build/vila_verde --shot above.png --cam -120,-330,120,18,-24,60
```

`--cam` recebe os metros para leste e para norte da biblioteca, a altura acima do chão em metros, a direção da bússola, a
inclinação e o campo de visão. `--samples` define quantos fotogramas se juntam numa imagem, 24 se não indicar nada.
`--help` mostra as restantes opções. Num computador sem ecrã, ponha `xvfb-run` antes do comando.

### No navegador

O mesmo C++ compila para WebAssembly com o [Emscripten](https://emscripten.org):

```sh
emcmake cmake -S . -B build-web
cmake --build build-web
python3 -m http.server -d build-web
```

Depois abra http://localhost:8000. A página escolhe a qualidade sozinha; para a escolher, acrescente `?quality=0`, `1` ou
`2` ao endereço. Com `?lang=pt` ou `?lang=en`, a página começa logo nessa língua, sem perguntar. No programa, o mesmo
faz-se com `--lang pt` ou `--lang en`.

### Fazer uma versão nova

1. Escreva o número novo em `VERSION`. Em `CHANGELOG.md`, acrescente uma secção com esse número, os dois links e o que mudou.
2. Faça commit e push para `main`.
3. Execute `tools/release.sh` em Ubuntu, que também pode ser o do WSL no Windows.

O script verifica a escala, cria os dois ficheiros e envia-os para o ramo
[downloads](https://github.com/JoelAzevedo/vila-verde-3d-render/tree/downloads), que tem uma pasta por versão. Os links do
início passam a dar a versão nova e as anteriores mantêm os seus. `tools/release.sh --build` só cria os ficheiros, na pasta
`dist`. As ferramentas de que precisa estão no início do script.

Cada versão ocupa cerca de 40 MB nesse ramo. Para obter só o código, use `git clone --single-branch`.

### O código

| Ficheiro | O que faz |
|---|---|
| `src/osm`, `src/terrain`, `src/footprints`, `src/geojson` | Leem o mapa, a grelha de altitudes, os contornos dos edifícios e o que foi traçado |
| `src/landuse.cpp`, `src/traced.cpp` | Põem no modelo a carta de uso do solo e o que foi traçado sobre a fotografia aérea |
| `src/roads.cpp` | Ruas, passeios, lancis, marcas, passadeiras, pontes, água; nivela o terreno à volta |
| `src/town.cpp`, `src/buildings.cpp` | Decidem o que é cada edifício; pavilhões, edifícios públicos e telhados |
| `src/front.cpp`, `src/yards.cpp` | Fachadas a partir dos apontamentos feitos na rua; muros, gradeamentos, sebes, portões e árvores talhadas |
| `src/civic.cpp`, `src/square.cpp`, `src/parish.cpp`, `src/landmarks.cpp` | Biblioteca, tribunal, câmara municipal e solar; Praça do Município; igreja matriz e o seu adro; capela e outras igrejas |
| `src/nature.cpp`, `src/models.cpp`, `src/traffic.cpp` | Campos, bosques, mobiliário urbano e nomes; árvores, candeeiros e carros; trânsito em movimento |
| `src/air.cpp`, `src/sky.cpp`, `src/sun.cpp` | Cor do céu, nuvens, posição do sol |
| `src/surround.cpp` | Quanto céu se vê de cada sítio e quanta luz lhe devolve o que está à volta |
| `src/renderer.cpp`, `src/post.cpp`, `src/gpu.cpp`, `src/shaders*.h` | Desenho: sombras, reflexos, neblina, fusão de fotogramas, curva de tons |
| `src/textures.cpp`, `data/textures/` | Materiais e folhas |
| `src/start.cpp`, `src/words.h`, `data/history.json` | Escolha da língua, ecrã de carregamento e factos da história da vila, em português e em inglês |
| `src/main.cpp`, `src/windows.cpp`, `windows/` | Janela, câmara, controlos e painéis; dados e ícone dentro do `.exe` de Windows |
| `web/` | Página à volta da versão para o navegador, com o seu próprio ecrã de carregamento |
| `tools/release.sh`, `tools/standalone.py` | Criam e publicam uma versão; juntam a versão para o navegador num só ficheiro |
| `tools/clip_region.py`, `tools/make_textures.py`, `tools/make_icon.py` | Recortam dados novos do mapa para esta área; criam os materiais a partir das digitalizações; desenham o ícone |

### Dados e licenças

- Dados do mapa © [colaboradores do OpenStreetMap](https://www.openstreetmap.org/copyright), com a licença
  [Open Database License](https://opendatacommons.org/licenses/odbl/). Se partilhar o modelo ou imagens dele, mantenha
  este crédito.
- Contornos dos edifícios: [Overture Maps Foundation](https://overturemaps.org), versão 2026-12-16.0, com dados do
  Microsoft ML Buildings, também com a Open Database License.
- Uso do solo: Carta de Uso e Ocupação do Solo de 2025, © [Direção-Geral do Território](https://www.dgterritorio.gov.pt),
  CC BY 4.0, recortada ao círculo e simplificada. `data/traced.geojson` foi desenhado à vista sobre o ortofoto de 2025 da
  mesma entidade, também CC BY 4.0. O ortofoto em si não está neste repositório.
- Altitude: NASA SRTM, domínio público.
- Materiais: digitalizações fotográficas do [ambientCG](https://ambientcg.com), CC0. Ramos e casca de árvore do
  [ez-tree](https://github.com/dgreenheck/ez-tree), licença MIT.
- O Google Maps e o Street View serviram apenas para consulta visual. Não há neste repositório nenhuma imagem, nenhum
  mosaico de mapa nem nenhum modelo 3D da Google.
- O tipo de letra Inter e as letras do letreiro da vila, um subconjunto da Playfair Display, têm a licença SIL Open Font
  License. O Clipper2, o Earcut e o stb estão em `third_party/`, com as respetivas licenças. O carregador de OpenGL que lá
  está foi gerado com o [glad](https://github.com/Dav1dde/glad), cujo resultado é do domínio público, com partes da Khronos
  sob a Apache 2.0. A curva de tons é a AgX, na forma publicada por Benjamin Wrensch, licença MIT.

Os pormenores estão em [docs/DATA.md](docs/DATA.md), em inglês: datas, como atualizar os dados e o que se sabe de cada
ponto de interesse.

## English

The centre of Vila Verde as a 3D model at real size: one unit in the program is one metre in the town. The model is centred
on the municipal library and ends at exactly 2,000 m from it.

Written in C++17 with OpenGL. You can fly over the town or walk through its streets, change the time and date, and measure
distances.

When it opens, the program asks whether to go on in English or in Portuguese. While it loads, it shows facts from the history
of the town; the sources of each one are in [docs/DATA.md](docs/DATA.md#history-on-the-start-screen).

![The program while it loads, with a fact from the history of the town](docs/images/start-en.jpg)

### Download

| | File | How to open it |
|---|---|---|
| **Windows** | [vila-verde-windows.exe](https://github.com/JoelAzevedo/vila-verde-3d-render/raw/downloads/latest/vila-verde-windows.exe), 24 MB | Double click. Nothing is installed. Needs 64-bit Windows 10 or 11 and a graphics card with OpenGL 3.3. |
| **Browser** | [vila-verde-browser.zip](https://github.com/JoelAzevedo/vila-verde-3d-render/raw/downloads/latest/vila-verde-browser.zip), 18 MB | Open the `.zip` and double click the page inside it. Works in Chrome, Edge and Firefox, even without an internet connection. Safari has not been tried yet. |

These two links always give the newest version. The numbered versions, each with its own links and what changed, are in
[CHANGELOG.md](CHANGELOG.md). Press `H` in the program to see its version number.

- The repository is private, so the links only work while signed in to GitHub with an account that has access to it.
- The program has no digital signature. The first time, Windows may say that it protected your PC: choose "More info" and then
  "Run anyway".

### What is real and what is estimated

| Part of the model | Where it comes from |
|---|---|
| Streets, paths, streams, pitches, power lines, bus stops, names | **Mapped.** OpenStreetMap. Street widths follow the type of street, except in 11 streets of the centre that were measured on the official aerial photo of 2025 and in street pictures. Laid over that photo, they fit the kerbs of the centre almost everywhere. Two junctions of the plane avenue are hidden under trees on the aerial photo and were moved about 4 m after pictures taken from the street. |
| Outlines of 4,736 buildings | **Mapped.** 109 from OpenStreetMap, 1,118 traced by eye on the aerial photo of 2025, mostly in the centre and wherever the other sources had gaps, and 3,509 that Microsoft traced by machine, published by Overture Maps. The machine-traced ones can be 3 or 4 m off. |
| Library, town hall, court, manor, chapel, parish church, Praça do Município and the plane avenue | **Modelled one by one** after Street View pictures of 2024 and 2026. Positions come from the map and the photo; heights and details were measured by eye, good to about half a metre near the ground and one or two metres on the towers. |
| Fronts of about 170 buildings of the centre | **Looked at one by one in Street View** and noted opening by opening: floors and their heights, windows, doors, shop windows, balconies and the kind of railing, granite frames, tiles, colours, eaves, awnings, wear. Backs that cannot be seen from the street are estimated. |
| Surfaces, pavements and parking bays of the streets in the centre; walls, railings, hedges, gates and gardens around the library | **Seen on street pictures** and placed on the aerial photo. In the rest of the town they follow what is usual in the region. |
| Heights, fronts and colours of all other buildings | **Estimated** from size, position and, for the traced ones, the colour and shape of the roof on the photo. |
| Woods, fields, vineyards, orchards, built-up land | **Official.** The land-use map COS2025 of the Direção-Geral do Território, refined with about 1,150 single trees and with fields, gardens, pools and car parks traced on the photo. |
| Ground | **Measured, but coarse.** NASA elevation data with a point every 30 m or so. Heights can be a few metres off. Three places in the centre were corrected by eye, and only the walls and terraces of the centre are there. |
| Parked cars, moving cars, street furniture, plants in private gardens | **Estimated.** The program places them. |

Press `V` in the program to see it in colour: outlines from a map or the photo are blue, the ones placed by eye are orange.

![Mapped outlines in blue, the ones placed by eye in orange](docs/images/mapped-estimated.jpg)

### How it is drawn

The materials are photo scans: plaster, granite, tiles, setts, asphalt, bark, leaves, soil. They follow physical models
(PBR): each has a colour, a relief and a roughness of its own, metals mirror in their own colour, and car paint lies under
a clear coat. Nothing is brand new. Rain runs down below the window sills, old paint peels and shows the stone, walls are
damp at the foot, tiles grow lichen, setts have oil and moss, asphalt has patches, and the paint of the crossings is worn.

Light comes from a physical model of the air over Vila Verde, with the sun where it stands on the chosen date and time.
Clouds are volumes that cast shadows on the town. Walls and streets throw light back onto each other. Windows, glazed
tiles, polished stone, car paint and water mirror the sky and the very houses that stand opposite, and shadows get softer
with distance. Lamps, windows and headlights come on at dusk.

There are three levels of quality: 0 for modest hardware, 1 as the usual and 2 for fast graphics cards. The program picks
the level by the graphics card and lowers the resolution when the card cannot keep up. To choose it, start the program with
`--quality 0`, `1` or `2`.

### Build and run

You need CMake 3.16 or newer, a C++17 compiler and a graphics card with OpenGL 3.3. The only outside library is GLFW, which
CMake downloads if it is not installed.

**Windows**, with Visual Studio and its "Desktop development with C++" workload:

```bat
cmake -S . -B build
cmake --build build --config Release
build\Release\vila_verde.exe
```

**macOS and Linux**:

```sh
cmake -S . -B build
cmake --build build -j
./build/vila_verde
```

On Ubuntu or Debian, install the tools first with `sudo apt install build-essential cmake libglfw3-dev`. On macOS, use
`xcode-select --install` and `brew install cmake`.

The program has been built and run on Linux with GCC. The browser version, built with Clang, was tested in Chrome on Windows
and in Chromium and Firefox on Linux. The `.exe` to download is built on Linux with MinGW and was tested with Wine, not on a
Windows PC yet. It has not been tried on macOS.

### Controls

| Key | Action |
|---|---|
| `W` `A` `S` `D` or arrows | Move |
| Drag with the mouse | Look around |
| `Q` `E` | Down and up |
| `Shift` | Faster |
| Wheel | Move forward or back; zoom while walking |
| `F` | Walk or fly. Walking puts your eyes at 1.70 m and walls stop you |
| `1` to `9`, `0` | Go to a landmark; `0` is the view of everything |
| `T`, `Shift` `T` | Later or earlier in the day |
| `Y`, `Shift` `Y` | A week later or earlier. The sun stands where it does in Vila Verde on that date |
| `N`, `K` | Night or day; let the clock run |
| `L` | Names: landmarks and streets, shops too, or none |
| `R` | Measure: click two points |
| `V` | Show which building outlines are mapped |
| `M`, `U` | Minimap; hide all panels |
| `P` | Save a picture |
| `G` | Drawing speed, in pictures per second |
| `H` | Show these controls |
| `F11`, `Esc` | Full screen; quit |

The landmarks are the library (1), Praça do Município (2), the new parish church (3), the chapel of Santo António (4), Praça da
República (5), the old church of São Paio (6), the Vilaverdense stadium (7), the church of Barbudo (8) and the Rio Homem (9).

### Checking the scale

```sh
./build/vila_verde --check
```

This compares the model with distances on the WGS84 ellipsoid, the one GPS uses, for all 8,555 map points in the circle.
The largest error is 10.6 cm, at the edge of the model. `ctest --test-dir build` runs the same check.

| From the library to | Model | Real |
|---|---|---|
| Town hall | 81.29 m | 81.29 m |
| New parish church | 153.03 m | 153.03 m |
| Old church of São Paio | 790.88 m | 790.89 m |
| Quinta da Praia Verde | 1,659.68 m | 1,659.71 m |

This is about positions on the map. How closely the map follows the ground is up to OpenStreetMap.

### Pictures without opening a window

```sh
./build/vila_verde --shot church.png --view 3 --time 18:30 --size 1920x1080 --no-ui
./build/vila_verde --shot above.png --cam -120,-330,120,18,-24,60
```

`--cam` takes metres east and north of the library, metres above the ground, compass direction, tilt and field of view.
`--samples` sets how many frames are blended into a picture, 24 if you leave it out. `--help` lists the rest. On a machine
without a screen, put `xvfb-run` in front.

### In a web browser

The same C++ compiles to WebAssembly with [Emscripten](https://emscripten.org):

```sh
emcmake cmake -S . -B build-web
cmake --build build-web
python3 -m http.server -d build-web
```

Then open http://localhost:8000. The page picks a quality by itself; to choose one, add `?quality=0`, `1` or `2` to the address.
With `?lang=en` or `?lang=pt` the page starts in that language without asking. In the program, `--lang en` or `--lang pt` does
the same.

### Making a new version

1. Write the new number in `VERSION`. In `CHANGELOG.md`, add a section with that number, the two links and what changed.
2. Commit and push to `main`.
3. Run `tools/release.sh` on Ubuntu, which can be the one inside Windows (WSL).

The script checks the scale, makes the two files and pushes them to the branch
[downloads](https://github.com/JoelAzevedo/vila-verde-3d-render/tree/downloads), which has one folder for each version. The
links at the top then give the new version, and earlier versions keep theirs. `tools/release.sh --build` only makes the files,
in the folder `dist`. The tools it needs are listed at the top of the script.

Each version takes about 40 MB in that branch. To get the code alone, use `git clone --single-branch`.

### The code

| File | What it does |
|---|---|
| `src/osm`, `src/terrain`, `src/footprints`, `src/geojson` | Read the map, the elevation grid, the building outlines and the traced features |
| `src/landuse.cpp`, `src/traced.cpp` | Put the land-use map and what was traced on the aerial photo into the model |
| `src/roads.cpp` | Streets, pavements, kerbs, markings, crossings, bridges, water; levels the ground around them |
| `src/town.cpp`, `src/buildings.cpp` | Decide what each building is; halls, public buildings and roofs |
| `src/front.cpp`, `src/yards.cpp` | House fronts from the notes taken in the street; walls, railings, hedges, gates and clipped trees |
| `src/civic.cpp`, `src/square.cpp`, `src/parish.cpp`, `src/landmarks.cpp` | Library, court, town hall and manor; Praça do Município; the parish church with its terrace; chapel and other churches |
| `src/nature.cpp`, `src/models.cpp`, `src/traffic.cpp` | Fields, woods, street furniture and names; trees, lamps and cars; moving traffic |
| `src/air.cpp`, `src/sky.cpp`, `src/sun.cpp` | Colour of the sky, clouds, position of the sun |
| `src/surround.cpp` | How much sky each place sees and how much light its surroundings throw back |
| `src/renderer.cpp`, `src/post.cpp`, `src/gpu.cpp`, `src/shaders*.h` | Drawing: shadows, mirror images, haze, frame blending, tone curve |
| `src/textures.cpp`, `data/textures/` | Materials and leaves |
| `src/start.cpp`, `src/words.h`, `data/history.json` | Choice of the language, loading screen and facts from the history of the town, in English and Portuguese |
| `src/main.cpp`, `src/windows.cpp`, `windows/` | Window, camera, controls and panels; data and icon inside the Windows `.exe` |
| `web/` | The page around the browser version, with a loading screen of its own |
| `tools/release.sh`, `tools/standalone.py` | Make and publish a version; pack the browser version into one file |
| `tools/clip_region.py`, `tools/make_textures.py`, `tools/make_icon.py` | Cut fresh map data for the area; build the materials from the scans; draw the icon |

### Data and licences

- Map data © [OpenStreetMap contributors](https://www.openstreetmap.org/copyright), under the
  [Open Database License](https://opendatacommons.org/licenses/odbl/). If you share the model or pictures of it, keep
  this credit.
- Building outlines: [Overture Maps Foundation](https://overturemaps.org), release 2026-12-16.0, with data from Microsoft
  ML Buildings, also under the Open Database License.
- Land use: Carta de Uso e Ocupação do Solo 2025, © [Direção-Geral do Território](https://www.dgterritorio.gov.pt), CC BY
  4.0, cut to the circle and simplified. `data/traced.geojson` was drawn by eye over the orthophoto of 2025 by the same
  office, also CC BY 4.0. The photo itself is not in this repository.
- Elevation: NASA SRTM, public domain.
- Materials: photo scans from [ambientCG](https://ambientcg.com), CC0. Twigs and bark from
  [ez-tree](https://github.com/dgreenheck/ez-tree), MIT licence.
- Google Maps and Street View were only looked at. No Google image, map tile or 3D model is in this repository.
- The Inter typeface and the letters of the town sign, a subset of Playfair Display, are under the SIL Open Font License.
  Clipper2, Earcut and stb are included in `third_party/` with their licences. The OpenGL loader there was generated with
  [glad](https://github.com/Dav1dde/glad), whose output is in the public domain, with parts from Khronos under Apache 2.0.
  The tone curve is AgX in the form published by Benjamin Wrensch, MIT licence.

[docs/DATA.md](docs/DATA.md) has the details: dates, how to refresh the data, and what is known about each landmark.
