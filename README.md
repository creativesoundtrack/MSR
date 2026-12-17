# Minimal Simple Reverb

**Creative Audio Tools** - versione **1.0.2** - gratuito.

Riverbero stereo minimale con soli quattro controlli:

| Knob | Cosa fa |
|---|---|
| **Room** | Dimensione dell'ambiente: da una stanza piccola (~0,3 s) a una grande sala (~7,5 s) |
| **Stereo** | Apertura stereo della coda (0 % = mono, 80 % = naturale, 100 % = leggermente piu' ampia) |
| **Damping** | Quanto velocemente si spengono gli alti (0 % = brillante, 100 % = scuro) |
| **Wet** | Bilanciamento dry/wet (0 % = solo segnale originale, 100 % = solo riverbero) |

Formati: VST3 (Windows, macOS, Linux) e AU (macOS). Solo stereo. Nessuna licenza, nessuna attivazione, nessuna rete.
Doppio clic su un knob = valore predefinito (Room 50 %, Stereo 80 %, Damping 40 %, Wet 25 %).

Il motore e' lo stesso di Scoring Stage Reverb 2 (FDN modulato con diffusione e prime riflessioni); grafica, colori, font e logo ne riprendono lo stile.

## Build
Requisiti: CMake >= 3.22, compilatore C++17, JUCE 8.0.8 in `third_party/JUCE`.

    git clone --depth 1 --branch 8.0.8 https://github.com/juce-framework/JUCE.git third_party/JUCE
    cmake -S . -B build -DCMAKE_BUILD_TYPE=Release
    cmake --build build --target MinimalSimpleReverb_VST3
    cmake --build build --target msr_dsp_tests && ctest --test-dir build --output-on-failure

Linux: servono i pacchetti dev di ALSA, X11 (Xrandr, Xinerama, Xcursor, Xext, Xcomposite), freetype, fontconfig, GL.
Output: `build/MinimalSimpleReverb_artefacts/Release/VST3/Minimal Simple Reverb.vst3`.
CI: `.circleci/config.yml` (macOS + Windows, come per Scoring Stage Reverb 2) e `.github/workflows/build.yml`.
Non compilare mai con `-ffast-math`.

JUCE 8 e' AGPLv3 oppure licenza commerciale JUCE: per distribuire binari closed-source serve la licenza commerciale JUCE.

## Numerazione versioni
Ogni modifica aumenta l'ultimo numero: 1.0.1 -> 1.0.2 -> ... -> 1.0.9 -> 1.1.0 -> 1.1.1 ...
La versione e' in un solo posto: `project(MinimalSimpleReverb VERSION x.y.z ...)` in `CMakeLists.txt`.

(c) 2026 Creative Audio Tools - https://creativeaudiotools.com
