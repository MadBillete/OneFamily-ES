<h1 align="center">OneFamily ES</h1>
<p align="center">
  <b>Mod en español de <a href="https://github.com/ChiricoG/OneFamily">OneFamily</a> (de ChiricoG) con interfaz nueva, perfiles de botones y funciones nuevas para el GameSir Nova Lite 2</b><br><i>Mod hecho por MadBillete</i>
</p>

<p align="center">
  <img src="https://img.shields.io/badge/Basado%20en-OneFamily%20de%20ChiricoG-0070D1?style=for-the-badge" alt="Basado en OneFamily de ChiricoG"/>
  <img src="https://img.shields.io/badge/Versión-v2.3.1-orange?style=for-the-badge" alt="v2.3.1"/>
  <img src="https://img.shields.io/badge/GoldHEN-≥%202.4b18.10-0070D1?style=for-the-badge&logo=playstation" alt="GoldHEN"/>
  <img src="https://img.shields.io/badge/Licencia-MIT-green?style=for-the-badge" alt="MIT"/>
</p>

<p align="center">
  <img src="docs/capturas/1_inicio.png" width="85%" alt="Pantalla de inicio"/>
</p>

---

## Créditos primero

**Todo el trabajo de fondo es de [ChiricoG](https://github.com/ChiricoG)**, autor de **[OneFamily](https://github.com/ChiricoG/OneFamily)**. Su daemon es lo que hace que los mandos funcionen en la PS4. Este repositorio es un **mod hecho por MadBillete** sobre su código: cambia la app (la interfaz) y añade funciones, pero el controlador de fondo es el de OneFamily.

- Proyecto original: https://github.com/ChiricoG/OneFamily (licencia MIT)
- Agradecimientos del proyecto original: [Diram1x](https://github.com/Diramix), por la investigación del DualSense por Bluetooth en PS4.
- El mod se hizo con ayuda de inteligencia artificial (Claude), en el diseño de la interfaz y en el código.
- Si te gusta, **apoya y dale estrella al proyecto original**. Los fallos del daemon (detección de mandos, Bluetooth, etc.) se reportan allí; los fallos de esta interfaz, aquí.

El README original está en [README_OneFamily_original.md](README_OneFamily_original.md).

---

## ¿Qué es OneFamily?

OneFamily es un homebrew para **PS4 con GoldHEN** que deja usar casi cualquier mando como si fuera un DualShock 4: mandos de Xbox (360, One, Series), mandos XInput de PC, DualSense y DualSense Edge por Bluetooth, Switch Pro, DualShock 3, Stadia y mandos HID genéricos. Funciona en todo el sistema (menú de la PS4, inicio de sesión y todos los juegos) porque corre en segundo plano y registra el mando en la consola como un DS4 real.

## ¿Qué cambia en este mod?

| | OneFamily original | OneFamily ES |
| :--- | :--- | :--- |
| Idioma | Inglés | Español e inglés (automático según la PS4) |
| Inicio | Guía de instalación | Mando detectado con su dibujo, conexión, jugador, usuario de la PS4 y lista de mandos compatibles |
| Panel | Probador de sticks y gatillos | Sticks y gatillos en vivo, ajustes rápidos, vibración y calibración en una sola pantalla |
| Prueba de botones | — | Mando dibujado que se ilumina al pulsar, **touchpad multitáctil** y **prueba de luz RGB** |
| Reasignar botones | Lista de botones HID | Nombres del mando real (`A → ✕ Cruz`), **6 perfiles por mando** para distintos juegos |
| Mandos sin touchpad | Combo con View | Combos configurables para clic y deslizamiento del touchpad |
| GameSir Nova Lite 2 | Compatible | Se elige una vez y se recuerda, dibujo propio, nombres reales de sus botones en el mapeo, combos de touchpad y guía para programar L4/R4 |
| Aspecto | Tema azul | Colores según el mando, modo claro y oscuro |

### Comparación

<p align="center"><img src="docs/comparaciones/1_inicio.jpg" width="100%" alt="Inicio"/></p>
<p align="center"><img src="docs/comparaciones/2_panel.jpg" width="100%" alt="Panel"/></p>
<p align="center"><img src="docs/comparaciones/3_mapeo.jpg" width="100%" alt="Mapeo"/></p>
<p align="center"><img src="docs/comparaciones/4_ajustes.jpg" width="100%" alt="Ajustes"/></p>

### Más capturas

| | |
| :---: | :---: |
| <img src="docs/capturas/3_prueba.png" alt="Prueba de botones"/> Prueba de botones | <img src="docs/capturas/12_prueba_touchpad.png" alt="Touchpad"/> Touchpad multitáctil |
| <img src="docs/capturas/13_prueba_luz.png" alt="Luz"/> Prueba de luz | <img src="docs/capturas/6_inicio_modo_claro.png" alt="Modo claro"/> Modo claro |

**Probado en una PS4 real** con GoldHEN, usando el GameSir Nova Lite 2 (receptor 2.4G) y un DualShock 4 original.

---

## Instalación

Versión probada en una PS4 real (firmware 13.50, GoldHEN).

**Requisitos:** PS4 con **GoldHEN 2.4b18.10 o superior** y **AutoRun activado** (Ajustes → GoldHEN → PayLoader → Enable AutoRun). Sin AutoRun el daemon no arranca y los mandos no funcionan.

1. Descarga el `.pkg` (o el `.zip` si tu navegador bloquea el `.pkg`) desde **[Releases](../../releases/latest)**.
2. Cópialo a la PS4:
   - **Por FTP:** activa el FTP de GoldHEN (puerto 2121) y pásalo a `/data/pkg/`.
   - **Por USB:** ponlo en la raíz de una memoria en exFAT o FAT32.
3. Instálalo con el **Package Installer** de GoldHEN (Ajustes → Debug Settings → Game → Package Installer).
4. Abre **OneFamily ES**. La primera vez instala el daemon y configura el arranque automático, igual que OneFamily.
5. Reinicia la consola, vuelve a cargar GoldHEN y conecta tu mando.

> Se instala con el mismo ID que OneFamily, así que **reemplaza** a la app original. Para volver al original, instala su PKG desde [sus Releases](https://github.com/ChiricoG/OneFamily/releases).

### GameSir Nova Lite 2

- Funciona con el **receptor 2.4G** y por cable. En la PS4 aparece como un DualShock 4 genérico; en **Inicio** puedes elegir "GameSir Nova Lite 2" y la app lo recordará.
- **No pulses View + Menu** a la vez: cambia el modo del mando y se desconecta. Mantén **M** para ver el modo (verde = XInput).
- **L4 / R4** no envían nada por defecto. Prográmalos en el mando: mantén **M** y pulsa L4 (o R4) hasta que la luz parpadee, pulsa el botón que quieres copiar y pulsa L4 (o R4) otra vez. En **Mapeo → Botones extra** está la guía.

---

## Compilar desde el código

El proyecto original se compila con los scripts de PowerShell (`build_daemon.ps1`, `build_app.ps1`). Este mod añade [`scripts/build_linux.sh`](scripts/build_linux.sh) para compilar en Linux con el toolchain de [OpenOrbis](https://github.com/OpenOrbis/OpenOrbis-PS4-Toolchain) (v0.5.4). Revisa las rutas del principio del script antes de usarlo.

```bash
KEEP_PAYLOAD=1 ./scripts/build_linux.sh .
```

El código nuevo de la interfaz está en `app/src/v2/` y las traducciones en `app/src/lang.cpp`. Los cambios de cada versión están en [CHANGELOG_MADBILLETE.md](CHANGELOG_MADBILLETE.md). El historial de git conserva todos los commits originales de ChiricoG; los del mod van encima de `v1.2.4-beta2` (commit `3204427`).

---

## Licencia

Licencia **MIT**, igual que el original. Ver [LICENSE](LICENSE): se mantiene el aviso de copyright del proyecto original y se añade el de las modificaciones de MadBillete.

Fuentes incluidas: Inter y Space Grotesk (SIL Open Font License).

---

<details>
<summary><b>English</b></summary>

**OneFamily ES** is an unofficial mod of [OneFamily](https://github.com/ChiricoG/OneFamily) by **ChiricoG** (MIT). All the controller daemon work is ChiricoG's; this mod by MadBillete replaces the companion app with a new interface (Spanish and English, follows the PS4 language), adds per-game button profiles, a multitouch touchpad test, a light bar test, and new features for the GameSir Nova Lite 2 (already supported by OneFamily): its own art, real button names in the mapping screen, touchpad combos and an L4/R4 setup guide. Built with the help of AI (Claude). Tested on a real PS4 with GoldHEN. Download the PKG from [Releases](../../releases/latest) and install it with GoldHEN's Package Installer (AutoRun must be enabled). It replaces the original app (same title ID). Please star and support the original project.

</details>
