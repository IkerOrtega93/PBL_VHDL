# Biblioteca de la OLED

Los archivos `oled96.c`, `oled96.h` y `fonts.c` controlan la pantalla SSD1306 de 128 × 64 a través de `axi_iic_1`. Hay una copia en `IPS/oled` y otra en `Vitis/app_PBL_VHDL_V14/src`.

| Función | Uso |
|---|---|
| `oledInit` | Inicializa la pantalla en la dirección `0x3C` |
| `oledFill` | Llena la pantalla con un patrón |
| `oledWriteString`, `oledSetPixel` | Escriben texto y píxeles |

`main_menu_oled.c` incluye `oled96.c` directamente. `oled96.c` lleva fija la dirección del controlador I²C, que debe ser `0x41610000`. La aplicación dibuja en un framebuffer propio de 8 páginas × 128 columnas y envía solo las páginas que cambian, para que la pantalla no parpadee.

[Catálogo](../README.md)
