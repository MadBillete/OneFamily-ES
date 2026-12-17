# Cambios de OneFamily ES (mod de MadBillete)

Todas las versiones parten de OneFamily v1.2.4-beta2 (rama `dev` de [ChiricoG/OneFamily](https://github.com/ChiricoG/OneFamily), commit `3204427`).

## v2.4-multiusb3 (prueba, varios mandos USB)
- Incluye el arreglo de la v2.3.2-beta1: al quitar un mando USB ya no se desconecta el DS4 por Bluetooth (no se llama a `sceMbusDisconnectDevice` con el handle del mando virtual).

## v2.4-multiusb2 (prueba, varios mandos USB)
- La v2.4-beta1 congeló la PS4 al activar el JB con dos mandos USB conectados. Esta beta es para encontrar la causa:
  - El registro del daemon se guarda en disco después de cada línea, así se conserva aunque haya que apagar la consola a la fuerza.
  - Más líneas de registro en cada paso al conectar un mando USB.
  - Ya no se usan `sceUsbdGetBusNumber` / `sceUsbdGetDeviceAddress` (sospechosos).
  - Con varios mandos USB, el daemon siempre cede un momento de CPU en cada vuelta.

## v2.4-beta1 (prueba)
- **Varios mandos USB a la vez** (hasta 4): cada mando USB o receptor 2.4G recibe su propio mando virtual y su propio jugador, como ya pasaba con los DualSense por Bluetooth. Cambio en el daemon de OneFamily (`usb_driver.c`, `generic_hid.c`, `translator.c`, `vpad.c`).
- La vibración de cada juego va al mando correcto; la prueba de vibración de la app hace vibrar todos los mandos USB.
- Inicio: con dos o más mandos USB, △ cambia el mando que se muestra (y el que se edita en Mapeo).
- Ajustes: nueva opción **Varios mandos USB a la vez** (Activado por defecto). Desactivada, el daemon vuelve a usar un solo mando USB como antes.
- Primera versión en la que el daemon se compila desde el código fuente en lugar de usar el binario incluido por ChiricoG.

## v2.3.1
- La app pasa a llamarse **OneFamily ES** para que el protagonismo sea de OneFamily. MadBillete aparece como autor del mod en el pie de página y en Créditos.

## v2.3
- Prueba de botones con pestañas: **Botones / Touchpad / Luz**.
- Touchpad en vivo con dos dedos y rastro (DualShock 4, DS4 genérico y DualSense).
- Prueba de la barra de luz con ajuste RGB (DS4 original y DualSense por Bluetooth). Las pestañas solo salen en mandos compatibles.

## v2.2.1
- En Panel y Prueba de botones el stick izquierdo ya no navega, para poder probarlo sin cambiar los Ajustes rápidos.

## v2.2
- Mapeo por secciones (Perfiles, Botones, Touchpad, Botones extra): entrar con ✕, salir con ○, guardado automático.
- Nombres de los botones según el mando conectado (por ejemplo `A → ✕ Cruz`).
- 6 perfiles de botones por mando para distintos juegos.
- El nombre del usuario de la PS4 aparece en Inicio.

## v2.1
- Animaciones más fluidas: el fondo se dibuja una vez y solo se actualiza lo que se mueve.
- Mejor detección del mando real (DS4 original frente al mando virtual).
- Salir de la prueba manteniendo OPTIONS 1 segundo.

## v2.0.1 / v2.0.2
- Gatillos y bumpers etiquetados en el dibujo (LT/LB, RT/RB).
- Corregido el nombre de la opción "Intercambiar gatillos y bumpers".

## v2.0
- Interfaz nueva: Inicio, Panel, Prueba de botones, Mapeo y Ajustes, con dibujos de todos los mandos compatibles.
- Colores según el mando, modo claro y oscuro.
- Idioma automático según la PS4 (Español / English).
- Etiqueta de DualShock 4 original o genérico.
- Guía para programar L4/R4 en el GameSir Nova Lite 2.
- Se quitó el actualizador en línea para no reemplazar el mod con la versión oficial.

## v1.2.4-beta2 ES
- Traducción de la app al español.
