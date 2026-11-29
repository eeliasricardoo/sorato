> **Atualização:** a pesquisa em `reports/Plugins de sampler para o Sorato.md` mudou três pontos deste plano.
> (1) Usar **JUCE 9.0.6**, não o 8. (2) Basta o compilador MSVC (Build Tools), não a IDE do Visual Studio.
> (3) O código já começou: veja o `README.md` na raiz (fases 0 a 2).

# Sorato — Plano técnico (JUCE, rodando no FL Studio)

Projeto de estudo pessoal: um sampler em plugin **VST3** (e app standalone) que
corta um áudio sozinho, separa os instrumentos e transforma tudo em pads
tocáveis pelo piano roll do FL Studio. Interface baseada nas telas v3 do Figma
(frames 08–11).

---

## 1. Decisões principais

| Tema | Decisão | Motivo |
|---|---|---|
| Linguagem do áudio | **C++20 + JUCE 8** | Padrão da indústria, mesmo caminho do Serato |
| Formato | **VST3 instrumento** + **Standalone** | O FL Studio carrega VST3; o Standalone testa sem abrir a DAW. VST2 não dá mais (SDK descontinuado) |
| Interface | **React dentro do plugin** via `WebBrowserComponent` do JUCE 8 (WebView2 no Windows) | Reaproveita o design do Figma; o C++ cuida só do áudio |
| Build | CMake + Visual Studio 2022, JUCE baixado pelo CMake (`FetchContent`) | Sem instalar o JUCE à mão |
| Separar instrumentos | **HTDemucs** em ONNX rodando com **ONNX Runtime C++ + DirectML** | Usa qualquer GPU DirectX 12 no Windows; muito mais rápido que no navegador |
| Tempo sem mudar pitch | **Signalsmith Stretch** (C++, header-only, MIT) | Equivalente aberto do "Pitch 'n Time" do Serato |
| Análise (cortes, BPM, tom) | Código nosso com `juce::dsp::FFT` | É a parte mais legal de aprender |

O Serato usa tecnologia proprietária (algoritmo de tempo e modelo de stems
próprios). Não dá para usar o código deles; cada peça acima é o equivalente aberto.

---

## 2. Como fica dentro do FL Studio

- **Plugin de instrumento (gerador):** entra no Channel Rack como um sampler.
- **Piano roll toca os pads:** pads 1–16 respondem às notas MIDI 36–51
  (C3 a D#4 na notação do FL, mesmo padrão de bateria das MPCs). Clicar nos
  pads e o teclado do computador também funcionam.
- **Segue o tempo do FL:** o loop builder lê BPM, posição e play/stop do host
  (`AudioPlayHead::getPosition()`).
- **Automação:** Vibe X/Y, pitch, speed, volume de cada camada etc. viram
  parâmetros do plugin, automatizáveis no FL.
- **Salva junto com o projeto .flp:** estado do plugin vai em
  `getStateInformation`. O áudio fica em cache em disco
  (`%APPDATA%\Sorato\cache`), e o projeto guarda o caminho e um hash — não
  embute centenas de MB no .flp.
- **Saídas separadas (fase 8):** saída principal + uma saída estéreo por camada,
  para mandar Drums, Bass, Vocals… para inserts diferentes do mixer do FL.
- **Arrastar para o FL (fase 7):** arrastar um corte, stem ou loop de dentro do
  plugin para a Playlist ou o Channel Rack. O plugin grava um WAV/MIDI temporário
  e inicia o drag nativo (`performExternalDragDropOfFiles`).

Instalação: copiar `Sorato.vst3` para `C:\Program Files\Common Files\VST3`,
abrir o Plugin Manager do FL e escanear.

---

## 3. Arquitetura

```
┌──────────────────── Plugin Sorato (dentro do FL) ─────────────────────┐
│                                                                       │
│  Thread de áudio (processBlock) — tempo real, nada de travar          │
│    MIDI do FL ─► VoicePool (pads) ─┐                                  │
│    Players de camada (stems) ──────┼─► Vibe ─► Master ─► saídas      │
│    Sequencer (loop builder) ───────┘                                  │
│          ▲  filas sem lock (triggers, parâmetros)                     │
│          │  troca atômica de buffers prontos                          │
│  Thread de mensagens (UI)                                             │
│    PluginEditor ─► WebBrowserComponent (React)                        │
│        ponte: native functions (JS → C++) e events (C++ → JS)         │
│          │                                                            │
│  Threads de fundo (juce::ThreadPool)                                  │
│    Analysis job: decode, picos, cortes, BPM, tom                      │
│    Stems job:    ONNX Runtime + DirectML (HTDemucs)                   │
│    Export job:   WAV, MIDI, ZIP                                       │
└───────────────────────────────────────────────────────────────────────┘
```

### Regras da thread de áudio
O `processBlock` roda centenas de vezes por segundo e não pode atrasar. Nele:
- **Proibido:** `new`/`delete`, `std::vector::push_back` que realoque, mutex,
  arquivo, log, chamar a UI.
- **Permitido:** ler `std::atomic`, ler filas sem lock (`juce::AbstractFifo`),
  usar buffers pré-alocados.
- **Buffers novos** (ex.: stem acabou de ficar pronto) chegam por troca de
  ponteiro atômica; o buffer antigo é liberado numa thread de fundo, nunca na de áudio.

### Ponte UI ↔ C++
- **JS → C++:** `withNativeFunction("triggerPad", …)`, `"loadFile"`,
  `"setChopMode"` etc. O C++ valida e põe na fila certa.
- **C++ → JS:** `emitEventIfBrowserIsVisible("analysisProgress", …)`,
  `"peaks"`, `"stemReady"`, `"playhead"` (~30 vezes por segundo, não mais).
- **Parâmetros automatizáveis:** relays do JUCE 8 (`WebSliderRelay` etc.) ligam
  os controles React ao `AudioProcessorValueTreeState`, então mexer no React ou
  na automação do FL dá no mesmo.
- A UI recebe só **picos da onda** (mín/máx por pixel), nunca o áudio inteiro.
- **Desenvolvimento:** a WebView aponta para o Vite (`localhost:5173`) com hot
  reload. **Release:** os arquivos do React vão embutidos no binário
  (`juce_add_binary_data` + resource provider).

---

## 4. Como cada função funciona

### 4.1 Carregar o áudio
Arrastar um arquivo para o plugin (ou botão "Browse"). Na thread de fundo:
`AudioFormatManager` lê WAV/MP3/FLAC/AIFF → reamostra para o sample rate do FL
(`prepareToPlay`) → calcula picos → manda para a UI → começa análise e stems.

### 4.2 Cortes automáticos
1. STFT com `juce::dsp::FFT` (janela Hann 1024, hop 512).
2. **Spectral flux:** soma das subidas de energia por banda entre frames.
3. Limiar adaptativo (mediana móvel × sensibilidade) e pico local.
4. Os N ataques mais fortes, com distância mínima entre eles.
5. Ajuste para o cruzamento por zero mais próximo (evita estalo).
6. Modos: **Auto**, **On beat** (grade pelo BPM), **Free** (arrastar na UI).
Pode rodar sobre a mixagem ou sobre um stem ("Chop this" em Drums).

### 4.3 BPM e tom
- **BPM:** autocorrelação da curva de onsets entre 60 e 180 BPM. Botão
  "usar tempo do FL" para ignorar a detecção.
- **Tom:** cromagrama (12 notas) comparado com os perfis de Krumhansl.

### 4.4 Separar instrumentos
- **htdemucs** (4 stems: drums, bass, vocals, other) e **htdemucs_6s**
  (+ guitar e piano, as 6 camadas do frame 11; piano é o mais fraco).
- Modelo convertido para ONNX; ONNX Runtime com **DirectML** (GPU) e fallback CPU.
- Processa em **segmentos com sobreposição** e emenda com crossfade; cada stem
  pronto vira um WAV no cache e um evento `stemReady` para a UI.
- **Cuidado com a DLL:** o FL procura DLLs na pasta do FL, não na do plugin.
  Carregar `onnxruntime.dll` e `DirectML.dll` explicitamente da pasta do bundle
  (`Sorato.vst3\Contents\x86_64-win\`) com `LoadLibraryEx` + delay-load,
  para não conflitar com outros plugins.
- **Plano B:** `demucs.cpp` (implementação C++ pura do Demucs, só CPU, sem ONNX).
- Kick/Snare/Hats dentro de Drums precisa de um modelo de bateria separado — depois.

### 4.5 Pads (vozes)
- Pool fixo de 32 vozes pré-alocadas. Cada voz: ponteiro para o buffer, início,
  fim, posição, envelope, ganho.
- **Hit:** toca o corte inteiro. **Hold:** para no note-off com rampa curta.
  **Loop:** volta entre início e fim. **Choke groups** (ex.: hat aberto x fechado).
- Velocity do MIDI → volume. Notas chegam com offset de amostra exato no bloco.

### 4.6 Pitch e Speed
- **v1:** reprodução com interpolação (muda tempo e pitch juntos, estilo MPC).
- **v2:** Signalsmith Stretch para mudar um sem o outro. Pré-renderizar o corte
  esticado numa thread de fundo ao mudar o valor; a thread de áudio só troca o buffer.

### 4.7 Vibe (pad XY + presets)
- X → `juce::dsp::StateVariableTPTFilter` (corte em escala log).
- Y → mistura de reverb (`juce::dsp::Reverb`; depois `Convolution`).
- **Tape:** waveshaper `tanh` + passa-baixa + wow (LFO lento no pitch).
  **Crush:** redução de bits e de taxa. **Space:** reverb alto. **Clean:** nada.
- Mudanças de parâmetro com `SmoothedValue` para não dar clique.

### 4.8 Loop builder
- Sequenciador de 16/32/64 passos **dentro do processBlock**, sincronizado
  com a posição do FL (`ppqPosition`): toca junto, em tempo, quando o FL dá play.
- Swing: atrasa os passos pares. Humanize: pequena variação de tempo e velocity.
- **Flip it / Variações:** começar por regras (ritmos euclidianos, bumbo no 1,
  densidade pelo slider Simple↔Busy).
- **Arrastar o padrão como MIDI** para o piano roll do FL (`juce::MidiFile`).

### 4.9 Gravar take
Grava eventos `{pad, tempo em ppq, velocity}`, não áudio. Quantiza e exporta
como MIDI.

### 4.10 Export
WAV com `WavAudioFormat` (16/24 bits), MIDI com `MidiFile`, pacote com
`ZipFile::Builder`. Loop renderizado offline, mais rápido que tempo real.

### 4.11 Ask Sorato (opcional, por último)
`juce::URL` chama a Claude API (ou um backend próprio). Envia o pedido + o estado
do projeto em JSON + uma lista de ferramentas (`setLayerMute`, `applyPreset`,
`setPattern`, `setSwing`…). As chamadas de ferramenta viram ações com Undo
(`juce::UndoManager`). Para uso pessoal, a chave fica num arquivo de config
local fora do repositório. Só texto vai para a API, nunca o áudio.

---

## 5. Estado do projeto

Tudo num `juce::ValueTree` (salva/carrega em XML no .flp, tem undo de graça):

```
Project  name, bpm, key, sourcePath, sourceHash, chopMode
├─ Layers   Layer{ id, name, color, status, volume, muted, solo }
├─ Chops    Chop{ id, start, end, sourceLayerId }
├─ Pads     Pad{ index, note, chopId, name, mode, pitch, speed, chokeGroup }
├─ Pattern  steps, swing, humanize, Row{ padIndex, bits }
└─ Vibe     x, y, preset
```

Os parâmetros que o FL automatiza ficam no `AudioProcessorValueTreeState`.
Os `AudioBuffer` ficam fora da árvore, num cache em memória indexado por id.

---

## 6. Estrutura de pastas

```
CMakeLists.txt            # JUCE via FetchContent, alvos VST3 + Standalone
source/
  PluginProcessor.*       # processBlock, estado, parâmetros
  PluginEditor.*          # WebBrowserComponent + ponte
  audio/                  # VoicePool, LayerPlayer, Sequencer, Vibe
  analysis/               # Stft, Onsets, Tempo, Key, Peaks
  stems/                  # StemSeparator (ONNX), Chunking, DllLoader
  export/                 # Wav, Midi, Zip, DragOut
  bridge/                 # funções nativas e eventos JS
  state/                  # ValueTree, ids, undo
ui/                       # Vite + React + TS (telas do Figma)
models/                   # .onnx (fora do git, baixado por script)
third_party/              # signalsmith-stretch, onnxruntime
docs/
```

---

## 7. Fases

Cada fase termina com algo que roda no FL Studio.

| Fase | Entrega | Aprendizado principal |
|---|---|---|
| 0 | Plugin vazio abre no FL e no Standalone, mostrando uma página React | CMake, JUCE, WebView2, ponte |
| 1 | Arrastar áudio, ver a onda, preview | Leitura de áudio, threads, picos |
| 2 | Cortes automáticos + 16 pads tocados pelo piano roll do FL | FFT, onsets, MIDI, voz em tempo real |
| 3 | Hit/Hold/Loop, pitch/speed, BPM e tom, automação, salvar no .flp | Parâmetros, ValueTree, autocorrelação |
| 4 | Separação em 4 stems + camadas com mute/solo | ONNX Runtime, DirectML, DLLs |
| 5 | Vibe: pad XY e presets | Filtros, reverb, saturação, smoothing |
| 6 | Loop builder sincronizado com o FL + Flip it por regras | PlayHead, ppq, sequenciamento |
| 7 | Export e arrastar corte/stem/MIDI para o FL | Formatos, drag-and-drop nativo |
| 8 | 6 stems, saídas separadas para o mixer, choke groups | Buses multi-out |
| 9 | Ask Sorato com Claude | HTTP, tool use, undo |

As fases 1–3 já dão um sampler completo sem IA. Antes da fase 4, fazer um
**protótipo isolado** (programa de linha de comando) que separa um WAV com ONNX
Runtime, para medir tempo e memória.

---

## 8. Ambiente

Falta instalar nesta máquina:
- **Visual Studio 2022 Community** com a carga "Desenvolvimento para desktop com C++" (traz MSVC e CMake).
- **CMake** e **Ninja** (opcionais se usar o CMake do Visual Studio).
- Já instalados: Git e Node.js (para a UI).

Para testar: Standalone (mais rápido), **AudioPluginHost** do JUCE (mostra erros
melhor) e por fim o **FL Studio**.

---

## 9. Riscos

- **Tempo real:** um erro na thread de áudio vira estalo ou crash do FL inteiro.
  Testar com o buffer do FL baixo (ex.: 128 amostras).
- **WebView2 por instância:** cada Sorato aberto no FL cria uma WebView (memória).
  Para um sampler costuma haver poucas instâncias, mas medir.
- **DLLs do ONNX Runtime** dentro de um host que já carrega outros plugins (ver 4.4).
- **Conversão do Demucs para ONNX** pode dar trabalho; plano B é o `demucs.cpp`.
- **Licenças:** JUCE é gratuito para uso pessoal/AGPL (conferir os termos atuais);
  Rubber Band é GPL (por isso Signalsmith); pesos do Demucs têm licença própria.
- **Direitos do áudio:** amostrar músicas de terceiros é ok para estudo, não para publicar.
