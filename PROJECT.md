# CleverVoicing — Project Tracker

## Scopo
VST3 che replica la logica di **CosmicHarmonizer** (Max for Live) in C++/JUCE.
Dato un segnale mono in ingresso (voce, sassofono, ecc.), rileva l'altezza e genera 4 voci di armonia in uscita stereo, basandosi su una tabella di voicing editabile.

**Problemi risolti rispetto a M4L:**
- La tabella voicing è editabile direttamente nell'UI (niente `coll` in Max)
- Import/Export CSV per i voicing
- Preset management nativo del DAW (Ableton salva/carica lo stato automaticamente)

---

## Stack

| Tool | Versione | Note |
|------|----------|------|
| Visual Studio Build Tools | 2022 | MSVC 17.x |
| CMake | 3.24+ | `C:\Program Files\CMake\bin\cmake` |
| JUCE | 8.x (latest) | `C:\JUCE` |
| C++ Standard | C++17 | |
| Output | VST3 + Standalone | VST3 per Ableton, Standalone per test rapido |

---

## Build

```bash
# Prima volta
cd "c:\Users\cazza\OneDrive\Creative Cloud Files\Desktop\Giacomo\VS Code\vst3\Clever_Harm"
mkdir build && cd build
cmake .. -G "Visual Studio 17 2022" -A x64 -DJUCE_PATH="C:/JUCE"

# Build (ogni volta)
cmake --build build --config Release

# Install VST3
cp -r build/CleverVoicing_artefacts/Release/VST3/CleverVoicing.vst3 \
      "C:/Program Files/Common Files/VST3/"
```

Poi in Ableton: **Preferenze → Plugin → Ricerca plugin**.

---

## Struttura file

```
Clever_Harm/
├── CMakeLists.txt
├── PROJECT.md                    ← questo file
└── Source/
    ├── PluginProcessor.h/.cpp    # AudioProcessor, processBlock, APVTS
    ├── PluginEditor.h/.cpp       # GUI principale
    ├── PitchDetector.h/.cpp      # Algoritmo YIN
    ├── PhaseVocoder.h/.cpp       # STFT pitch shifter (4 istanze)
    ├── VoicingMatrix.h/.cpp      # Lookup table dinamica + CSV I/O
    ├── GlideProcessor.h/.cpp     # Portamento per voce
    └── VoicingTableEditor.h/.cpp # Griglia editabile 4×12
```

---

## Architettura DSP

```
Input mono
    ↓
PitchDetector (YIN)  →  midi_pitch (float)
    ↓
index = (pitch%12 − root + 12) % 12
    ↓
VoicingMatrix.lookup(voicingType, index)  →  offsets[4] (semitoni)
    ↓ (4 voci in parallelo)
GlideProcessor[i].process(offset)         →  smoothed_offset
    ↓
PhaseVocoder[i].setShift(smoothed_offset)
PhaseVocoder[i].processBlock(input)       →  voice_buffer
    ↓
Per-voice vol + constant-power pan        →  mixL / mixR
    ↓
output_L = gainLin × (dryIn + harmonyMix × mixL)
output_R = gainLin × (dryIn + harmonyMix × mixR)
```

### PhaseVocoder
- FFT size: 2048, hop: 512 (4× overlap), finestra Hann
- `outputReadPos` inizializzato a `FFT_SIZE` per evitare che il lettore preceda lo scrittore
- Latenza dichiarata all'host: `FFT_SIZE` samples

### PitchDetector (YIN)
5 livelli di stabilità:

| Livello | Buffer | Soglia | Latenza @44.1kHz |
|---------|--------|--------|------------------|
| Hyper | 512 | 0.15 | ~12ms |
| Fast | 1024 | 0.12 | ~23ms |
| **Balanced** | 2048 | 0.10 | ~46ms |
| Moderate | 4096 | 0.08 | ~93ms |
| Stable | 8192 | 0.06 | ~186ms |

---

## Parametri (APVTS)

| ID | Tipo | Range | Default | Nota |
|----|------|-------|---------|------|
| `root` | Int | 0–11 (C…B) | 0 | Tonalità di riferimento |
| `voicingType` | Int | 0–15 | 0 | Tipo accordo (indice nella VoicingMatrix) |
| `stability` | Int | 0–4 | 2 | Stabilità pitch detection |
| `glideTime` | Float | 0–2000ms | 0 | Portamento |
| `glideMode` | Bool | — | true | true=smooth, false=stepped |
| `harmonyMix` | Float | 0–1 | 0.8 | Volume delle armonie (dry sempre a unity) |
| `gain` | Float | -24–+6 dB | 0 | Gain output totale |
| `voice{0-3}Vol` | Float | 0–1 | 1.0 | Volume per voce |
| `voice{0-3}Pan` | Float | -1–+1 | 0.0 | Panoramica per voce |

---

## VoicingMatrix

- Struttura dinamica: `std::vector<ChordType>` (max 16 tipi)
- Ogni tipo: 12 intervalli × 4 voci (offset in semitoni)
- Colonne (intervalli): R, b9, 2/9, #9/b3, 3, 4, #4/b5, 5, #5/b13, 6, b7, maj7
- Default: 4 tipi (maj7, -7, 7, Barry Harris)
- Aggiunta tipi custom via pulsante "+" nella GUI
- Import/Export CSV
- Serializzata in `getStateInformation`/`setStateInformation` → inclusa nei preset Ableton

---

## GUI (960 × 560)

```
┌──────────────────────────┬──────────────────────────────────────────────────┐
│ CleverVoicing            │ [Tipo ▼] [+] [Import CSV] [Export CSV]           │
│                          ├──────────────────────────────────────────────────┤
│ ROOT                     │                                                  │
│ [C][C#][D][D#][E][F]     │         VoicingTableEditor                      │
│ [F#][G][Ab][A][Bb][B]    │   cols: R  b9  2/9  #9/b3  3  4  #4/b5  5  … │
│                          │   rows: V1 V2 V3 V4 (editabile con clic)        │
│ STABILITY  [─────────]   │                                                  │
│ GLIDE TIME [───] [Smth]  ├──────────────────────────────────────────────────┤
│ HARMONY MIX[─────────]   │ V1          V2          V3          V4           │
│ OUTPUT GAIN[─────────]   │ (○)Vol (─)Pan  (○)Vol …                         │
└──────────────────────────┴──────────────────────────────────────────────────┘
```

---

## Stato implementazione

| Modulo | Stato | Note |
|--------|-------|------|
| PitchDetector (YIN) | ✅ | 5 livelli stabilità |
| PhaseVocoder (STFT) | ✅ | Bug outputReadPos fixato |
| GlideProcessor | ✅ | Smooth + stepped mode |
| VoicingMatrix | ✅ | Dinamica, CSV I/O, ValueTree |
| PluginProcessor | ✅ | Stereo mix, per-voice vol/pan |
| VoicingTableEditor | ✅ | INTERVAL_NAMES, single-click edit |
| PluginEditor | ✅ | Voice strip, dynamic types, modern UI |
| Build + Install | ✅ | VST3 in `C:\Program Files\Common Files\VST3\` |

---

## Bug fix history

| Bug | Causa | Fix |
|-----|-------|-----|
| Nessuna armonizzazione | `outputReadPos=0` nel PhaseVocoder → lettore davanti allo scrittore | `outputReadPos = FFT_SIZE` in `reset()` |
| Audio channel aliasing | `monoIn` puntava a `buffer.ch0`, poi scritto da `getWritePointer(0)` | Copia dry in `voiceTmp` prima di scrivere output |
| Colonne tabella sbagliate | Usava `NOTE_NAMES` (non esistente) invece di `INTERVAL_NAMES` | Rinominato nella VoicingMatrix |
| Crash setDisplayedType | Clamp usava `NUM_TYPES` (costante rimossa) | Sostituito con `matrix.getNumTypes() - 1` |
| `dryWet` param non trovato | Parametro rinominato in `harmonyMix` | Aggiornato in PluginEditor |

---

## Prossimi passi possibili

- [ ] Preset browser in-plugin (nomi personalizzati, salvataggio manuale)
- [ ] Rename chord type (click sul nome nel combo → edit inline)
- [ ] Delete chord type (tasto "−" accanto al "+" )
- [ ] Colori per voce nella strip (V1=rosso, V2=cyan, ecc.)
- [ ] Test con segnale reale (voce/sax in Ableton)
- [ ] Ottimizzazione SIMD se FFT è un bottleneck
