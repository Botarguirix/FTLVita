# FTLVita — FTL: Faster Than Light en PS Vita / on PS Vita

**ULTRA IA VIBECODED!**

[Español](#español) · [English](#english)

> **Todo el mérito del juego es de [Monk1mmmmm](https://github.com/Monk1mmmmm) y su proyecto
> [FTL-PSP](https://github.com/Monk1mmmmm/ftl-psp).** / **All the credit for the game goes to
> [Monk1mmmmm](https://github.com/Monk1mmmmm) and their project [FTL-PSP](https://github.com/Monk1mmmmm/ftl-psp).**

| | |
|---|---|
| ![Título / Title](docs/screenshots/title.png) | ![Hangar](docs/screenshots/hangar.png) |
| ![Combate / Combat](docs/screenshots/combat.png) | ![Tienda / Store](docs/screenshots/store.png) |

*Capturas de la versión de escritorio de FTL-PSP a 480×272 / Screenshots from FTL-PSP's desktop build at 480×272.*

---

## Español

### Qué es

FTLVita es un **fork de FTL-PSP** que lleva la reimplementación de *FTL: Faster Than Light* a la **PS Vita**. No es un
emulador ni una traducción del juego original: el motor, las reglas, la interfaz y el conversor de datos son una
reimplementación limpia hecha por **Monk1mmmmm** para la PSP (licencia MIT), y **ese es con diferencia el trabajo más
grande**. Aquí solo se añade la capa de plataforma de la Vita (`src/platform/vita/`) y unas mejoras. El historial de
commits de Monk1mmmmm se conserva íntegro y su licencia está en [LICENSE](LICENSE). Si te gusta el juego, **da una
estrella al [proyecto original](https://github.com/Monk1mmmmm/ftl-psp)**.

**No incluye datos del juego.** Hace falta tu propia copia de FTL 1.6.x; el conversor los saca de tu `ftl.dat`.

**Versión 0.9** · Title ID `FTLP00001` · Estado: jugable a 60 fps; convierte los datos en la propia Vita; falta una partida completa de prueba.

### 🤖 Proyecto 100 % «vibecoded»

El código de la Vita, las herramientas, las pruebas y esta documentación los escribió una IA; la persona que dirige
el proyecto decide, prueba en una Vita real y da feedback. Puede haber errores sin revisar a mano.

| Modelo de IA | Uso |
|---|---|
| **Claude Opus 5.5 y Sonnet 5.5** (Anthropic) | Diseño, código, depuración en la consola y documentación |

### Lo que añade esta versión de Vita

- Backend de Vita con vitaGL: 60 fps en una PCH-1101 (firmware 3.65, HENkaku), música, efectos y guardado.
- Dos vistas, a elegir en **Options → Display** (se aplica al reiniciar): **Vita (HD)**, con el arte de tu copia al
  doble de resolución, o **PSP**, con el arte de 480×272 ampliado al doble.
- Menú **MODS** (**Select + Start**, en el título o jugando):
  - **Font**: la fuente original o una de las 15 incluidas (Izquierda/Derecha elige, X aplica). Los textos no se mueven de
    sitio. Puedes añadir tus `.ttf` en `ux0:data/FTLPSP/fuentes/`.
  - **Touch**: activa o desactiva la pantalla táctil.
  - **Display**: la vista de arriba.
- **Pantalla táctil** (se puede apagar en MODS):
  - En combate, tocar una sala, un tripulante, una puerta, una sala enemiga o el botón de salto equivale a poner el
    cursor encima y pulsar X. Tocar un arma la activa; en los sistemas, el icono sube un punto de energía y las barras lo bajan.
  - Menús (título, pausa, opciones, MODS, eventos): tocar una opción la elige; en las de `< >`, la mitad izquierda resta y
    la derecha suma. Tocar la línea de ayuda de abajo cierra.
  - Mapa, tienda, nave, hangar y fin de partida: el primer toque selecciona y el segundo activa.
- Teclado del sistema para el nombre de la nave y de la tripulación (solo caracteres ASCII).
- Pausas al cambiar de escena entre un 35 y un 73 % más cortas (lecturas del PAK con una sola llamada).
- **Conversor dentro de la Vita**: la primera vez que abres la app crea `FTLPSP.PAK` a partir de tu `ftl.dat` y
  `FTLGame.exe`, sin PC (unos 14 minutos, barra de progreso) y borra `ftl.dat` al terminar.
- **Tutorial** en el menú principal: una partida de práctica con los pasos y textos del propio juego.
- **LiveArea** con icono, fondo y pantalla de arranque de FTL.
- **Reglas corregidas** frente a la wiki de FTL (`docs/mechanics/AUDIT.md`): la IA enemiga apunta cada proyectil por
  separado, las bombas pueden fallar, el enemigo usa el cloak en cuanto puede, reparar tarda 12,5 s por barra o brecha,
  nuevas tasas de oxígeno y tiempos de carga del FTL según motores y tripulante.

### Versiones

| Versión | Qué cambia |
|---|---|
| 0.9.3 | Resto de las reglas auditadas: el oxígeno se escapa poco a poco por esclusas y brechas y pasa entre salas, el salto carga aunque solo haya un peligro, explosión Zoltan, velocidad de la tripulación, sabotaje, daño cuerpo a cuerpo y huida enemiga. Aviso claro si la conversión se queda sin espacio. |
| 0.9.2 | La conversión en la Vita usa 3 hilos y baja de unos 21 a unos 14 minutos. Antes abortaba al ~95 % por fragmentación del heap; los buffers grandes van ahora a memoria del sistema. |
| 0.9.1 | Correcciones de reglas: objetivos de la IA, bombas, cloak enemigo, reparación, oxígeno y carga del FTL. |
| 0.9 | Conversor en la propia Vita (sin PC), tutorial, LiveArea con arte, teclado del sistema. |
| 0.1 | Primera versión: backend de Vita, vistas HD/PSP, menú MODS, pantalla táctil. |

**Mods de datos:** un `ftl.dat` modificado con Slipstream debería convertirse igual (probado en PC con un mod de prueba:
un arma nueva y un cambio de daño; no probado en la Vita ni con mods reales). Los mods de Hyperspace no funcionan.

### Requisitos

- PS Vita o PS TV con HENkaku/Ensō y VitaShell. Probado en una PCH-1101, firmware 3.65. Los relojes van de serie
  (500/222 MHz); subirlos es decisión tuya, con más calor y desgaste.
- `ur0:data/libshacccg.suprx` (el compilador de shaders que usan todos los juegos con vitaGL). Si no lo tienes,
  instálalo antes de seguir.
- Tu copia de **FTL: Faster Than Light 1.6.x** (probado con la de Steam, 1.6.14) en el PC.
- Python 3.10 o superior con Pillow en el PC. Unos 400 MB libres en `ux0:`.

### Instalación

1. Descarga `FTLVita.vpk` de [Releases](../../releases).
2. **Convierte tus datos** en el PC, desde la carpeta del repositorio:
   ```
   python tools/convert.py --ftl-dat "<ruta a ftl.dat>" --out FTLPSP.PAK --audio-rate 44100 --hd
   ```
   Tarda unos minutos y genera `FTLPSP.PAK` (unos 360 MB). `--hd` añade las copias en alta resolución de la vista
   Vita (HD); sin él solo funciona la vista PSP (la página web del conversor tampoco las genera).
3. **Copia los datos** a `ux0:data/FTLPSP/` en la Vita (USB o FTP con VitaShell):
   - `FTLPSP.PAK`
   - el ejecutable del juego del que salió el PAK (`FTLGame.exe` en Windows), con ese mismo nombre. El juego comprueba
     al arrancar que coincide y no arranca sin él.
4. **Instala `FTLVita.vpk`** con VitaShell (selecciónalo, X → *Install*).
5. Abre **FTL Vita** desde la pantalla de inicio. La primera carga tarda unos 7 s.

Las partidas están en `ux0:data/FTLPSP/SAVEDATA/` y el registro en `ux0:data/FTLPSP/log.txt` (envíalo si algo falla).
*Quit* en el título cierra la aplicación.

| Síntoma | Causa probable |
|---|---|
| Se cierra al abrir sin mensaje | Falta `libshacccg.suprx` en `ur0:data/` |
| Pantalla de error sobre el ejecutable | Falta `FTLGame.exe` en `ux0:data/FTLPSP/` o no es el que se usó para convertir |
| La vista Vita (HD) se ve como la de PSP | El PAK se convirtió sin `--hd` |
| Pausas de ~1 s al cargar una partida | Normal por ahora (lectura del PAK en el hilo principal) |

### Sin PC: convertir en la propia Vita

En vez de los pasos 2 y 3 puedes copiar a `ux0:data/FTLPSP/` solo `ftl.dat` y `FTLGame.exe`, instalar el VPK y abrirlo.
La primera vez genera `FTLPSP.PAK` en la consola, con una barra de progreso. Tarda unos 14 minutos, ocurre una
sola vez y necesita unos 700 MB libres mientras convierte (`ftl.dat` + el PAK). Al terminar, la app borra `ftl.dat` (280 MB);
`FTLGame.exe` se queda. No cierres la app mientras tanto; si se interrumpe, empieza de nuevo.

### Controles

![Mapa de controles de PS Vita / PS Vita control map](docs/controls.png)

Son los de FTL-PSP: el mando se reparte en capas con L y R (L = tu nave, R = nave enemiga y armas, L + R = acciones de
nave). La lista completa está en [docs/controls.md](docs/controls.md). Resumen:

| Botón | Acción |
|---|---|
| Stick / D-pad | Cursor libre / saltar al siguiente objetivo |
| ✕ / ○ | Elegir, mover tripulación, abrir puertas / cancelar |
| △ / □ | Subir / bajar energía del sistema bajo el cursor |
| L + ✕○□△, R + ✕○□△ | Elegir tripulante 1–4 / armas 1–4 |
| L + R + ✕ | Mapa estelar / salto |
| Start | Pausa |
| Select (toque corto) | Menú de pausa |
| **Select + Start** | **Menú MODS** (solo Vita) |

### Compilar

Con [VitaSDK](https://vitasdk.org) y vitaGL instalados:

```
cmake -S . -B build/vita -G Ninja -DCMAKE_TOOLCHAIN_FILE=$VITASDK/share/vita.toolchain.cmake -DCMAKE_BUILD_TYPE=Release
cmake --build build/vita     # → build/vita/FTLVita.vpk
```

Si existe `local/livearea/` (tu propio icono y fondo, nunca se suben), el VPK los incluye. Para pruebas,
`ux0:data/FTLPSP/env.txt` admite las variables `FTLPSP_*` de la versión de escritorio (`FTLPSP_PRESS`, `FTLPSP_TOUCH`…).
La versión de PSP y la de escritorio se compilan como en el [proyecto original](https://github.com/Monk1mmmmm/ftl-psp)
(ver [CLAUDE.md](CLAUDE.md#build)).

### Créditos

- **[Monk1mmmmm](https://github.com/Monk1mmmmm)**: autor de FTL-PSP, el motor, las reglas, la interfaz y el conversor.
  Sin su trabajo este port no existiría.
- **Subset Games**: autores de *FTL: Faster Than Light*.
- [VitaSDK](https://vitasdk.org) y [vitaGL](https://github.com/Rinnegatamante/vitaGL).
- [stb_truetype y stb_vorbis](https://github.com/nothings/stb) (dominio público).
- Fuentes (todas con [SIL Open Font License 1.1](https://openfontlicense.org)): Audiowide, Bitcount Double, Handjet,
  Jersey 10, Jersey 15, Micro 5, Orbitron, Pixelify Sans, Press Start 2P, Quantico, Share Tech Mono, Silkscreen, Tiny5,
  VT323 y Workbench. Avisos en [res/fuentes/LICENCIAS.md](res/fuentes/LICENCIAS.md), licencias en `res/fuentes/licencias/`.
- Más detalle de las fuentes de investigación del motor: [docs/CREDITS.md](docs/CREDITS.md).

### ⚠️ Aviso legal

Proyecto de aficionados sin ánimo de lucro, sin relación con Subset Games ni respaldado por ellos. *FTL: Faster Than
Light* y su arte, música y texto son de Subset Games; **nada de eso está en este repositorio ni en sus releases**. El
motor es una reimplementación limpia basada en los archivos de datos del juego, documentación pública de la comunidad
y comportamiento observado.

---

## English

### What it is

FTLVita is a **fork of FTL-PSP** that brings the reimplementation of *FTL: Faster Than Light* to the **PS Vita**. It is
not an emulator or a translation of the original game: the engine, rules, UI and data converter are a clean-room
reimplementation written by **Monk1mmmmm** for the PSP (MIT license), and **that is by far the biggest part of the
work**. This repository only adds the Vita platform layer (`src/platform/vita/`) and some improvements. Monk1mmmmm's
commit history is kept intact and their license is in [LICENSE](LICENSE). If you like the game, **star the
[original project](https://github.com/Monk1mmmmm/ftl-psp)**.

**No game data is included.** You need your own copy of FTL 1.6.x; the converter reads it from your `ftl.dat`.

**Version 0.9** · Title ID `FTLP00001` · Status: playable at 60 fps; converts the data on the Vita itself; a full test run is still pending.

### 🤖 100 % "vibecoded" project

The Vita code, tools, tests and this documentation were written by an AI; the person running the project decides,
tests on a real Vita and gives feedback. There may be errors nobody has reviewed by hand.

| AI model | Use |
|---|---|
| **Claude Opus 5.5 and Sonnet 5.5** (Anthropic) | Design, code, on-console debugging and documentation |

### What this Vita version adds

- Vita backend on vitaGL: 60 fps on a PCH-1101 (firmware 3.65, HENkaku), music, sound effects and saving.
- Two views, chosen in **Options → Display** (applied on restart): **Vita (HD)**, using your copy's art at twice the
  resolution, or **PSP**, using the 480×272 art scaled 2×.
- **MODS** menu (**Select + Start**, on the title screen or in game):
  - **Font**: the original font or one of 15 bundled ones (Left/Right picks, X applies). Text never moves. You can add
    your own `.ttf` files to `ux0:data/FTLPSP/fuentes/`.
  - **Touch**: turns the touch screen on or off.
  - **Display**: the view setting above.
- **Touch screen** (can be turned off in MODS):
  - In combat, tapping a room, a crew member, a door, an enemy room or the jump button is the same as moving the cursor
    there and pressing X. Tapping a weapon toggles it; on systems, the icon adds a power bar and the bars remove one.
  - Menus (title, pause, options, MODS, events): tapping an entry selects it; on `< >` options the left half decrements
    and the right half increments. Tapping the help line at the bottom goes back.
  - Map, store, ship screen, hangar and game over: the first tap selects, the second activates.
- System keyboard for naming the ship and crew (ASCII characters only).
- Scene-change stalls 35–73 % shorter (PAK entries read with a single call).
- **Converter inside the Vita**: the first time you open the app it builds `FTLPSP.PAK` from your `ftl.dat` and
  `FTLGame.exe`, no PC needed (about 14 minutes, with a progress bar) and deletes `ftl.dat` when done.
- **Tutorial** in the main menu: a practice run following the game's own steps and texts.
- **LiveArea** with FTL icon, background and startup screen.
- **Rules fixed** against the FTL wiki (`docs/mechanics/AUDIT.md`): enemy AI aims every projectile separately, bombs can
  miss, the enemy cloaks as soon as it can, repairs take 12.5 s per bar or breach, new oxygen rates and FTL charge times
  by engines and crew.

### Versions

| Version | What changed |
|---|---|
| 0.9.3 | The rest of the audited rules: oxygen leaks gradually through airlocks and breaches and spreads between rooms, the drive charges even with only a hazard, Zoltan death blast, crew speed, sabotage, melee damage and enemy escape. Clear message if the conversion runs out of space. |
| 0.9.2 | On-Vita conversion uses 3 threads and drops from about 21 to about 14 minutes. It used to abort near 95 % because the heap fragmented; large buffers now come from system memory. |
| 0.9.1 | Rules fixes: AI targeting, bombs, enemy cloak, repair, oxygen and FTL charge. |
| 0.9 | Converter on the Vita itself (no PC), tutorial, LiveArea with art, system keyboard. |
| 0.1 | First release: Vita backend, HD/PSP views, MODS menu, touch screen. |

**Data mods:** an `ftl.dat` modified with Slipstream should convert the same way (tested on PC with a test mod: a new
weapon and a damage change; not tested on the Vita or with real mods). Hyperspace mods do not work.

### Requirements

- A PS Vita or PS TV with HENkaku/Ensō and VitaShell. Tested on a PCH-1101, firmware 3.65. Clocks stay at the defaults
  (500/222 MHz); raising them is up to you, with more heat and wear.
- `ur0:data/libshacccg.suprx` (the shader compiler every vitaGL game needs). Install it first if you don't have it.
- Your own copy of **FTL: Faster Than Light 1.6.x** (tested with the Steam one, 1.6.14) on a PC.
- Python 3.10+ with Pillow on the PC. About 400 MB free on `ux0:`.

### Installation

1. Download `FTLVita.vpk` from [Releases](../../releases).
2. **Convert your data** on the PC, from the repository folder:
   ```
   python tools/convert.py --ftl-dat "<path to ftl.dat>" --out FTLPSP.PAK --audio-rate 44100 --hd
   ```
   It takes a few minutes and writes `FTLPSP.PAK` (about 360 MB). `--hd` adds the high-resolution copies used by the
   Vita (HD) view; without it only the PSP view works (the browser converter doesn't make them either).
3. **Copy the data** to `ux0:data/FTLPSP/` on the Vita (USB or FTP with VitaShell):
   - `FTLPSP.PAK`
   - the game executable the PAK was made from (`FTLGame.exe` on Windows), with the same file name. The game checks at
     start-up that it matches and won't start without it.
4. **Install `FTLVita.vpk`** with VitaShell (select it, X → *Install*).
5. Open **FTL Vita** from the LiveArea. The first load takes about 7 s.

Saves are in `ux0:data/FTLPSP/SAVEDATA/` and the log is `ux0:data/FTLPSP/log.txt` (attach it if something fails).
*Quit* on the title screen closes the app.

| Symptom | Likely cause |
|---|---|
| Closes on launch with no message | `libshacccg.suprx` missing from `ur0:data/` |
| Error screen about the executable | `FTLGame.exe` missing from `ux0:data/FTLPSP/` or not the one used to convert |
| Vita (HD) view looks like the PSP one | The PAK was converted without `--hd` |
| ~1 s pause when loading a save | Expected for now (the PAK is read on the main thread) |

### No PC: convert on the Vita

Instead of steps 2 and 3 you can copy only `ftl.dat` and `FTLGame.exe` to `ux0:data/FTLPSP/`, install the VPK and open
it. On first launch it builds `FTLPSP.PAK` on the console, with a progress bar. It takes about 14 minutes, happens only
once and needs about 700 MB free while converting (`ftl.dat` + the PAK). When done, the app deletes `ftl.dat` (280 MB);
`FTLGame.exe` stays. Don't close the app meanwhile; if interrupted, it starts over.

### Controls

![Mapa de controles de PS Vita / PS Vita control map](docs/controls.png)

They are FTL-PSP's: the pad is split into layers with L and R (L = your ship, R = enemy ship and weapons, L + R = ship
actions). The full list is in [docs/controls.md](docs/controls.md). Summary:

| Button | Action |
|---|---|
| Stick / D-pad | Free cursor / jump to the next target |
| ✕ / ○ | Select, move crew, open doors / cancel |
| △ / □ | Power up / down the system under the cursor |
| L + ✕○□△, R + ✕○□△ | Select crew 1–4 / weapons 1–4 |
| L + R + ✕ | Star map / jump |
| Start | Pause |
| Select (tap) | Pause menu |
| **Select + Start** | **MODS menu** (Vita only) |

### Building

With [VitaSDK](https://vitasdk.org) and vitaGL installed:

```
cmake -S . -B build/vita -G Ninja -DCMAKE_TOOLCHAIN_FILE=$VITASDK/share/vita.toolchain.cmake -DCMAKE_BUILD_TYPE=Release
cmake --build build/vita     # → build/vita/FTLVita.vpk
```

If `local/livearea/` exists (your own icon and background, never committed) the VPK includes it. For tests,
`ux0:data/FTLPSP/env.txt` accepts the same `FTLPSP_*` variables as the desktop build (`FTLPSP_PRESS`, `FTLPSP_TOUCH`…).
The PSP and desktop builds are built as in the [original project](https://github.com/Monk1mmmmm/ftl-psp)
(see [CLAUDE.md](CLAUDE.md#build)).

### Credits

- **[Monk1mmmmm](https://github.com/Monk1mmmmm)**: author of FTL-PSP, the engine, rules, UI and converter. This port
  would not exist without their work.
- **Subset Games**: creators of *FTL: Faster Than Light*.
- [VitaSDK](https://vitasdk.org) and [vitaGL](https://github.com/Rinnegatamante/vitaGL).
- [stb_truetype and stb_vorbis](https://github.com/nothings/stb) (public domain).
- Fonts (all under the [SIL Open Font License 1.1](https://openfontlicense.org)): Audiowide, Bitcount Double, Handjet,
  Jersey 10, Jersey 15, Micro 5, Orbitron, Pixelify Sans, Press Start 2P, Quantico, Share Tech Mono, Silkscreen, Tiny5,
  VT323 and Workbench. Notices in [res/fuentes/LICENCIAS.md](res/fuentes/LICENCIAS.md), licenses in `res/fuentes/licencias/`.
- Engine research sources: [docs/CREDITS.md](docs/CREDITS.md).

### ⚠️ Legal notice

A non-commercial fan project, not affiliated with or endorsed by Subset Games. *FTL: Faster Than Light* and its art,
music and text belong to Subset Games; **none of them are in this repository or its releases**. The engine is a
clean-room reimplementation based on the game's data files, public community documentation and observed behaviour.

---

## License / Licencia

The source code is released under the [MIT License](LICENSE) (copyright Monk1mmmmm for the original work). It covers
only the code written for this project, not *FTL: Faster Than Light* or any of its assets, which are never part of this
repository. Third-party code keeps its own license (`stb_vorbis` and `stb_truetype` are public domain; the bundled
fonts are OFL 1.1).

El código fuente se publica bajo la [licencia MIT](LICENSE) (copyright de Monk1mmmmm por el trabajo original). Cubre
solo el código escrito para este proyecto, no *FTL: Faster Than Light* ni sus recursos, que nunca forman parte de este
repositorio. El código de terceros conserva su licencia.
