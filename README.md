# Tokk

Constructor de kicks para hardstyle (VST3). Monta kicks nuevos combinando piezas de tus propios samples, o con su sintetizador si no tienes ninguno.

## Conseguir el plugin para Windows

1. Sube esta carpeta a un repositorio de GitHub, incluida la carpeta `.github`.
2. Abre la pestaña **Actions** y espera a que "Build Tokk" termine en verde.
3. Entra en esa ejecución y descarga **Tokk-VST3-Windows** (abajo, en *Artifacts*).
4. Descomprime y copia la carpeta `Tokk.vst3` entera en `C:\Program Files\Common Files\VST3`.
5. En FL Studio: *Options > Manage plugins > Find installed plugins*. Busca "Tokk".

## Uso

- **Generate** crea un kick nuevo. Elige el estilo al lado, y si usa tus samples o solo el sintetizador.
- Un kick son cinco capas: Punch, Tok, Click, Tail y Texture. En cada una: luz para encender, dado para cambiar solo esa, candado para conservarla al generar y flechas para pasar al sample siguiente.
- La lista de la izquierda muestra los samples de tu carpeta para la capa elegida. Un clic la carga y la toca.
- Arrastra un kick terminado a la onda y se separa en punch y cola. Arrastra un sample a una capa y va a esa capa.
- Las flechas junto al nombre vuelven a los kicks anteriores.
- Arrastra la onda a la playlist, al channel rack o a una carpeta para soltar el kick en WAV. Se guarda en `Documentos\Tokk\Kicks`.
- La cola se afina a la nota que toques. La velocidad 100 (la normal de FL) suena a volumen completo.
- Los samples en uso se guardan dentro del proyecto. Tus carpetas solo se leen.

## Compilar en local

    cmake -B build -DCMAKE_BUILD_TYPE=Release
    cmake --build build --config Release --target Tokk_VST3

`-DTOKK_TESTS=ON` añade el programa de pruebas (`Tests/Test.cpp`).

## Licencias

JUCE 9 se usa bajo AGPLv3 o bajo la licencia comercial de JUCE. Antes de vender o distribuir el plugin, elige una y revisa sus condiciones en juce.com. La fuente Barlow usa la licencia OFL (`Assets/Barlow-OFL.txt`).
