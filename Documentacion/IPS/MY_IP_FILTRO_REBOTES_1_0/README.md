# MY_IP_FILTRO_REBOTES · Filtro de las señales Hall

Las instancias `MY_IP_FILTRO_AZUL` (`0x43C10000`) y `MY_IP_FILTRO_VERDE` (`0x43C20000`) filtran las entradas `entrada_azul` (`T11`) y `entrada_verde` (`T10`). La salida `salida_pin` va a `MY_IP_HALL_2_DIV_0`.

| Offset | Acceso | Campo |
|---|---|---|
| `0x00` | R/W | Bit 0. Reset activo a 1 |
| `0x04` | R/W | Ventana de filtrado en µs (bits 19:0) |
| `0x08` | R | Bit 0. Salida filtrada |
| `0x0C` | R | Número de rebotes descartados |

Un cambio de la entrada solo pasa a la salida si se mantiene durante toda la ventana. El firmware reinicia las dos instancias y fija la ventana a `VENTANA_HALL_US = 100` µs.

Fuentes de referencia: `IPS/MY_IP_FILTRO_REBOTES_1_0/hdl/my_filtro_rebotes.vhd` y `main` en `main_menu_oled.c`.

[Catálogo](../README.md)
