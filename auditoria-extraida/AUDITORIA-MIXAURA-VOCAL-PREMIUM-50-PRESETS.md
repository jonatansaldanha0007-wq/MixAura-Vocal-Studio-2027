# Mix Aura Vocal Premium — revisão de manutenção

## Conteúdo confirmado
- Fonte recebida: `MixAura-Vocal-Premium-FONTE-PRONTO-BUILD-WINDOWS.zip`.
- Os dois ZIPs enviados pelo usuário tinham o mesmo SHA-256 e eram cópias idênticas.
- A fonte original tinha 36 presets.
- A fonte revisada nesta entrega contém 50 presets, sem nomes duplicados, em grupos contínuos: TRAP (20), FUNK (19), DRILL (3), RAP (3) e REFERÊNCIA (5).
- Interface inicial ajustada para 900 × 630 px.

## Alterações feitas
- Adicionados 14 presets, mantendo as categorias separadas e os controles existentes.
- CLEAN agora aplica passa-altas, redução tonal ampla e conservadora em três regiões e noise gate estéreo com hold e tempos suavizados.
- A suíte de testes JUCE foi atualizada para 50 presets, agrupamento por categoria, abertura/fechamento do gate e 50.000 iterações de integridade dos dados.
- Os presets com nomes de artistas são referências de direção tonal/produção, não configurações oficiais nem clonagem da voz de qualquer artista.

## Verificações executadas nesta sessão
- Contagem estrutural: 50 presets.
- Categorias agrupadas: aprovado.
- Nomes duplicados: nenhum.
- Valores de presets finitos e dentro dos intervalos dos parâmetros: 50.000 iterações em harness C++ independente, aprovado.
- Noise gate: ruído baixo reduzido e sinal vocal abre o gate, aprovado no harness C++.
- Processamento do bloco CleanResonance: 100.000 amostras sem NaN/Inf, aprovado no harness C++.
- De-Esser: o código mantém detecção e compressão dinâmica da banda acima de 5,5 kHz; ainda requer teste auditivo com gravações reais.

## Limitações importantes
- A compilação integral VST3 e a suíte JUCE do projeto não foram executadas nesta sessão: JUCE 7.0.12 não está instalado no ambiente e o CMake tenta obtê-lo externamente.
- Portanto, esta entrega é código-fonte revisado, não um VST3 compilado e certificado.
- Os 50.000 casos executados validam os dados dos presets e o harness DSP independente; não equivalem a 50.000 testes auditivos nem substituem a suíte integral do plugin.
- Não é possível confirmar a sonoridade exata de cada preset sem comparar com gravações de referência licenciadas e testar com vozes reais. Os nomes de artistas indicam apenas direção tonal.
- O medidor OUT continua medindo o sinal vocal após limiter antes do efeito sonoro do rugido, conforme a arquitetura original; o rugido é limitado separadamente na proteção final.
