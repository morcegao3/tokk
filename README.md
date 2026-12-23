# Tokk

Sampler de kicks para hardstyle (VST3). Cargas un kick terminado, el punch queda intacto y la cola se afina a cada nota.

## Conseguir el plugin para Windows

1. Sube esta carpeta a un repositorio de GitHub, incluida la carpeta `.github`.
2. Abre la pestaña **Actions** y espera a que "Build Tokk" termine en verde.
3. Entra en esa ejecución y descarga **Tokk-VST3-Windows** (abajo, en *Artifacts*).
4. Descomprime y copia la carpeta `Tokk.vst3` entera en `C:\Program Files\Common Files\VST3`.
5. En FL Studio: *Options > Manage plugins > Find installed plugins*. Busca "Tokk".

## Uso

- Arrastra un kick a la ventana (WAV, AIFF, FLAC, OGG o MP3) y toca notas en el piano roll.
- Mueve las marcas **Tail** y **End** sobre la onda. Un clic en la onda reproduce el kick.
- Clic derecho en un knob para escribir un valor; doble clic para resetearlo.
- Las distorsiones solo suenan si subes **Dist mix**.
- El kick se guarda dentro del proyecto.
- Una nota nueva corta la anterior. La velocidad 100 (la normal de FL) suena a volumen completo.

## Compilar en local

    cmake -B build -DCMAKE_BUILD_TYPE=Release
    cmake --build build --config Release --target Tokk_VST3

`-DTOKK_TESTS=ON` añade el programa de pruebas (`Tests/Test.cpp`).

## Licencias

JUCE 9 se usa bajo AGPLv3 o bajo la licencia comercial de JUCE. Antes de vender o distribuir el plugin, elige una y revisa sus condiciones en juce.com. La fuente Barlow usa la licencia OFL (`Assets/Barlow-OFL.txt`).
