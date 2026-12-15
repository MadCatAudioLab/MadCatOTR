<p align="center"><img src="Resources/icon.png" width="96" alt="MadCatOTR"></p>

# MadCatOTR

🌐 [English](README.md) | **Português**

**OTR = On the Roof.** Equalizador nativo para **Windows** (áudio do sistema inteiro pelo [Equalizer APO](https://sourceforge.net/projects/equalizerapo/)) e **Android** (todos os apps, pelo equalizador do próprio Android), com o Auto EQ, os targets e o visual do [MadCatEQ](https://github.com/MadCatAudioLab/MadCatEQ).

> ⚠️ **Versão inicial de testes.** Funciona, mas ainda pode ter bugs e mudar bastante. Se algo der errado, abra uma [issue](../../issues) contando o que você fez (um print ajuda muito).

## Instalar

1. Baixe o **`MadCatOTR-…-setup.exe`** na página de [Releases](../../releases) e execute. É a única coisa que você precisa instalar.
2. Se o Equalizer APO ainda não estiver no PC, o instalador instala ele junto. Aparece uma janelinha dele (*Device Selector*): marque o seu fone ou saída de áudio e clique em OK.
3. No fim, reinicie o Windows (só na primeira vez, quando o Equalizer APO foi instalado).
4. Abra o MadCatOTR e clique em **Ativar no Equalizer APO**. Pronto: cada mudança no app já soa na hora.

O instalador também libera a pasta do APO, então o app nunca pede administrador. Se o Equalizer APO já estava instalado, os passos 2 e 3 não acontecem. Prefere não instalar? O `.zip` portátil da mesma página funciona quando o Equalizer APO já está instalado.

Para desinstalar, use *Adicionar ou remover programas* do Windows: o app sai do `config.txt` do APO e as linhas que ele desativou voltam a valer. O Equalizer APO continua instalado (ele tem o desinstalador dele).


## Instalar no Android

1. No celular (Android 10 ou mais novo), baixe **`MadCatOTR-…-android.apk`** na página de [Releases](../../releases) e abra. Se pedir, permita que o navegador instale apps.
2. Abra o MadCatOTR. O EQ já está ligado: ele entra em cada player que se anuncia ao Android (Spotify, YouTube Music, Poweramp, Deezer…) e continua funcionando com o app fechado (notificação "EQ ligado"). Se algum app não pegar o EQ, toque no botão **EQ global** e ligue o **modo global**.
3. Use um equalizador por vez: desligue o Wavelet e outros EQs para não somarem.

**Salas no Android:** não disponíveis. No Android o app é só o EQ global; salas e IRs só no Windows.

A aba IR é só do Windows. O resto (presets, FR, targets, Auto EQ, EasyEQ, importar/exportar) é igual ao Windows.

## O que tem

- **EQ paramétrico (PEQ)** com até 31 bandas: PK, shelves (LSC/HSC e LS/HS), LP/HP, notch, all-pass e band-pass. Gráfico interativo (arrastar, roda do mouse = Q, duplo clique, clique direito).
- **Curva igual à do APO:** o gráfico usa exatamente as mesmas fórmulas de filtro do Equalizer APO (conferido ponto a ponto contra o código do APO; diferença < 0,000001 dB).
- **Arquivos Wavelet (GraphicEQ) e PEQ** do AutoEQ, Squiglink e APO: importar e exportar.
- **FR do fone + targets:** carregue a medição (uma ou várias, L/R são promediadas) e veja o fone, o target e o resultado com EQ.
- **Auto EQ do MadCatEQ:** presets por target de cada marca calculados automaticamente para o seu fone, Auto EQ manual com restrições e normalização. O motor é o do MadCatEQ portado para C++ e dá resultados idênticos.
- **EasyEQ por região** (subs, grave, médios, vozes): os estilos são calculados ao carregar a FR; um toque liga, outro desliga, e as regiões somam entre si, com quantas bandas forem necessárias. Com **Somar**, o EasyEQ corrige por cima do preset ou das bandas que já estão na tela.
- **Microfone (só Windows):** supressão de ruído de voz (RNNoise) e volume do microfone. O MadCatOTR abre o seu microfone, limpa a voz e manda para um cabo de áudio virtual ([VB-Cable](https://vb-audio.com/Cable/), grátis); nas chamadas e jogos você escolhe o outro lado do cabo ("CABLE Output") como microfone. Tira ventilador, teclado e ruído de fundo. Roda só na CPU (sem placa de vídeo especial), acrescenta uns 30 a 50 ms de atraso na voz, e o MadCatOTR precisa ficar aberto (pode minimizar). Não usa o Equalizer APO.
- **IR (convolução):** carregue respostas ao impulso `.wav`; o app converte para a taxa do seu dispositivo e manda para o APO.
- **Simulação de monitores (aba Sala):** ouça o fone como duas caixas de som em uma sala real (pequena, média ou grande), com controle da quantidade de sala e comparação A/B no mesmo volume (tecla espaço). O app baixa o preamp só o necessário para não clipar, em A e em B, e o APO faz crossfade em cada troca, então não há cliques.
- **Exportar/importar o fone completo** (`.madcatotr`: FR, imagem, target, presets calculados, Customs e EQ), **CSV da curva resultante** (FR + EQ), imagem do fone, verificação de atualização (a cada 7 dias ou manual) e reset, como no MadCatEQ. A única diferença: tudo fica salvo no app, e não na DAC.
- Presets salvos, preamp automático contra clipping, tema claro e escuro, português e inglês.

## Para quem vai mexer no código

Tudo para alterar, compilar e lançar versões está em **[docs/DESENVOLVIMENTO.md](docs/DESENVOLVIMENTO.md)**. O resumo:

- **Compilar no Windows:** Visual Studio 2022 (com *Desenvolvimento para desktop com C++*) + CMake, depois rode `build.bat`.
- **Um código só para os dois:** Windows e Android usam o mesmo código C++/JUCE (EQ, Auto EQ, tela); só muda a ponte de áudio (`ApoBridge` no Windows, `AndroidEq` + `android/java` no Android).
- **Cada push** no GitHub compila os dois apps, roda os testes e gera o instalador, o `.zip` e o APK (aba *Actions*).
- **Lançar versão:** Windows e Android são lançados separadamente. Windows: mude a versão no `CMakeLists.txt`; Android: mude `android/VERSION`. Envie para a `main` e sai só a Release daquela plataforma (`v<versão>-win` ou `v<versão>-android`).

## Créditos e licenças

- Feito com [JUCE](https://juce.com) (licença AGPLv3 ou comercial, incluindo a gratuita *Starter*).
- Motor de Auto EQ e suavização vindos do [squig.link / graphtool](https://github.com/squiglink) (BSD Zero Clause), via MadCatEQ.
- Salas do [RealRoomBRIRs](https://github.com/IoSR-Surrey/RealRoomBRIRs), Institute of Sound Recording, Universidade de Surrey (MIT). Timbre compensado por `tools/prepare_rooms.py`.
- Supressão de ruído do microfone: [RNNoise](https://github.com/xiph/rnnoise) da Xiph (BSD), com o modelo, dentro do MadCatOTR. As fontes vêm da pasta `external/rnnoise` do [noise-suppression-for-voice](https://github.com/werman/noise-suppression-for-voice) (tag v1.22, commit fixo); a licença vai em `licenses\`.
- Processamento de áudio pelo [Equalizer APO](https://sourceforge.net/projects/equalizerapo/), de Jonas Thedering (GPL v2). O instalador inclui o instalador oficial do Equalizer APO 1.4.2, sem modificações; a licença dele é instalada em `licenses\` e o código-fonte está no [SourceForge](https://sourceforge.net/projects/equalizerapo/files/).
