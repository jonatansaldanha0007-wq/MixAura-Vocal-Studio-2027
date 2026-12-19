# MixAura Vocal Premium — Plugin VST3 (Windows 64 bits)

Plugin nativo em **C++ / JUCE 7.0.12 / CMake** para processamento vocal (Trap e Funk), para uso no **FL Studio** e em outras DAWs que aceitam VST3.

## O que o plugin faz
- **15 knobs ligados ao áudio:** CLEAN (passa-altas), CLARITY, WARMTH, AIR, PRESENCE, COMP (threshold), DE-ESS, WIDTH, DELAY, TIME (1/16, 1/8, 1/8 pontuado, 1/4), REVERB, SIZE, BRIGHT, INTENSITY e OUTPUT.
- **EQ paramétrica de 6 bandas** (60 Hz a 12 kHz), com frequência, ganho e Q por banda.
- **Compressor** (threshold, ratio, attack, release, knee e makeup) e **de-esser** em banda acima de 5,5 kHz.
- **Delay ping-pong** sincronizado ao BPM do FL Studio (botão SYNC DAW) ou a um BPM manual.
- **Reverb**, Wet/Dry geral e **largura estéreo** Mid/Side com Haas.
- **MAGIC** (0–100%) com **A/B**: EQ inteligente, compressão extra, saturação harmônica, largura e ambiência.
- **Limiter brickwall com look-ahead + clipper com oversampling**, com teto ajustável (padrão **-1 dBFS**).
- **Qualidade:** Eco (sem oversampling), Normal (2x) e Alta (4x).
- **37 presets** de Trap e Funk, que aparecem na lista de presets do plugin e no menu de presets da DAW.
- Todos os parâmetros podem ser **automatizados**, e o estado é **salvo junto com o projeto** do FL Studio.
- **Medidores IN/OUT**, True Peak estimado por interpolação cúbica 4x e redução de ganho em tempo real.
- Arte original do dragão incorporada ao VST3, com animação suave de respiração, oscilação, brilho e partículas; funciona offline.

## Requisitos para compilar (Windows)
1. **Visual Studio 2022** com a carga de trabalho *Desenvolvimento para desktop com C++*.
2. **CMake 3.22 ou superior**: https://cmake.org/download/ (marque "Add to PATH").
3. **Git**: https://git-scm.com/ (o JUCE 7.0.12 é baixado automaticamente).
   - Sem internet: coloque o JUCE 7.0.12 numa pasta `JUCE` dentro deste projeto. O script usa essa pasta automaticamente.

## Compilar
Dê dois cliques em **`build_windows.bat`**. Ou, no terminal:
```
cmake -S . -B build -G "Visual Studio 17 2022" -A x64
cmake --build build --config Release --target MixAura_VST3
```
Resultado: `build\MixAura_artefacts\Release\VST3\MixAura Vocal Premium.vst3`

## Instalar no FL Studio
1. Copie a pasta **`MixAura Vocal Premium.vst3`** para `C:\Program Files\Common Files\VST3`.
2. No FL Studio, abra **Options > Manage plugins** e clique em **Find more plugins** (ou *Start scan*).
3. Procure por **MixAura Vocal Premium** na lista e marque a estrela (favorito).
4. No Mixer, selecione o canal da voz, clique num slot vazio e escolha **MixAura Vocal Premium**.
5. Para os presets, use a lista no topo do plugin (setas < >) ou o menu de presets do FL Studio.

## Testes automáticos (opcional)
```
cmake -S . -B build-tests -DMIXAURA_BUILD_TESTS=ON
cmake --build build-tests --config Release --target MixAuraTests
```
Os testes rodam o processador real com áudio sintético e verificam:
- se cada knob e parâmetro altera o som;
- os 37 presets;
- o teto de saída;
- taxas de 44,1 a 192 kHz e buffers de 1 a 4096 amostras;
- canal mono;
- salvar e restaurar o estado;
- valores inválidos;
- a criação da interface.

## Licença do JUCE
O JUCE é distribuído sob **GPLv3 ou licença comercial**. Para vender ou distribuir o plugin com código fechado, é preciso uma licença do JUCE (https://juce.com/get-juce). Com a flag `JUCE_DISPLAY_SPLASH_SCREEN=0`, o plugin não mostra a tela "Made with JUCE", o que exige estar em conformidade com uma dessas licenças.

## Estrutura
```
CMakeLists.txt              Configuração CMake (JUCE via FetchContent ou JUCE_PATH)
build_windows.bat           Script de compilação para Windows
Source/PluginProcessor.*    Motor de áudio, parâmetros, presets e estado
Source/PluginEditor.*       Interface preto e dourado (knobs, medidores, A/B, presets)
Source/DSP.h                Filtros biquad, compressor, delay, limiter e clipper
Source/Presets.h            37 presets de fábrica
Tests/ProcessorTests.cpp    Testes automáticos do DSP e da interface
cmake/mingw-w64-x86_64.cmake  Toolchain usado na compilação cruzada de verificação
```


## Revisão de manutenção — expansão para 50 presets

- A biblioteca agora contém 50 presets, agrupados em TRAP, FUNK, DRILL, RAP e REFERÊNCIA.
- O controle CLEAN agora combina HPF, redução ampla e conservadora de regiões de ressonância e um noise gate estéreo com hold e tempos suavizados.
- A interface abre em 900 × 630 px; os limites de redimensionamento existentes foram preservados.
- Os novos nomes de artistas são referências de direção tonal e produção; não são perfis oficiais nem clonagem de voz.
- A suíte JUCE foi atualizada para esperar 50 presets e inclui verificações de agrupamento, gate e 50.000 iterações de integridade dos dados.
- O pacote foi validado com um harness C++ independente para os dados dos 50 presets, os limites dos parâmetros e os blocos CLEAN. A compilação integral VST3 e a suíte JUCE ainda precisam ser executadas em ambiente com JUCE 7.0.12 e toolchain Windows.
