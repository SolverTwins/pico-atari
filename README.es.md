# pico-atari

[In English](README.md)

Las Atari 2600, 5200 y 7800, y los ordenadores Atari 800XL y 130XE, en un RP2350, para pico-bootLoader: cuatro programas.

<img src="docs/atari2600.png" width="400"> <img src="docs/atari5200.png" width="400"> <img src="docs/atari7800.png" width="400"> <img src="docs/atari800.png" width="400"> 

## Placa

Una **Waveshare RP2350-PiZero** (HW_CONFIG 7) con 8 MB de PSRAM soldados, con [pico-bootLoader](https://github.com/PicoPlus-devel/pico-bootLoader). Es la única placa en la que se ha probado. El código también compila para las placas HSTX de Frank, pero ahí no lo ha probado nadie todavía.

La imagen sale por HDMI, o por una pantalla ILI9341 si está conectada: [cableado y táctil](https://github.com/SolverTwins/pico-bootLoader-extra/blob/main/docs/SCREEN.es.md).

> **Overclock: lee esto antes.** El programa pone el RP2350 a 504 MHz y 1,70 V. Ese voltaje queda muy fuera de lo que especifica el fabricante y a la larga puede dañar la placa. No todos los chips arrancan a esa velocidad. Y no todas las pantallas dan imagen: unas van bien, en otras tiembla o se corta, y algunas teles no enseñan nada. Lo usas bajo tu responsabilidad; un disipador ayuda con el calor, no con el voltaje.

## Versión 0.11

- **Atari 800XL y 130XE**, un cuarto programa: cartuchos, discos `.atr` y programas `.xex`.
- **About**, en los ajustes, y el día y la hora en que se hizo el programa.

**Todavía no se ha probado en una placa**, solo en el PC y, algunos programas, en un simulador de la placa. Las fuentes de la versión anterior están en el historial, y las de la 0.9.6 en la rama `v0.9.6`.

Desde la 0.10:

- **About**, en los ajustes: la máquina, con juegos moviéndose en la pantalla, y quién ha hecho cada parte. La idea y el estilo son de Frank Hoedemakers.

## Instalar

1. Prepara la tarjeta con [pico-bootLoader](https://github.com/PicoPlus-devel/pico-bootLoader).
2. Lo más fácil es el paquete completo de [pico-bootLoader-extra](https://github.com/SolverTwins/pico-bootLoader-extra/releases): lleva este programa, su dibujo en el menú y un script de Windows que copia tus juegos a su carpeta.
3. A mano: copia el `.uf2` en `/emu/7` de la tarjeta y añade su línea a `/emu/console.txt`:

```
picoAtari2600;atari2600;Atari 2600
picoAtari5200;atari5200;Atari 5200
picoAtari7800;atari7800;Atari 7800
```

y esta en `/emu/computer.txt`:

```
picoAtari800;atari800;Atari 800XL y 130XE
```

## Archivos en la tarjeta

| Programa | Cartuchos | Además |
|---|---|---|
| `picoAtari2600` | `/roms/A2600` (`.a26`, `.bin`) | |
| `picoAtari5200` | `/roms/A5200` (`.a52`, `.bin`, `.car`) | `/BIOS/5200.rom` si la tienes. Sin ella lleva una pequeña propia, y no van todos los juegos |
| `picoAtari7800` | `/roms/A7800` (`.a78`) | |
| `picoAtari800` | `/roms/A800`: cartuchos (`.car`, `.rom`, `.bin`), discos (`.atr`), programas (`.xex`) | `/BIOS/a800xl.zip`, el de MAME |

El cartucho puede ir dentro de un `.zip`.

## Mandos

| Mando | Atari |
|---|---|
| Cruceta | Palanca |
| A, B | Botones de disparo |
| START, SELECT | 2600 y 7800: Reset y Select. 5200: Start y Asterisco |
| Atari 800: START, X, Y, L, R | Start, Select, Option, Espacio y Return. El teclado entero sale en pantalla con SELECT, o por USB |
| SELECT + START | Ajustes, y salir del juego |
| START + A | Imágenes por segundo |

## Estado

**Atari 800:** en el PC se han probado 27 títulos, cartuchos y discos, y todos se ven bien menos la pantalla de título de Dropzone. En el PC se miraron unos pocos cartuchos de cada una, y en un simulador de la RP2350-PiZero los tres programas arrancan un juego. Todavía no hay noticias de una placa de verdad.

## ¿Algo va mal?

[Abre una incidencia](https://github.com/SolverTwins/pico-atari/issues/new/choose) y di qué juego es, qué pasa y qué número sale con START + A. Cada programa tiene su propia lista, para ir arreglando los juegos uno a uno.

Como se compila, los créditos y la licencia: en el [README en inglés](README.md#building).
