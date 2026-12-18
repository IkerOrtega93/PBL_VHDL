# my_ip_filtro · Filtro de los botones

Las instancias `my_ip_filtro_0` a `my_ip_filtro_3` (`0x43CE0000`, `0x43CF0000`, `0x43D00000` y `0x43D10000`) filtran `boton_mas`, `boton_menos`, `boton_vis` y `boton_reg`. Sus salidas van a las entradas `btn_mas`, `btn_menos`, `btn_vis` y `btn_reg` del selector de modos.

| Offset | Acceso | Campo |
|---|---|---|
| `0x00` | R/W | Bit 0. Reset activo a 1 |
| `0x04` | R/W | Ventana de filtrado en µs (bits 19:0) |
| `0x08` | R | Bit 0. Salida filtrada |

La máquina de estados trabaja con una base de 1 µs. Un cambio de la entrada solo pasa a la salida si se mantiene durante la ventana configurada. La aplicación no escribe en estas cuatro instancias, así que trabajan con el valor de reset de los registros: ventana 0.

Fuentes de referencia: `IPS/MY_IP_FILTRO_1_0/hdl/my_filtro.vhd`.

[Catálogo](../README.md)
