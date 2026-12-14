# FTLVita: FTL-PSP en PS Vita

Este repositorio lleva **[FTL-PSP](https://github.com/Monk1mmmmm/ftl-psp) a la PS Vita**. Todo el juego (motor,
reglas, interfaz, conversor de datos) es obra de **[Monk1mmmmm](https://github.com/Monk1mmmmm)**, que hizo una
reimplementación limpia y excelente de FTL para la PSP; su historial de commits está íntegro aquí y su licencia MIT
se mantiene en [LICENSE](LICENSE). Lo que añade este fork es la capa de plataforma de la Vita
(`src/platform/vita/`) y los ajustes necesarios para ella. Si te gusta, da una estrella al proyecto original.

**No incluye datos del juego.** Hace falta tu propia copia de FTL: Faster Than Light 1.6.x.

### Estado en la Vita (probado en una PCH-1101, firmware 3.65 con HENkaku)

- 60 fps estables, menú en ~7 s, unos 6 MB de memoria en una partida.
- Imagen, mandos, música y efectos, y guardado de partidas funcionan.
- Dos vistas, a elegir en **Options → Display** (se aplica al reiniciar):
  - **Vita (HD)**: el arte de tu copia de Steam al doble de resolución que en la PSP, nítido en los 960×544.
  - **PSP**: el arte de la versión de PSP (480×272) ampliado al doble.
- Menú **MODS** con **Select + Start** (en el título o jugando):
  - **Font**: la fuente original o cualquiera de las 15 incluidas (Izquierda/Derecha elige, X aplica). El juego
    conserva los anchos y alturas de la fuente original, así que ningún texto se mueve de sitio. Los caracteres que
    una fuente no tiene se dibujan con la original. Puedes añadir tus propias `.ttf` en `ux0:data/FTLPSP/fuentes/`.
  - **Touch**: activa o desactiva la pantalla táctil.
  - **Display**: la misma opción de vista de arriba.
- **Pantalla táctil** (se puede apagar en MODS):
  - En combate, tocar una sala, un tripulante, una puerta, una sala enemiga o el botón de salto equivale a poner el
    cursor encima y pulsar X: mover o elegir tripulación, abrir o cerrar puertas, apuntar y saltar.
  - Tocar un arma la activa (como R + botón). En los sistemas, tocar el icono sube un punto de energía y tocar sus
    barras lo baja.
  - Menús: tocar una opción del título, la pausa, Opciones, MODS o un evento la elige. En las opciones con
    < >, la mitad izquierda resta y la derecha suma. Tocar la línea de ayuda de abajo cierra.
  - Mapa: el primer toque en una baliza la selecciona y el segundo salta.
  - Tienda, pantalla de la nave, hangar y fin de partida: el primer toque selecciona la fila y el segundo la activa.

### Fuentes incluidas

Audiowide, Bitcount Double, Handjet, Jersey 10, Jersey 15, Micro 5, Orbitron, Pixelify Sans, Press Start 2P, Quantico,
Share Tech Mono, Silkscreen, Tiny5, VT323 y Workbench, todas con la licencia
[SIL Open Font License 1.1](https://openfontlicense.org). Gracias a sus autores. Los avisos de copyright están en
[`res/fuentes/LICENCIAS.md`](res/fuentes/LICENCIAS.md) y el texto de cada licencia en `res/fuentes/licencias/`
(también dentro del VPK). Se dibujan con [stb_truetype](https://github.com/nothings/stb) (dominio público).

### Guía de instalación

**Qué necesitas**

- Una PS Vita (u PS TV) con HENkaku/Ensō y VitaShell. Probado en una PCH-1101, firmware 3.65.
- `ur0:data/libshacccg.suprx` (el compilador de shaders que usan todos los juegos con vitaGL). Si no lo tienes,
  instálalo con el [ShaderCompiler / "PSVita shader compiler" habitual de la escena](https://vitasdk.org) antes de seguir.
- Tu propia copia de **FTL: Faster Than Light 1.6.x** (Steam, con Advanced Edition) en el PC, y unos 400 MB libres en `ux0:`.
- Python 3.10+ con Pillow en el PC (para el conversor).

**Pasos**

1. **Convierte los datos** en el PC, desde la carpeta de este repositorio:
   ```
   python tools/convert.py --ftl-dat "<ruta a ftl.dat>" --out FTLPSP.PAK --audio-rate 44100 --hd
   ```
   Tarda unos minutos y genera `FTLPSP.PAK` (unos 360 MB). `--hd` añade las copias en alta resolución para la vista
   **Vita (HD)**; sin él solo funciona la vista PSP (la [página del conversor](https://monk1mmmmm.github.io/ftl-psp/)
   tampoco las genera).
2. **Copia los datos** a la Vita (por USB con VitaShell o por FTP) en la carpeta `ux0:data/FTLPSP/`:
   - `FTLPSP.PAK`
   - el ejecutable del juego del que salió el PAK (`FTLGame.exe` en Windows), con ese mismo nombre. El juego comprueba
     al arrancar que es el mismo y no arranca sin él.
3. **Instala `FTLVita.vpk`** con VitaShell (selecciónalo y pulsa X → *Install*). Lo descargas de las releases del
   repositorio o lo compilas (siguiente sección).
4. Abre **FTL Vita** desde la pantalla de inicio. La primera carga tarda unos 7 s.

**Después**

- **Select + Start** abre el menú MODS (fuente, táctil y vista). **Options → Display** cambia entre Vita (HD) y PSP; se
  aplica al reiniciar.
- Al nombrar la nave o a un tripulante en el hangar se abre el teclado del sistema (solo caracteres ASCII).
- **Salir:** *Quit* en el título cierra la aplicación; el botón PS también.
- Las partidas están en `ux0:data/FTLPSP/SAVEDATA/` y el registro en `ux0:data/FTLPSP/log.txt` (envíalo si algo falla).
- Tus propias fuentes `.ttf` van en `ux0:data/FTLPSP/fuentes/` y aparecen en MODS → Font.

**Si algo falla**

| Síntoma | Causa probable |
|---|---|
| Se cierra al abrir sin mensaje | Falta `libshacccg.suprx` en `ur0:data/` |
| Pantalla de error sobre el ejecutable | `FTLGame.exe` falta en `ux0:data/FTLPSP/` o no es el que se usó para convertir |
| La vista Vita (HD) se ve como la de PSP | El PAK se convirtió sin `--hd` |
| Pausas de 1 s al cargar una partida | Normal por ahora (lectura del PAK en el hilo principal) |

### Compilar para la Vita

Con [VitaSDK](https://vitasdk.org) y vitaGL instalados:

```
cmake -S . -B build/vita -G Ninja -DCMAKE_TOOLCHAIN_FILE=$VITASDK/share/vita.toolchain.cmake -DCMAKE_BUILD_TYPE=Release
cmake --build build/vita     # → build/vita/FTLVita.vpk
```

Para pruebas, `ux0:data/FTLPSP/env.txt` admite las mismas variables `FTLPSP_*` que la versión de escritorio
(`FTLPSP_PRESS`, `FTLPSP_FRAMES`...). `FTLPSP_DEVSHIPS=1` reactiva el atajo de desarrollo Select + L/R para cambiar de
nave, desactivado en la Vita porque empieza una partida nueva y sobrescribe la guardada.

---

*A continuación, el README original de FTL-PSP.*

# FTL-PSP

A fan reimplementation of the *FTL: Faster Than Light* engine (1.6.x with Advanced Edition) for the
Sony PSP. It runs on real hardware with custom firmware.

**No game data is included.** You need your own copy of FTL. A converter turns its `ftl.dat` into the
PSP data pack (`FTLPSP.PAK`), and the game checks at start-up that you have the matching game executable.

| | |
|---|---|
| ![Title](docs/screenshots/title.png) | ![Hangar](docs/screenshots/hangar.png) |
| ![Combat](docs/screenshots/combat.png) | ![Store](docs/screenshots/store.png) |
| ![Ship upgrades](docs/screenshots/ship.png) | |

*Screenshots are from the desktop build at the PSP's native 480×272.*

## Requirements

- A PSP with custom firmware such as ARK. Developed on an E1000 (Street). The PSP-1000 (32 MB) uses smaller
  caches and fits in emulation (peak ~8 MB of ~18 MB heap) but is not yet tested on hardware.
- FTL: Faster Than Light 1.6.x (Steam/GOG/Humble), installed on a PC.
- A desktop browser (Chrome, Edge, Firefox) to run the converter, or Python 3.10 or newer for the offline one.

## Install in the browser (easiest)

Everything comes from one page; you don't need the releases.

1. Open the [converter page](https://monk1mmmmm.github.io/ftl-psp/) in a desktop browser.
2. Pick your `ftl.dat` and the game executable (`FTLGame.exe` on Windows, the `FTL` binary on Linux / macOS)
   from your FTL install, then press Convert. It takes a few minutes. Everything runs in the browser tab and
   nothing is uploaded ([web/README.md](web/README.md)).
3. Download `FTLPSP.zip` and unzip it to the root of the memory stick. It holds `PSP/GAME/FTLPSP/` with the
   game (the latest release's `EBOOT.PBP`, with the XMB icon, background and hover music added), `FTLPSP.PAK` and your
   game executable.
4. Start **FTL: Faster Than Light** from the XMB. The first start verifies the game files, which takes a few
   seconds.

The XMB icon is the Steam store banner and the background the FTL wiki's title art, both fetched by the page;
if they can't be fetched, both come from your game's title screen. The page shows a preview of both, and
under "Use your own pictures" you can pick others. The hover music is 20 s of the game's
title theme. To use another EBOOT than the latest release, pick it on the page.

## Install with the offline converter (Python)

1. Download `FTLPSP-vX.Y.Z-converter.zip` from the latest [release](../../releases/latest) and unzip it. It
   includes the game's `EBOOT.PBP`.
2. Run it:
   - **Windows:** double-click `convert.bat`. It uses the default Steam install. For another location,
     run `convert.bat "D:\Games\FTL\ftl.dat"`.
   - **Linux/macOS:** run `./convert.sh "/path/to/ftl.dat"`.

   On first run the converter installs Pillow and numpy into a local `.venv`. It takes about 15–30 s and
   writes `output/FTLPSP.PAK` (~160 MB), a copy of the game executable, and `output/EBOOT.PBP` (the game, with
   the XMB icon and background made from the title screen and 20 s of the title theme as the hover music; the
   release's own EBOOT has none, since they are game art). If the converter can't find the executable next to `ftl.dat` (for example on macOS, where it is
   `FTL.app/Contents/MacOS/FTL`), add `--game-exe /path/to/it`. `--xmb-icon IMAGE` / `--xmb-background IMAGE`
   use other pictures, and `--no-xmb-music` leaves the music out. The music encoder (atracdenc) is included for
   Windows and Linux; on macOS put an [atracdenc](https://github.com/dcherednik/atracdenc) build on PATH.
3. Copy everything in `output/` to the memory stick:

   ```
   ms0:/PSP/GAME/FTLPSP/EBOOT.PBP
   ms0:/PSP/GAME/FTLPSP/FTLPSP.PAK
   ms0:/PSP/GAME/FTLPSP/FTLGame.exe   (or FTL on Linux / macOS: same install the PAK was made from, same file name)
   ```
4. Start **FTL: Faster Than Light** from the XMB.

Controls are listed in [docs/controls.md](docs/controls.md).

The game runs the PSP at its top speed, 333 MHz (if your firmware or a plugin has not already set it
higher). That costs some battery life. To keep the firmware's clock instead, create a text file `env.txt` next
to the EBOOT with the line `clock=keep`, or `clock=222` (also 266, 300, 333) for a fixed speed. See
[docs/performance.md](docs/performance.md). (Not yet tested on real hardware.)

## Releases

Every push to `main` that passes the tests is published automatically by
[.github/workflows/release.yml](.github/workflows/release.yml) as release `v<VERSION>.<n>`. The tag number
goes up by one each time. Edit [VERSION](VERSION) to start a new series, for example `0.2` gives `v0.2.0`.
Release notes list the commits since the previous tag. The browser converter is deployed to GitHub Pages
by [.github/workflows/pages.yml](.github/workflows/pages.yml) when `tools/` or `web/` change.

## Building from source

See [CLAUDE.md](CLAUDE.md#build) for the full build, test and asset commands. Short version:

```sh
# desktop (SDL2), with tests
cmake -S . -B build/desktop -G Ninja && cmake --build build/desktop && ctest --test-dir build/desktop
# PSP (pspdev toolchain)
cmake -S . -B build/psp -G Ninja -DCMAKE_TOOLCHAIN_FILE=$PSPDEV/psp/share/pspdev.cmake && cmake --build build/psp
```

## Legal

This is a non-commercial fan project. It is not affiliated with or endorsed by Subset Games. FTL: Faster
Than Light and its art, music and text belong to Subset Games, and none of them are in this repository or
its releases. The engine is a clean-room reimplementation based on the game's data files, public
community documentation and observed behaviour; see [docs/CREDITS.md](docs/CREDITS.md).

## License

The source code in this repository is released under the [MIT License](LICENSE).

This license covers only the code written for this project. It does not cover
*FTL: Faster Than Light* or any of its assets (images, audio, text, data files),
which belong to their respective owners and are never part of this repository.
Third-party code keeps its own license (e.g. `stb_vorbis` is public domain).
