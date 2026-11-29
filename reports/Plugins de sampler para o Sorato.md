# Sorato ocupa a lacuna que o Serato deixou

O Sorato não tem concorrente direto que seja gratuito e local. Até novembro de 2026, o único plugin que reúne **corte automático de música inteira, separação em stems e pads tocáveis** é o Serato Sample 2. Ele é pago e não tem loop por corte, efeitos próprios nem sequenciador. Os DAWs e grooveboxes tratam stems como recurso à parte, quase sempre limitado a 4 faixas. O plano técnico atual do Sorato aguenta bem a pesquisa: JUCE + VST3 + WebView2/React, ONNX Runtime para os stems, Signalsmith Stretch e análise própria via FFT. Cinco pontos, porém, precisam mudar:

1. **Usar JUCE 9.0.6**, e não JUCE 8. O JUCE 8 agora só recebe correções de segurança.
2. **Instalar só as Build Tools do MSVC com Ninja**, sem a IDE do Visual Studio. É o que combina com o editor Orca.
3. **Tratar o DirectML como tecnologia em "manutenção sustentada"**, e não como aposta de futuro.
4. **Considerar os pesos do Demucs sem licença explícita**: aceitáveis para estudo, mas não para redistribuir.
5. **Blindar o carregamento do `onnxruntime.dll`**, porque o Windows 11 já traz uma cópia mais antiga em System32 e o ONNX Runtime anula o `/DELAYLOAD` se não for inicializado manualmente.

Somam-se a isso duas armadilhas específicas do FL Studio: blocos de áudio de tamanho variável e o foco do teclado "engolido" pela WebView. Para um projeto de estudo pessoal, todas as licenças relevantes, inclusive GPL e pesos não comerciais, cabem. A escolha recomendada mantém MIT/MPL no núcleo para não fechar portas no futuro.

## Serato Sample 2 é o único rival que junta corte automático, stems e pads

O Serato Sample 2 define o padrão a igualar. A função "Find Samples" analisa a onda e preenche até **32 pads** com pontos sugeridos (eram 16 antes da versão 2.0). Os modos de corte são manual, aleatório ("Set Random") e por grade ("Set Slicer"). Cada pad tem nível, filtro, ataque, release, reverse, tom e tempo. A separação em 4 stems é em tempo real, e a versão 2.2.0 trouxe volume e automação por stem. O plugin também detecta tom e BPM com sincronia ao projeto, tem MIDI Learn e multi-out por pad ([Serato](https://www.serato.com/sample); [MusicRadar](https://musicradar.com/news/serato-sample-2-stem-separation)). A página do produto não cita efeitos além de filtro e envelope (o Hex FX é vendido à parte), sequenciador interno nem exportação ou arraste de áudio para o DAW ([Serato](https://www.serato.com/sample)). A crítica da MusicRadar aponta como contras **"No looping"**, controle limitado de cada sample e facilidade de criar cue points sem querer ([MusicRadar review](https://musicradar.com/reviews/serato-sample-2-review)).

No FL Studio, que é o host do Sorato, as ferramentas nativas estão separadas. A separação de stems chegou no 21.2, com 4 stems, a partir da Producer Edition, e funciona no nível do host: gera clips na playlist ([Image-Line](https://www.image-line.com/fl-studio-news/fl-studio-21-2-whats-new/)). O Fruity Slicer 2 (FL 2025.2) fatia por sensibilidade de transiente ou por batida e tem envelope por fatia ([manual FL](https://www.image-line.com/fl-studio-learning/fl-studio-online-manual/html/plugins/Fruity%20Slicer%202.htm)). Nenhum deles faz stems nem escolhe "os melhores cortes". O FPC traz ideias prontas para copiar: 2 bancos de 16 pads, camadas por velocity com round-robin, choke por valores CUT/BY e "Output Offset" por pad para o mixer ([manual FPC](https://www.image-line.com/fl-studio-learning/fl-studio-online-manual/html/plugins/FPC.htm)).

Fora do FL, a separação em stems virou item comum em 4 faixas:

| Produto | Stems | Condição |
|---|---|---|
| Ableton Live 12.3 | 4 | Só na edição Suite ([Ableton](https://help.ableton.com/hc/en-us/articles/23730994755996)) |
| MPC Stems | 4 | Add-on de US$ 9,99; ~25 s por minuto de áudio no desktop ([MusicRadar](https://www.musicradar.com/news/akai-mpc-standalone-stem-separation)) |
| Maschine 3 | 4 | Tecnologia iZotope ([MusicRadar](https://www.musicradar.com/music-tech/software-apps/musicians-that-have-invested-in-the-platform-over-the-years-deserve-more-than-this-maschine-3-0-software-review)) |
| Koala | 4 | App móvel ([MusicTech](https://www.musictech.com/news/gear/koala-sampler-app-separates-stems-in-one-tap/)) |
| Logic Pro | 6 (+ guitarra e piano) | Só Mac com Apple silicon ([Apple](https://www.apple.com/newsroom/2025/05/logic-pro-amplifies-beat-making-on-mac-and-ipad-with-advanced-new-capabilities/)) |
| Plugin LALAL.AI | 6, local | Desde maio de 2026; exige assinatura Pro ([BPB](https://bedroomproducersblog.com/2026/05/22/lalal-ai-plugin/)) |

Os recém-chegados de corte automático de 2025-2026 se baseiam em regras, e nenhum tem IA confirmada nem stems. O Loop2Kit (US$ 69, depois US$ 129) transforma loops em kits e tem sequenciador. O ChopBeast 2 faz até 32 cortes ([Sound On Sound](https://www.soundonsound.com/news/pitch-innovations-release-loop2kit); [Plugin Boutique](https://www.pluginboutique.com/product/2-Effects/53-Multi-Effect-/16998-ChopBeast-2)). O Atlas 2 inspira outra direção: um mapa de similaridade feito por IA e um sequenciador com humanize, polirritmo e arraste de MIDI ([MusicTech](https://musictech.net/reviews/software-instruments/algonaut-atlas-2-review/)).

Matriz resumida. Legenda: S = sim, P = parcial, N = não, ? = desconhecido. **Células com \* são conhecimento prévio não verificado nas notas.**

| Recurso | Serato Sample 2 | FL (Slicer 2/Slicex/FPC) | Ableton 12.3+ | MPC 3 + Stems | Maschine 3 | XO | Logic | Atlas 2 | Loop2Kit | LALAL/Fadr VST |
|---|---|---|---|---|---|---|---|---|---|---|
| VST3 no FL/Windows | S | nativo | N | P\* | S\* | S\* | N | S | S | S |
| Corte automático "melhores trechos" | S (32) | N | N | N | N | P\* | N | N | P (loop→kit) | N |
| Corte por transiente / grade / manual | ? / S / S | S / S / S | S\* | S\* | S\* | ? | S / S / S | P | S | N |
| Pads | 32 | FPC 2×16 | rack\* | 16×bancos\* | 16×grupos\* | 8 faixas\* | por tecla | até 64 | S | — |
| Stretch por pad | S | N\* | P\* | S\* | P\* | N\* | N\* | ? | ? | — |
| Choke groups | ? | S (FPC) | S\* | S\* | S\* | ? | N | ? | ? | — |
| Stems por IA | S (4, tempo real) | S (4, host) | S (4, Suite) | S (4, add-on) | S (4) | N | S (6) | N | N | S (até 6) |
| Nível de stem dentro do corte | S | N | N | N | N | N | N | N | N | N |
| Detecção de tom + sincronia | S | P\* | P\* | ? | ? | N | ? | N | ? | N |
| Sequenciador interno | N | via host | via host | S | S | S (2 compassos) | via host | S | S | N |
| Efeitos embutidos | P | via mixer | via devices | S\* | S\* | S\* | P | ? | S | N |
| Arrastar para o DAW | ? | nativo | nativo | P | ? | S (MIDI) | nativo | S | ? | S |
| Multi-out | S | S | S | S\* | S\* | ? | P | ? | ? | — |

Nenhum produto pesquisado tem **máscara de stem por pad** (pad 3 = só bateria, pad 4 = voz + melodia), **sub-stems de bateria** (bumbo/caixa/chimbal) dentro de um sampler, **ranking explicável** dos cortes automáticos, nem o pacote completo de sequenciador + efeitos + arraste de áudio/MIDI num plugin leve. Essa conclusão é inferência: a busca pode não ter alcançado plugins menos conhecidos. Um usuário no fórum da Image-Line chega a dizer que separar percussão "não dá com as ferramentas atuais", mas é opinião, não posição oficial ([fórum Image-Line](https://forum.image-line.com/viewtopic.php?p=2059849)).

## Usuários pagam por velocidade e reclamam de espera, cliques e instabilidade

O que agrada no Serato é a fórmula "soltar a música e já sair tocando": tom e BPM detectados, stretch para o tempo do host, pads prontos. A MusicRadar elogia o **"fluxo ridiculamente rápido"** e o stretch de qualidade, que pode ser desligado para um modo clássico em que pitch e velocidade andam juntos ([MusicRadar review](https://musicradar.com/reviews/serato-sample-2-review)). O Koala é elogiado por "deixar o sampling simples de novo" ([Sound On Sound](https://www.soundonsound.com/reviews/elf-audio-koala-sampler)). Em geral, restrição e velocidade valem mais que profundidade.

As queixas se concentram em poucos pontos:

- **Stems no Serato:** demoram a ativar e pedem muita CPU na análise, e o revisor sentiu falta de um indicador de prontidão ([MusicRadar](https://musicradar.com/reviews/serato-sample-2-review); [suporte Serato](https://support.serato.com/hc/en-us/articles/7645256113551-Stems)).
- **Cortes de região no Serato:** criar um corte que toque só um trecho é "meio desajeitado" ([fórum Serato](https://serato.com/forum/discussion/1683679)).
- **Ferramentas nativas do FL:** o Slicer 2 é "super lento e tedioso" para música inteira e não tem botão de loop ([fórum Image-Line](https://forum.image-line.com/viewtopic.php?p=2052268)). O Slicex tem curva de aprendizado íngreme ([Equipboard](https://equipboard.com/items/slicex)).
- **XO:** o sequenciador é limitado a 2 compassos e o arraste de MIDI "degrada a batida" ([KVR](https://www.kvraudio.com/forum/viewtopic.php?p=8481252)).
- **MPC 3:** crashes e regressões aparecem em vários tópicos ([mpc-forums](https://www.mpc-forums.com/viewtopic.php?p=1890702)).
- **Ableton:** cliques nas bordas das fatias pedem fades ([Ableton](https://help.ableton.com/hc/en-us/articles/209072629-Warping-in-Simpler)).
- **Artefatos de stem:** o "warbling" é visto como inevitável, e processar mais rápido custa precisão ([MusicRadar, teste de 11 ferramentas](https://www.musicradar.com/music-tech/i-tested-11-of-the-best-stem-separation-tools-and-you-might-already-have-the-winner-in-your-daw)).
- **Assinaturas:** a maioria rejeita e prefere licença perpétua ([GearNews](https://www.gearnews.com/plugin-subscriptions-why-the-hate-should-you-go-perpetual)).

Os iniciantes, por sua vez, aprendem a "fazer o loop e depois cortar", a cortar em cada caixa ou chimbal e a usar o auto-slice como ponto de partida ([Gearspace](https://gearspace.com/threads/sampling-for-beginners.620579/); [eMastered](https://emastered.com/blog/how-to-chop-samples)). A queixa típica é acabar com "caixas aleatórias" vazando nos cortes melódicos, o que é um argumento direto a favor de cortar sobre um stem.

Daí saem requisitos de produto (inferência):

- **Stems:** rodam em segundo plano, com progresso por stem e cache em disco.
- **Corte da música inteira:** é instantâneo, com loop por corte, cortes de região e pontos fáceis de ajustar.
- **Pontos de corte:** encaixam no cruzamento por zero e recebem micro-fades.
- **Edição:** tem undo/redo robusto e algum modificador para criar pontos, assim ninguém cria corte sem querer.
- **Estabilidade:** vem antes de quantidade de recursos.
- **Tom e BPM:** aparecem com confiança visível e botão ×2/÷2.
- **Arraste de MIDI:** preserva o timing exato.

## RoFormer lidera a qualidade, mas HTDemucs ainda é o melhor ponto de partida multi-stem

**Estado da arte.** Para voz e instrumental, a família RoFormer lidera. Na tabela do ZFTurbo, que usa um conjunto de avaliação próprio e não MUSDB, o SDR de voz fica assim ([ZFTurbo](https://github.com/ZFTurbo/Music-Source-Separation-Training/blob/main/docs/pretrained_models.md)):

| Modelo | SDR de voz |
|---|---|
| BS PolarFormer | 11,00 |
| Mel-Band RoFormer (KimberleyJensen) | 10,98 |
| BS-RoFormer (viperx) | 10,87 |
| HTDemucs4 (fine-tune do MVSep) | 8,78 |

O HTDemucs v4 continua sendo o modelo aberto multi-stem mais prático. Ele tem 4 stems e chega a **9,00 dB de SDR no MUSDB HQ**. O htdemucs_ft dá um ganho pequeno por 4× mais tempo. O htdemucs_6s acrescenta uma guitarra "ok" e um piano com "muito vazamento e artefatos". O segmento máximo é de **7,8 s**, o que obriga a processar em blocos. Atenção: **o repositório foi arquivado em 1º de janeiro de 2025**, e as correções vão para o fork `adefossez/demucs` ([README Demucs](https://github.com/facebookresearch/demucs)). Os números de SDR de fontes diferentes não são comparáveis: o SCNet, por exemplo, lista o HTDemucs com 7,52 sem dados extras ([SCNet](https://arxiv.org/pdf/2401.13276)).

**Sub-stems de bateria.** O DrumSep MDX23C chega a bumbo 16,66 / caixa 11,53 / tons 12,33, mas fica fraco em **chimbal (4,04)** e pratos (6,36) ([ZFTurbo](https://github.com/ZFTurbo/Music-Source-Separation-Training/blob/main/docs/pretrained_models.md)). O LarsNet separa 5 peças a partir de um stem de bateria, mais rápido que tempo real, mas seus pesos são **CC BY-NC 4.0**. Ele já roda num plugin JUCE de código aberto, o LARS, via LibTorch ([arXiv](https://arxiv.org/abs/2312.09663v3); [LARS](https://github.com/EdoardoMor/LARS)).

**Tamanhos e velocidade.** Uma música de 3–4 minutos leva da ordem de segundos na GPU e cerca de um minuto na CPU. Não há como fazer isso em tempo real na CPU. Os dados das notas:

| Medição | Resultado | Fonte |
|---|---|---|
| Pesos ggml f16 do demucs.cpp | htdemucs **81 MB**, htdemucs_6s 53 MB, cada modelo ft 81 MB | [demucs.cpp](https://github.com/sevagh/demucs.cpp) |
| Mixxx (htdemucs em ONNX) | **21,24 s por minuto de áudio** na CPU com ORT C++; 1,86 s/min na GPU (hardware não informado) | [Mixxx GSoC 2025](https://mixxx.org/news/2025-10-27-gsoc2025-demucs-to-onnx-dhunstack/) |
| Export ONNX do htdemucs_ft | ~316 MB por especialista em fp32; ~22 s por especialista numa música de 3 min em CPU M4 Pro | [dev.to](https://dev.to/stevecase430/i-exported-ht-demucs-ft-to-onnx-in-2026-4-blockers-everyone-else-gave-up-on-4f8k) |
| BS PolarFormer em ONNX | **0,40 s por bloco de 8 s** com DirectML numa RTX 5070 (~9 s por música); exige ORT ≥ 1.30 | [kickvn HF](https://huggingface.co/kickvn/bs-polarformer-onnx) |
| BS-RoFormer 4 stems da silverdaw | ~257 MB em fp16; só ops padrão (opset 17), roda em DirectML | [silverdaw HF](https://huggingface.co/silverdaw/bs-roformer-rhythm-onnx) |

Não há medições de VRAM nem de CPU x64 Ryzen/Intel no Windows. O protótipo de linha de comando previsto no plano é justamente o lugar para medir isso.

**Como rodar em C++.** Há dois caminhos viáveis, e o plano já prevê os dois.

O primeiro é **ONNX Runtime com o EP DirectML, caindo para o EP de CPU**. O obstáculo é que o ONNX não tem tipos complexos, então a STFT não exporta. Isso já foi resolvido de três formas:

- O Mixxx reescreveu STFT e iSTFT como Conv1d, com paridade de SI-SDR dentro de 0,1 dB ([Mixxx](https://mixxx.org/news/2025-10-27-gsoc2025-demucs-to-onnx-dhunstack/)).
- O `sevagh/demucs.onnx` faz a STFT no C++ do host ([demucs.onnx](https://github.com/sevagh/demucs.onnx)).
- Os exports de RoFormer recebem a parte real e a imaginária como entradas separadas ([silverdaw](https://huggingface.co/silverdaw/bs-roformer-rhythm-onnx)).

Recomendação (inferência): fazer **STFT/iSTFT no C++** para todos os modelos. Assim existe um único caminho de DSP.

O segundo caminho é o **demucs.cpp**: MIT, Eigen header-only, só CPU, sem DLL, com qualidade "praticamente idêntica ao PyTorch". A documentação de build cobre só Linux, então o build no Windows não está verificado ([demucs.cpp](https://github.com/sevagh/demucs.cpp)).

**Status do DirectML (muda o plano).** A Microsoft diz que o DirectML "continua suportado", mas está em *sustained engineering*. O trabalho novo foi para o **Windows ML**, GA desde setembro de 2025, com as mesmas APIs do ORT e escolha automática do EP do fabricante ([Microsoft](https://learn.microsoft.com/windows/ai/directml); [WindowsML](https://github.com/microsoft/WindowsML)). O EP DirectML também **não permite chamadas `Run` concorrentes na mesma sessão** ([ORT docs](https://onnxruntime.ai/docs/execution-providers/DirectML-ExecutionProvider.html)), então a inferência fica serializada numa única thread de trabalho. Para estudo pessoal, DirectML continua sendo a escolha mais simples para qualquer GPU DirectX 12. Windows ML fica como opção para explorar depois.

**Licença dos pesos (confirma e detalha o risco do plano).** O código do Demucs é MIT, mas o README não dá licença para os pesos. Fontes de terceiros citam o autor dizendo que eles servem a "fins científicos". A citação é de segunda mão, e uma das fontes, a AudioShake, é concorrente ([bandscope #1181](https://github.com/ContextualWisdomLab/bandscope/issues/1181); [AudioShake](https://audioshake.ai/post/can-demucs-be-used-commercially-musdb18-model-weights-licensing)). Exports de RoFormer aparecem como MIT, mas foram treinados no MUSDB18-HQ, cujos termos são de pesquisa, e a extensão disso aos pesos "não está resolvida" ([silverdaw](https://huggingface.co/silverdaw/bs-roformer-rhythm-onnx)). Para estudo pessoal, tudo isso é aceitável. Se um dia houver distribuição pública, os pesos não devem ir no instalador: o melhor é baixá-los no primeiro uso ou deixar o usuário apontar o arquivo.

## O onnxruntime.dll do System32 é a armadilha número um

O plano já prevê `LoadLibraryEx` + delay-load. A pesquisa mostra que isso só funciona com três cuidados extras.

1. **Uma cópia antiga em System32 tem prioridade.** O Windows recente traz um `onnxruntime.dll` antigo em System32 (Windows ML). Ele passa à frente da cópia que fica ao lado do plugin. O rvc-vst3 carrega explicitamente a cópia própria ([rvc-vst3](https://github.com/fredy-four-forty/rvc-vst3/releases/tag/v0.4.0)), e usuários JUCE resolveram **renomeando a DLL** ([fórum JUCE](https://forum.juce.com/t/our-first-commercial-plugin-using-onnx/58195?page=2)).
2. **O ORT anula o `/DELAYLOAD` se não for inicializado manualmente.** O ORT chama a DLL durante a inicialização estática ([issue #3172](https://github.com/microsoft/onnxruntime/issues/3172)), por isso é preciso **`ORT_API_MANUAL_INIT`**, com a API inicializada no primeiro uso ([rvc-vst3](https://github.com/fredy-four-forty/rvc-vst3/releases/tag/v0.4.0)).
3. **Nada de configurar diretórios de DLL para o processo inteiro.** Dentro de um plugin, as dependências são buscadas na pasta do executável do host, e APIs como `SetDefaultDllDirectories`/`AddDllDirectory` afetam todo o processo. O anira descarta essas APIs e prefere um hook de delay-load ([anira #232](https://github.com/anira-project/anira/issues/232)). DLLs de provider antigas esquecidas na pasta também já derrubaram DAWs ([vc-rs](https://github.com/shirohata/vc-rs/blob/main/crates/vc-vst3/README.md)).

Receita (inferência):

1. Linkar com `/DELAYLOAD:sorato_onnxruntime.dll` e definir `ORT_API_MANUAL_INIT`.
2. Achar a pasta do módulo do plugin e chamar `LoadLibraryExW` com o caminho absoluto dentro de `Sorato.vst3\Contents\x86_64-win\`, antes de qualquer chamada Ort.
3. Criar a sessão ORT só quando o usuário pedir stems, nunca no construtor. O scanner do FL instancia plugins.
4. Se a DLL falhar, desativar os recursos de IA em vez de derrubar o FL.
5. Garantir que a geração do `moduleinfo.json` (VST3_AUTO_MANIFEST), que carrega o plugin no build, também encontre a DLL.

Um ponto continua aberto: não está verificado se o próprio FL carrega um runtime ONNX para a separação nativa dele.

O pipeline de stems recomendado (inferência) segue estes passos:

1. Reamostrar a fonte para **44,1 kHz estéreo**.
2. Processar em blocos com sobreposição: 7,8 s no HTDemucs, 8 s nos RoFormer.
3. Rodar num job de `juce::ThreadPool` com cancelamento e progresso.
4. Gravar cada stem em cache com a chave **hash do arquivo + id do modelo**.
5. Liberar prévias progressivas para a UI.

Comece com o htdemucs de 4 stems (~80 MB) como padrão. RoFormer e htdemucs_ft entram como modos "HQ" opcionais. O 6s fica marcado como "experimental", e DrumSep MDX23C vem depois para bumbo, caixa e tons.

## Time-stretch, onsets, BPM e tom cabem em código MIT ou feito à mão

**Stretch e pitch.** O **Signalsmith Stretch (MIT)** confirma a escolha do plano. Tem controle de formante (`setFormantFactor`, `compensatePitch`) e latência dividida em entrada e saída. Soa melhor entre 0,75× e 1,5× e é "computacionalmente pesado": builds de debug chegam a ser 10× mais lentos ([Signalsmith](https://github.com/Signalsmith-Audio/signalsmith-stretch)). Alternativas:

- **Bungee (MPL-2.0):** um phase vocoder mais leve que aceita velocidade zero e negativa. Serve para scratch e reverse ([Bungee](https://github.com/bungee-audio-stretch/bungee)).
- **Rubber Band v4 (engine R3):** provavelmente a melhor qualidade aberta, mas é **GPL** ou licença comercial ([Breakfast Quay](https://breakfastquay.com/rubberband/)).
- **SoundTouch:** LGPL ([surina.net](https://www.surina.net/soundtouch/)).
- **zplane élastique:** SDK comercial negociado ([zplane](https://licensing.zplane.de/licensing)).

Não foi achada nenhuma comparação cega recente entre eles. O plano já acerta a arquitetura (inferência): pitch por reamostragem, no estilo MPC, por nota, e o stretch pré-renderizado em segundo plano a cada mudança de BPM ou de tom. Assim a latência no caminho de áudio é zero. Para reamostrar no carregamento, use o **r8brain-free-src (MIT)**, header-only e testado com MSVC ([r8brain](https://github.com/avaneev/r8brain-free-src)).

**Onsets.** A pesquisa refina o plano: em vez de spectral flux puro com Hann 1024 e hop 512, use **magnitude log-comprimida + SuperFlux**. O SuperFlux aplica um filtro de máximo ao longo do eixo de frequência e reduziu falsos positivos em material com vibrato em até 60% ([DAFx](https://dafx.de/paper-archive/details/0oee-99Z88WL7pSo749gcA); [PHENICX](https://phenicx.upf.edu/node/88.html)). Pipeline sugerido (inferência):

1. STFT com janela de ~2048 e hop de 441 (~100 fps).
2. Limiar adaptativo e máximo local.
3. Distância mínima de 30–50 ms.
4. Para os "N melhores", ordenar os picos pela altura acima do limiar e escolher gulosamente respeitando a distância.
5. Recuar cada início até o mínimo de energia anterior e encaixar no cruzamento por zero, com fades de 1–5 ms.

Não há documentação de como Serato, Ableton ou Slicex escolhem os cortes. Bibliotecas prontas servem só de referência: aubio é GPL, Essentia é AGPL e os modelos do madmom são CC BY-NC-SA ([aubio](https://aubio.org/); [Essentia](https://essentia.upf.edu/licensing_information.html); [madmom](https://github.com/CPJKU/madmom)).

**BPM.** A autocorrelação do plano basta para loops. A pesquisa sugere três reforços (inferência):

- ampliar a faixa para 60–200 BPM, com prior em torno de 120;
- usar a heurística do tamanho do loop (BPM = 60 × batidas / duração, com 4, 8, 16 ou 32 batidas);
- oferecer botões ×2/÷2 para erros de oitava.

Para precisão de estado da arte, o **Beat This!** tem **código e pesos MIT**, com um modelo pequeno de ~2 M parâmetros (8,1 MB) e F1 de batida de 89,1 no GTZAN ([beat_this](https://github.com/CPJKU/beat_this); [arXiv](https://arxiv.org/html/2407.21658v1)). Não há export ONNX oficial, então a viabilidade é inferência. O BTrack é GPLv3 ([BTrack](https://github.com/adamstark/BTrack)).

**Tom.** Cromagrama mais correlação com perfis funciona, mas os perfis de Krumhansl do plano não são a melhor escolha para loops eletrônicos. No GiantSteps, que é música eletrônica, os resultados foram ([Korzeniowski & Widmer](https://ar5iv.arxiv.org/html/1706.02921)):

| Sistema | Acerto exato |
|---|---|
| CNN | 67,9% |
| Perfil EDMM | 63,7% |
| Perfil EDMA | 57,8% |
| Perfis clássicos | 33,6% |

Recomendação: oferecer os perfis edma/edmm (dos scripts do Faraldo, [edmkey](https://www.github.com/angelfaraldo/edmkey)) e mostrar a confiança, isto é, a distância entre a primeira e a segunda tonalidade. Em one-shots, mostrar "ambíguo". O libKeyFinder é GPL-3.0 e depende de FFTW ([libkeyfinder](https://github.com/mixxxdj/libkeyfinder)).

## JUCE 9, só o compilador MSVC e a WebView redefinem a base do projeto

**Toolchain sem a IDE.** O usuário edita no Orca, então não precisa do Visual Studio Community. Basta o **compilador MSVC**, que vem nas **Build Tools for Visual Studio 2022** (ou 2026). A instalação é a carga `Microsoft.VisualStudio.Workload.VCTools` com os componentes recomendados, que **não vêm por padrão** e precisam ser pedidos com `--add` ou `--includeRecommended`:

- `VC.Tools.x86.x64` (MSVC v143);
- `Windows11SDK.26100`;
- `VC.CMake.Project`, que já traz CMake e Ninja.

([Microsoft](https://learn.microsoft.com/en-us/visualstudio/install/workload-component-id-vs-build-tools?view=vs-2022))

O JUCE pede no mínimo VS 2019, **CMake 3.22** e C++17, e o C++20 é suportado desde a 8.0.2 ([README JUCE](https://github.com/juce-framework/JUCE/blob/master/README.md); [CHANGE_LIST](https://github.com/juce-framework/JUCE/blob/master/CHANGE_LIST.md)). O MinGW **não é mais suportado**. O clang-cl "deve funcionar", mas não está listado oficialmente ([fórum JUCE](https://forum.juce.com/t/cmake-windows/64753)).

Fluxo prático (inferência):

1. Abrir o terminal com `vcvars64.bat` (ou "Developer PowerShell"), ou iniciar o Orca a partir dele, para herdar `cl.exe` e o SDK.
2. Rodar `cmake --preset` com o gerador **Ninja**.
3. Manter o repositório num caminho curto, por exemplo `C:\dev\sorato`. O JUCE 8.0.14 reduziu a profundidade da árvore de build justamente por causa do limite MAX_PATH ([CHANGE_LIST](https://github.com/juce-framework/JUCE/blob/master/CHANGE_LIST.md)).

Os comandos winget sugeridos nas notas não foram verificados nesta pesquisa.

**Versão e licença (muda o plano).** **O JUCE 9 saiu em 21 de julho de 2026**, e a versão atual é a **9.0.6, de 19 de novembro**. A linha 8 só recebe versões de segurança (8.0.17-security, de 2 de novembro). A 9.0.1 trouxe um **pacote npm em TypeScript para integração com a WebView**, cujo nome e API não foram verificados ([releases JUCE](https://github.com/juce-framework/JUCE/releases); [anúncio JUCE 9](https://forum.juce.com/t/juce-9-is-available-now/69175)). A licença continua dupla, **AGPLv3 ou comercial**, e o tier Starter é gratuito até US$ 20 mil/ano de receita. O JUCE 9 não mudou preços nem EULA, e nenhuma página atual cita splash screen ([juce.com](https://juce.com/get-juce/); [fórum JUCE](https://forum.juce.com/t/juce-9-no-pricing-or-eula-changes/69000)). O VST3 SDK é **MIT desde a 3.8.0**, incluída no JUCE 8.0.11 ([CHANGE_LIST](https://github.com/juce-framework/JUCE/blob/master/CHANGE_LIST.md)). Recomendação: **fixar o JUCE 9.0.6** via FetchContent ou submódulo.

No `juce_add_plugin`:

- `FORMATS VST3 Standalone`;
- `IS_SYNTH TRUE` e `NEEDS_MIDI_INPUT TRUE`;
- `NEEDS_WEBVIEW2 TRUE`;
- `PLUGIN_CODE` e `PLUGIN_MANUFACTURER_CODE` **explícitos**, porque o padrão é aleatório a cada configure;
- `COPY_PLUGIN_AFTER_BUILD` com `VST3_COPY_DIR` apontando para uma pasta gravável pelo usuário, porque a pasta padrão pode exigir admin ([CMake API](https://github.com/juce-framework/JUCE/blob/master/docs/CMake%20API.md)).

Essa pasta é então adicionada ao Plugin Manager do FL (inferência).

**VST3 vs CLAP.** O FL Studio 2024+ carrega VST 1/2, VST3 e CLAP ([manual FL](https://www.image-line.com/fl-studio-learning/fl-studio-online-manual/html/plugins_supported.htm)). O **JUCE 9 ainda não tem CLAP nativo**: o roadmap de 2024 prometia, mas o anúncio do 9 deixou isso para o trabalho futuro do "AudioProcessor v2" ([anúncio JUCE 9](https://forum.juce.com/t/juce-9-is-available-now/69175)). O `clap-juce-extensions` (MIT, não oficial) suporta JUCE 6/7/8 e não menciona o 9 ([clap-juce-extensions](https://github.com/free-audio/clap-juce-extensions)). Se os dois formatos estiverem instalados, o FL tende a carregar o VST3 ([fórum Image-Line](https://forum.image-line.com/viewtopic.php?p=1977912)). Conclusão: VST3 agora e CLAP como experimento opcional no fim. O VST2 está fora, porque o SDK não é mais licenciado.

**WebView2 no plugin.** O exemplo oficial `WebViewPluginDemo.h` usa:

- backend webview2;
- `withUserDataFolder` numa pasta gravável;
- `withNativeIntegrationEnabled`;
- relays (`WebSliderRelay` etc.) com `Web*ParameterAttachment`;
- `withResourceProvider` servindo um zip embutido.

([exemplo JUCE](https://github.com/juce-framework/JUCE/blob/master/examples/Plugins/WebViewPluginDemo.h)) Sem uma pasta de dados gravável, o WebView2 "pode funcionar incorretamente" dentro de plugins ([docs JUCE](https://docs.juce.com/master/classjuce_1_1WebBrowserComponent_1_1Options_1_1WinWebView2.html)). Plugins com WebView já crasharam ao abrir até receberem `JUCE_USE_WIN_WEBVIEW2_WITH_STATIC_LINKING=1` ([fórum JUCE](https://forum.juce.com/t/webview2-setup/44294)). Há também um relato antigo, da era JUCE 7, de tela em branco ao reabrir o editor, sem correção aceita ([fórum JUCE](https://forum.juce.com/t/webview2-has-no-display-when-reloading-inside-a-plugin-editor-wrapper/57099)).

O plano não previa o foco do teclado. **Quando a WebView tem foco, ela engole todas as teclas**, inclusive a barra de espaço do FL ([fórum JUCE](https://forum.juce.com/t/fixing-webview-keyboard-focus-issue/63987)). No FL, a correção documentada é a opção do wrapper **"Allow FL Studio to process keyboard presses when the keyboard focus option is on"**, salva por tipo de plugin ([manual wrapper](https://www.image-line.com/fl-studio-learning/fl-studio-online-manual/html/plugins/wrapper.htm); [fórum JUCE](https://forum.juce.com/t/vst3-plugin-in-fl-studio-2021-spacebar-not-being-passed-onto-daw/55214)). O atalho via HWND avô é tentativa e erro, não verificado.

Inferências para a WebView:

- Criar a WebView só no editor, nunca no processor.
- Compartilhar uma pasta de dados por usuário (`%LOCALAPPDATA%\Sorato\WebView2`) entre instâncias, para reduzir memória.
- No desenvolvimento, apontar para o Vite em `localhost:5173`, passando essa origem ao resource provider.

**Particularidades do FL.**

- **Blocos de áudio variáveis:** o FL chama `processBlock` com qualquer tamanho, às vezes 1 amostra. Isso quebra filtros e convolução ([fórum JUCE](https://forum.juce.com/t/dealing-with-variable-block-size-and-dsp-in-fl-studio/51385)). Trate o `samplesPerBlock` como limite superior. O pluginval também chama com blocos maiores que o preparado e considera a **strictness 5** o mínimo para compatibilidade ([pluginval](https://github.com/Tracktion/pluginval)).
- **Nomes de notas:** o FL chama a nota MIDI 60 de **C5** ([Novation](https://support.novationmusic.com/hc/en-gb/articles/4886437587474)). Isso confirma a convenção do plano: as notas 36–51 aparecem como C3–D#4 no FL.
- **Saídas múltiplas:** "Auto map outputs" leva as saídas de um gerador para faixas consecutivas do mixer ([manual wrapper](https://www.image-line.com/fl-studio-learning/fl-studio-online-manual/html/plugins/wrapper.htm); [fórum Image-Line](https://forum.image-line.com/viewtopic.php?p=2051140)).
- **Arraste para fora:** há um relato de que `performExternalDragDropOfFiles` funciona no FL ([fórum JUCE](https://forum.juce.com/t/external-drag-and-drop-problem-in-plugin-with-some-daws/31380)). Soltar direto na Playlist não foi verificado.
- **Renderização offline:** o wrapper tem "Notify about rendering mode", que avisa o plugin quando o FL renderiza.

## Recomendações: stack, features e roadmap

**Stack escolhida.**

| Camada | Escolha | Muda o plano? |
|---|---|---|
| Framework | **JUCE 9.0.6** fixado (AGPLv3/Starter para uso pessoal) | Sim: era JUCE 8 |
| Toolchain | Build Tools VS 2022 (MSVC v143 + Win11 SDK 26100) + CMake ≥ 3.22 + Ninja, presets, terminal com vcvars no Orca | Sim: era a IDE do VS 2022 |
| Formatos | VST3 instrumento + Standalone; CLAP opcional no fim | Confirma |
| UI | `WebBrowserComponent` WebView2 estático + React/Vite/TS + relays; pacote npm TS do JUCE 9 | Confirma, com mais cuidados |
| Stems | ONNX Runtime fixado + DirectML/CPU, DLL renomeada, `ORT_API_MANUAL_INIT`, STFT no C++; htdemucs 4s padrão, RoFormer HQ; plano B demucs.cpp | Confirma, com mais cuidados; DirectML em manutenção |
| Stretch | Signalsmith Stretch pré-renderizado; Bungee para scratch/reverse | Confirma e amplia |
| Reamostragem | r8brain-free-src no carregamento; Hermite cúbico por voz | Novo |
| Análise | SuperFlux próprio, ACF + heurística de loop para BPM, cromagrama + perfis EDM para tom; Beat This! opcional | Refina |
| Validação | AudioPluginHost → pluginval nível 5 → FL com "fixed size buffers" ligado e desligado | Novo (pluginval) |

**Lista completa de features do Sorato.** A priorização é inferência, feita a partir das lacunas de mercado e das reclamações citadas acima.

| Prioridade | Feature |
|---|---|
| **Must** | Carregar WAV/MP3/FLAC/AIFF por arraste ou Browse, com decode e reamostragem em segundo plano |
| **Must** | Forma de onda com zoom, preview, clique para tocar, duplo clique para posicionar o playhead, botão de loop |
| **Must** | Corte automático "N melhores" (SuperFlux + ranking) para 16 pads, com sensibilidade e distância mínima |
| **Must** | Modos de corte: transiente, grade (1/4, 1/8, 1/16 pelo BPM), divisões iguais, manual; cortes de região (início/fim) |
| **Must** | Encaixe no cruzamento por zero + fades de 1–5 ms; adicionar ponto só com modificador |
| **Must** | 16 pads nas notas MIDI 36–51 com offset de amostra exato; mouse e teclado do PC |
| **Must** | Por pad: ganho, pan, pitch, ADSR, filtro, reverse, modos Hit/Hold/Loop |
| **Must** | Modo clássico (pitch + velocidade juntos) e modo stretch (Signalsmith pré-renderizado) |
| **Must** | Detecção de BPM (com ×2/÷2) e tom (com confiança); opção "usar tempo do FL" |
| **Must** | Sincronia com o transporte do FL (`getPosition`, ppq por bloco) |
| **Must** | Separação local em 4 stems em segundo plano, com progresso por stem, cancelamento e cache em disco (hash + modelo) |
| **Must** | Camadas de stem com mute/solo/volume; "cortar este stem" |
| **Must** | Undo/redo ilimitado (`UndoManager`) |
| **Must** | Estado no .flp: APVTS + caminhos + hash, sem áudio embutido; autosave à prova de crash |
| **Must** | Parâmetros automatizáveis ligados à UI por relays |
| **Must** | Carregamento seguro da DLL do ORT: IA desativada sem derrubar o FL se falhar |
| **Must** | `processBlock` seguro em tempo real com blocos variáveis; aprovado no pluginval nível 5 |
| **Should** | Seletor de qualidade dos stems: Rápido (htdemucs) / HQ (RoFormer ou htdemucs_ft) |
| **Should** | Máscara de stem por pad, com níveis automatizáveis (diferencial inédito) |
| **Should** | 32 pads ou bancos A/B |
| **Should** | Choke groups (CUT/BY no estilo FPC) |
| **Should** | Pool de 32 vozes com roubo suave |
| **Should** | Arrastar corte ou stem como WAV e padrão como MIDI para o FL, com timing exato |
| **Should** | Exportar WAV 16/24 bits, MIDI e ZIP |
| **Should** | Vibe XY (filtro SVF + reverb) e presets Tape/Crush/Space/Clean com `SmoothedValue` e oversampling na saturação |
| **Should** | Sequenciador de 16/32/64 passos sincronizado ao FL, com swing e humanize |
| **Should** | Gravar take como eventos MIDI quantizados |
| **Should** | Saídas múltiplas (principal + uma estéreo por camada) com "Auto map outputs" |
| **Should** | UI redimensionável e HiDPI (testar a 125% e 150%) |
| **Should** | Atalhos de teclado; dica na UI sobre a opção de teclado do wrapper do FL |
| **Should** | Velocity → volume; MIDI Learn |
| **Could** | Sub-stems de bateria (DrumSep MDX23C: bumbo/caixa/tons; chimbal e pratos fracos) |
| **Could** | 6 stems (htdemucs_6s marcado como experimental) |
| **Could** | Rótulos de papel nos cortes (bumbo, caixa, frase vocal, acorde) e aviso de "vazamento de bateria" em cortes melódicos |
| **Could** | "Trocar por corte parecido" (similaridade espectral, no estilo Atlas/Sononym); mapa visual de cortes no estilo XO |
| **Could** | "Flip it": variações por regras (euclidiano, densidade), reordenar cortes no tom |
| **Could** | Camadas por velocity e round-robin (Cycle/Random) no estilo FPC |
| **Could** | Encaixar o pitch do pad no tom ou escala do projeto |
| **Could** | Scratch/reverse em tempo real com Bungee; preservação de formante |
| **Could** | Beat This! via ONNX para batidas e downbeat |
| **Could** | Export de kit como `.dspreset`/SFZ |
| **Could** | Build CLAP via clap-juce-extensions (se compatível com JUCE 9) |
| **Could** | Ask Sorato (LLM com ferramentas e undo; só texto sai da máquina) |
| **Could** | Nota na UI: "para estudo; libere os samples antes de lançar" |

**Roadmap em fases.** Cada fase termina rodando no FL. Ajustes em relação ao plano: o protótipo ONNX vira uma trilha paralela já cedo, e a fase 0 ganha toolchain, pluginval e WebView endurecida.

| Fase | Entrega | Riscos tratados |
|---|---|---|
| 0 | Build Tools + Ninja + presets; JUCE 9.0.6; VST3 + Standalone vazio com página React (Vite em dev, zip embutido em release); códigos de plugin fixos; pasta de cópia gravável; pluginval no fluxo | Pasta de dados da WebView, link estático, foco do teclado, reabrir o editor |
| 0b (paralela) | Linha de comando: WAV → 4 stems com ORT DirectML/CPU, DLL renomeada + `ORT_API_MANUAL_INIT`; medir tempo e VRAM na máquina | DLL do System32, desempenho real |
| 1 | Carregar áudio, reamostrar com r8brain, picos, preview, loop/playhead | Threads, troca atômica de buffers |
| 2 | Onsets SuperFlux + "N melhores" + modos de corte, 16 pads pelo piano roll, zero-crossing/fades | Blocos variáveis do FL, offsets de MIDI |
| 3 | Parâmetros por pad, Hit/Hold/Loop, BPM/tom com confiança, stretch pré-renderizado, ValueTree/undo, estado no .flp | Automação, estado |
| 4 | Integrar os stems no plugin: job em segundo plano, cache, progresso, camadas mute/solo, cortar sobre stem, Rápido/HQ | Run serializado no DirectML, sessão lazy |
| 5 | Vibe XY + presets, choke groups, pool de vozes | Cliques, aliasing |
| 6 | Sequenciador sincronizado com o FL, swing/humanize, gravar take, Flip it por regras | ppq, loop do transporte |
| 7 | Export WAV/MIDI/ZIP e arraste para o FL | Arraste a partir da WebView, soltar na Playlist |
| 8 | Saídas múltiplas, máscara de stem por pad, 32 pads, 6 stems/DrumSep | Barramentos no FL |
| 9 | Extras: similaridade, CLAP, Beat This!, Ask Sorato | Compatibilidade do JUCE 9 com clap-juce-extensions |

## Conclusão

O valor de estudo e de produto do Sorato está menos nos componentes isolados e mais na integração. Stems e stretch hoje são peças disponíveis, abertas e documentadas. O que nenhum concorrente faz bem é o fluxo inteiro dentro do Channel Rack, sem nuvem nem assinatura: escolha explicável dos cortes, stems usados como máscara por pad e saída limpa para o piano roll e o mixer. Por isso a engenharia mais difícil e mais instrutiva não é o modelo de IA. É a "costura": carregar DLLs num processo alheio, manter o tempo real com blocos de tamanho arbitrário e fazer a WebView conviver com o teclado e a escala do FL.

Duas apostas do plano merecem revisão periódica, porque o chão está se movendo. A primeira é o DirectML: a Microsoft já direciona tudo para o Windows ML. A segunda é o CLAP: o JUCE adiou o suporte nativo para o AudioProcessor v2. Isolar a inferência atrás de uma interface própria (`StemSeparator`) e manter o núcleo em licenças MIT/MPL custa pouco agora. Isso deixa abertas tanto a troca de backend quanto uma eventual distribuição. Nesse caso, só os pesos do Demucs e do LarsNet precisariam ser substituídos ou baixados à parte.
