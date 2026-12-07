# Casa de Copas Stutter

Free, open-source tempo-synced stutter / beat repeater by **Casa de Copas**.
AU + VST3 for Mac (Apple Silicon & Intel), VST3 for Windows.

Plugin de stutter gratuito y de código abierto. Sincronizado al tempo de tu DAW, hecho primero para Logic Pro.

---

## Qué hace

| Sección | Controles |
|---|---|
| **Stutter** | Velocidad de repetición de **1/128** (lo más rápido) a **4 compases**. Straight / Triplet / Dotted. |
| **Refresh** | Cada cuánto agarra audio nuevo (1/128 … 4 compases). |
| **Freeze** | Congela el pedazo actual y lo repite sin parar. |
| **Reverse** | Las repeticiones suenan al revés. |
| **Random + Chaos** | En cada Refresh cambia la velocidad, la reversa y mete huecos al azar. Es "azar con memoria": el mismo compás siempre suena igual, así que lo que exportas suena idéntico a lo que oíste. |
| **Smooth + Shape** | Forma de cada repetición: **Hard**, **Soft**, **Swell** (entra suave), **Decay** (tipo pluck). Smooth le quita el ataque. |
| **Pattern** | Editor para dibujar el ritmo, estilo ShaperBox. Puntos, líneas, curvas, modo lápiz por grid, formas listas. Largo de 1/2 a 4 compases. Puede controlar Mix (cuándo suena el stutter), velocidad, smooth, los FX, volumen o paneo. |
| **LFO 1 y 2** | Sincronizados al tempo (1/32 … 8 compases). Formas Sine, Triangle, Saw, Square, S&H, Smooth Random. Se mandan a: velocidad del stutter, smooth, mix, perilla o mix de cualquier FX (filtro, brillo, exciter…), volumen o paneo. |
| **FX 1-3** | Tres ranuras y cada una puede ser: Gate, Sidechain, Fade, Lo Pass, Hi Pass, Phone, Exciter o Bright (tilt EQ). |
| **Global** | In, Mix, Out y medidores. |
| **Presets** | 30 de fábrica. Guarda los tuyos con **SAVE**. En Mac se guardan en `~/Library/Audio/Presets/Casa de Copas/Stutter`. |

### Editor de patrón
- **Clic** en un espacio vacío: agrega un punto (se pega al grid).
- **Arrastra** un punto para moverlo. Con **Alt/Option** no se pega al grid.
- **Doble clic** en un punto: lo borra.
- **Arrastra el rombito** que está entre dos puntos: dobla la línea en curva. Doble clic: la vuelve recta.
- **DRAW**, o **Shift** + arrastrar: pinta escalones en el grid.
- **Clic derecho** o **SHAPES**: formas listas (gates, trance gate, 3-3-2, rampas, pump, random, invertir).

---

## Compilar

### Mac (lo más fácil)
Doble clic en **`build-mac.command`**. Si falta algo, el script te dice qué instalar (Command Line Tools de Apple y CMake).
Compila e instala el AU y el VST3 en `~/Library/Audio/Plug-Ins`, y luego valida el AU con `auval`.

### Automático con GitHub (Mac + Windows)
Sube esta carpeta a un repositorio de GitHub. El workflow `.github/workflows/build.yml` compila solo:
- `CasaDeCopasStutter-Mac.zip`: AU + VST3 Universal.
- `CasaDeCopasStutter-Windows.zip`: VST3.

Los descargas en la pestaña **Actions**. Si creas un tag `v1.0.0`, se publica un Release con los dos zips.

### Manual
```bash
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build --config Release
```
Necesitas CMake ≥ 3.22 y un compilador C++17. JUCE 8.0.10 se descarga solo.

---

## Licencia
**AGPLv3** (ver `LICENSE`). Está hecho con [JUCE](https://juce.com) bajo su licencia AGPLv3.
Cualquiera puede usarlo, estudiarlo, modificarlo y compartirlo, siempre que el código siga abierto.

Los nombres "Casa de Copas" y "Casa de Copas Stutter" son de Casa de Copas.
