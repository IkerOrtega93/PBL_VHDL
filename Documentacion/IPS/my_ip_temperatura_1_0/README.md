# my_ip_temperatura · Sensor DS18B20

La instancia `my_ip_temperatura_0` tiene base AXI `0x43C90000`. Gestiona el bus 1-Wire del DS18B20 por el puerto bidireccional `ds_data_bus` (pin `W16`).

| Offset | Acceso | Campo |
|---|---|---|
| `0x00` | R | Parte entera de la temperatura en °C (bits 7:0) |
| `0x04` | R | Parte decimal en dieciseisavos de °C (bits 3:0) |

La máquina de estados detecta el sensor, envía los comandos de conversión y lectura y extrae la temperatura del scratchpad. El firmware calcula `T = entero + decimal × 0,0625`. Trata como fallo de lectura los valores 255, 85,0 y 0,0. En ese caso el LED LD5 parpadea en morado.

Fuentes de referencia: `IPS/my_ip_temperatura_1_0/hdl/my_ds18b20.vhd`.

[Catálogo](../README.md)
