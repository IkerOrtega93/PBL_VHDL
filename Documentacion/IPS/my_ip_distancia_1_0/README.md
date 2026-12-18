# my_ip_distancia · Sensor HC-SR04

La instancia `my_ip_distancia_0` tiene base AXI `0x43C80000`. Genera el pulso `trigger` (puerto `Distancia`, pin `V12`) y mide el eco que llega por `echo` (pin `W13`).

| Offset | Acceso | Campo |
|---|---|---|
| `0x00` | R/W | Bit 0. Reset activo a 1 |
| `0x04` | R | Duración del eco en µs (bits 14:0) |

La IP trabaja con una base de tiempos de 1 MHz y entrega la duración del eco. El firmware calcula la distancia con `cm = µs / 58`. Esa distancia fija la consigna en A3 y en las pantallas de distancia del estado libre.

Fuentes de referencia: `IPS/my_ip_distancia_1_0/hdl/my_hcsr04.vhd`.

[Catálogo](../README.md)
