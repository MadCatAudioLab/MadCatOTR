# Desenvolvimento do MadCatOTR

🌐 [English](DEVELOPMENT.md) | **Português**

Guia para alterar o app sem medo. Se for mexer em algo, comece pela tabela "Onde mexer".

## Como o app funciona

O MadCatOTR **não processa áudio**. Ele monta o texto de configuração do Equalizer APO e grava em
`<pasta config do APO>\MadCatOTR.txt`. O `config.txt` do APO ganha uma linha `Include: MadCatOTR.txt`
(com backup do original). O APO percebe que o arquivo mudou e recarrega sozinho, então cada edição soa na hora.

```
 Interface (JUCE)  ──>  Preset (bandas, preamp, GraphicEQ, IRs)  ──>  texto do APO  ──>  MadCatOTR.txt  ──>  Equalizer APO
        ▲                          │
        └──── gráfico: mesmas fórmulas de filtro do APO (EqCore)
```

## Estrutura

| Pasta / arquivo | O que é |
|---|---|
| `Source/EqCore.*` | Núcleo do EQ em C++ puro (sem JUCE): tipos de filtro, fórmulas iguais às do APO, leitura e escrita do formato APO/AutoEQ/Wavelet. |
| `Source/Squig.*` | Motor de Auto EQ, suavização e normalização (porte linha a linha do squig.link usado no MadCatEQ). C++ puro. |
| `Source/EasyFit.*` | Cálculo do EasyEQ por região, em C++ puro: faixas e emendas, alvo de cada região e ajuste sem teto de bandas (repete sobre o que sobrou). |
| `Source/FrCurve.*` | Leitura de arquivos de FR (txt/csv), média L/R. |
| `Source/Targets.*` | Lista de targets (vem de `Resources/targets.json`), marcas, presets prontos e tabela do EasyEQ. Também os presets ocultos (`hidden()`): o grupo `tjm` do `targets.json` e as FRs de IEMs de `Resources/iems.bin` (o bloco `crv` do MadCatEQ, copiado como está). |
| `Source/PawEgg.*` | A pata do título (easter egg do MadCatEQ): vidas, sons (`Resources/paw/*.mp3`; no Windows pelo JUCE, no Android pelo `MediaPlayer`), tela escura e o desbloqueio (`state.mad`), que mostra as subabas IEMs/HuiHiFi. Os ocultos só são calculados no toque (`PresetCalculator::computeOne`). |
| `Source/AutoEqService.*` | Liga o motor à interface: cálculo dos presets por target em segundo plano, Auto EQ manual, EasyEQ. |
| `Source/ApoBridge.*` | Tudo que toca no Equalizer APO: achar a pasta, gravar, Include, backup, desativar outras linhas, desinstalar. Monta o arquivo: só o EQ, em `Stage: post-mix` (saídas). O microfone não passa mais pelo APO. |
| `Source/MicInfo.h`, `Source/ApoElevate_win.cpp` | Microfones do Windows lidos do registro: nome, taxa e se o APO está neles. |
| `Source/ApoElevate_win.cpp` | Pede UAC uma vez para liberar a pasta do APO (só se o instalador não tiver liberado). |
| `Source/IrStore.*` | IRs: guarda os `.wav`, converte para a taxa do dispositivo e gera as linhas `Convolution:`. |
| `Source/RoomSim.*` | Simulação de monitores (aba Sala): carrega as salas embutidas, mistura som direto e sala, nivela o volume, calcula a folga anti-clipping, grava 4 `.wav` mono e as linhas `Copy`/`Convolution`. |
| `Source/OutputBinds.*` | Perfil por saída: saída atual, texto do APO por dispositivo (`If: tolower(deviceGuid) == …`) e as curvas para o `EqService`. A lógica da tela (vincular, trocar, guardar o não salvo) fica no fim do `MainComponent.cpp`. `state.outKey` = saída para a qual a tela foi ajustada. Teste no Linux: `MADCATOTR_SIM_OUT=arquivo` com chave, nome, alto-falante (0/1) e APO (0/1), um por linha. |
| `Source/Updater.*` | Verificação de atualização pelas Releases do GitHub (baixa e roda o instalador). |
| `Source/PhoneImage.*` | Imagem do fone (análise, janela de enquadramento, JPEG em base64). |
| `Source/PresetStore.*` | Estado salvo em `%APPDATA%\MadCatOTR\state.json` (presets, FR, opções). |
| `Source/MainComponent.*` | Janela principal: lista de presets, abas, botões, importar/exportar. |
| `Source/EqGraph.*`, `BandList.*`, `Panels.*` | Gráfico, tabela de bandas, abas Auto EQ / EasyEQ / IR. |
| `Source/I18n.*` | Idiomas: português no código, dicionário para inglês. O idioma segue o Windows e pode ser trocado na engrenagem. |
| `Source/Theme.*` | Cores (claro/escuro), fontes, ícones e desenho dos controles. |
| `Resources/` | Gato (fundo), ícone, targets, salas (`Resources/rooms`, geradas por `tools/prepare_rooms.py`). Arquivos aqui entram no `.exe` via `juce_add_binary_data` no `CMakeLists.txt`. |
| `Tests/` | Testes do núcleo e conferências contra o APO e contra o MadCatEQ. |
| `installer/MadCatOTR.iss` | Instalador (Inno Setup). |
| `.github/workflows/build.yml` | Build automático no Windows, instalador, `.zip` e Release. |

## Onde mexer

| Quero… | Arquivo |
|---|---|
| Adicionar/atualizar targets | `Resources/targets.json` (lista de `{g: marca, n: nome, v: 480 valores em dB}` na grade de `Squig::fValues()`). |
| Mudar marcas, ordem ou presets prontos | `Source/Targets.cpp` (`brands()`, presets RAW). |
| Mudar restrições padrão do Auto EQ | `Source/AutoEqService.cpp` (`presetsDefault`, `squigDefault`, `autoEqDefault`). |
| Mudar o EasyEQ | Estilos e targets: `Source/Targets.cpp` (`easyEq()`). Faixas e emendas: `Source/EasyFit.*` (`edges`, `weight`). Ao mudar o cálculo, troque o `ez1` de `EasyCalculator::makeSignature` para refazer o cache. Cada banda criada leva a marca da região (`eq::Band::easy`). |
| Mudar cores ou fontes | `Source/Theme.cpp` (`Palette::light/dark`). |
| Mudar textos da interface / traduções | Os textos ficam em português no código, sempre dentro de `u8 ("...")`. O inglês fica no dicionário de `Source/I18n.cpp` (português → inglês). Texto novo: escreva com `u8 ("...")` e acrescente a linha no dicionário. Sem `u8`, o texto não é traduzido e, se tiver acento, o JUCE acusa erro em Debug. |
| Novo tipo de filtro | `EqCore.h` (enum `Type`), `EqCore.cpp` (`coefsFor`, nomes, leitura/escrita) e um teste em `Tests/EqTests.cpp` + `Tests/check_apo.py`. |
| Algo novo no texto mandado ao APO | `MainComponent::applyToApo` monta a ordem: Preamp (o do EQ menos a folga da sala), IRs, filtros, sala. |
| Salas (acrescentar ou refazer) | `tools/prepare_rooms.py` (precisa de `numpy`, `h5py` e de um clone do RealRoomBRIRs), a lista em `Source/RoomSim.cpp` (`list()`) e os arquivos no `CMakeLists.txt` (`juce_add_binary_data`). |

## Android (mesmo código, outra ponte de áudio)

O app Android é o mesmo app JUCE: mesmos arquivos de `Source/`, mesma tela (abaixo de 760 px de largura vira o
layout de celular em uma coluna, `MainComponent::layoutCompact`). Só muda a ponte de áudio:

```
 Tela (JUCE) ──> Preset ──> AndroidEq (amostra a curva em 96 faixas) ──JNI──> android/java/MadCatEq ──> EqService
                                                                          DynamicsProcessing em cada sessão de player
                                                                          (e na sessão 0 no "modo global")
```

- `Source/AndroidEq.*`: curva → faixas + chamadas JNI. `android/java/…`: serviço em primeiro plano, religar após reiniciar.
- `Source/FilePick.*`: no Android o seletor devolve endereços `content://`; aqui eles viram arquivos e o resto do código não muda.
- A aba IR fica escondida no Android (`kMobile` em `MainComponent.cpp`). **Sala no Android:** `android/java/RoomCapture` captura os outros apps (AudioPlaybackCapture, autorização em `CaptureConsentActivity`), chama o `Source/RoomEngine` (os mesmos biquads e salas do Windows, via `room::buildIr`) por JNI e toca o resultado; o `EqService` silencia as sessões originais dos players. Teste o motor no PC com `MadCatOTR --room-selftest`.
- **Compilar:** o CMake do JUCE não faz Android, então o CI roda `tools/make_jucer.py` (gera `android/MadCatOTR.jucer` a partir do `CMakeLists.txt`: fontes e recursos; a versão vem de `android/VERSION`), `Projucer --resave` e o Gradle. Nada para manter em dia à mão.
- **Ver a tela do celular no PC:** `cmake -B build-mobile -DMADCAT_PREVIEW_MOBILE=ON` (Linux ou Windows).
- **Assinatura:** o APK é assinado com a chave do projeto, dos segredos `ANDROID_KEYSTORE_B64` e `ANDROID_KEYSTORE_PASS` do GitHub (alias `madcatotr`). Guarde essa chave: sem ela o Android não atualiza o app por cima. Sem os segredos, o CI gera um `-android-teste.apk` que não vai para a Release.

## Compilar

**Windows** (o alvo do app): Visual Studio 2022 com *Desenvolvimento para desktop com C++* e CMake 3.22+.

```bat
build.bat
```

ou na mão:

```bat
cmake -B build -A x64
cmake --build build --config Release
build\Release\eq_tests.exe
```

O `.exe` fica em `build\MadCatOTR_artefacts\Release\MadCatOTR.exe`. Na primeira vez o CMake baixa o JUCE 9.0.7 sozinho
(ou use uma cópia local com `-DMADCAT_JUCE_DIR=C:/caminho/JUCE`). O runtime do Visual C++ vai embutido: o `.exe` roda sozinho.

**Linux** (útil para desenvolver a interface): o app compila e roda; sem o APO ele grava numa pasta de simulação
(`~/MadCatOTR-APO-sim`, ou a pasta da variável `MADCATOTR_APO_DIR`). Dependências no Ubuntu:
`libx11-dev libxrandr-dev libxinerama-dev libxcursor-dev libxi-dev libxext-dev libfreetype-dev libfontconfig1-dev libasound2-dev libgl1-mesa-dev`.

## Testes

- `eq_tests`: fórmulas dos filtros, leitura do formato APO/AutoEQ/Wavelet, ida e volta do texto.
- `eq_tests --dump | python3 Tests/check_apo.py`: compara a curva do app com uma reimplementação independente do APO (tem que dar diferença < 1e-6 dB).
- `Tests/squig_compare.js` + `Tests/SquigCli.cpp` + `Tests/squig_diff.py`: comparam o Auto EQ em C++ com o JavaScript do MadCatEQ
  (`node Tests/squig_compare.js MadCatEQ.html Resources/targets.json saida/`, depois rode o `SquigCli` em cada caso e o `squig_diff.py`). Use quando mexer em `Squig.cpp`.

Os dois primeiros rodam no GitHub a cada push.

## Lançar uma versão

Windows e Android têm versões, tags e Releases separadas. Lançar um não mexe no outro.

| | Versão em | Release / tag | Arquivos |
|---|---|---|---|
| Windows | `project(MadCatOTR VERSION x.y.z)` no `CMakeLists.txt` | `vx.y.z-win` | `MadCatOTR-x.y.z-setup.exe`, `MadCatOTR-x.y.z-portatil.zip` |
| Android | `android/VERSION` | `vx.y.z-android` | `MadCatOTR-x.y.z-android.apk` |

1. Mude a versão da plataforma que vai sair.
2. Faça o commit e envie para a `main`.
3. Se ainda não existe a Release daquela versão, o GitHub Actions publica e cria a tag (pré-lançamento enquanto for fase de testes; tire `--prerelease` no `build.yml` quando sair dela).

O CI só compila a plataforma cujos arquivos mudaram: `android/`, `tools/make_jucer.py` → só Android; `installer/`, `build.bat`, `Source/*_win.cpp`, a linha da versão no `CMakeLists.txt` → só Windows; o resto de `Source/`, `Resources/` e do `CMakeLists.txt` → os dois (mas só publica a plataforma cuja versão mudou).

Cada app procura atualização só nas Releases que têm o arquivo dele (`-setup.exe` no Windows, `.apk` no Android). Ao publicar, as Releases anteriores **da mesma plataforma** são apagadas.

Sem tag, cada push também gera os arquivos: eles ficam na execução, aba *Actions*, em *Artifacts*.

## Cuidados

- **Nunca** grave o `config.txt` do APO direto: use `ApoBridge`, que faz backup, preserva a codificação do arquivo e grava de forma atômica.
- O gráfico só é confiável se `EqCore` continuar igual ao APO. Qualquer mudança lá precisa passar no `check_apo.py`.
- A taxa de amostragem escolhida no app deve ser a do dispositivo no Windows: o APO calcula os filtros nessa taxa e as IRs são convertidas para ela.

## Próximas fases (do plano)

- Fase 2: feita na 0.2.0 (aba Sala).
- Android: o `EqCore` e o `Squig` são C++ puro e podem ser reaproveitados no DSP do app Android.
