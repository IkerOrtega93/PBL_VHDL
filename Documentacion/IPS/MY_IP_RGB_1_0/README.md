# MY_IP_RGB · Canal PWM de un LED RGB

Cada instancia genera el PWM de un color. El diseño usa seis:

| Instancia | Base AXI | LED y pin |
|---|---|---|
| `MY_IP_RGB_ROJO` | `0x43C60000` | LD5 rojo, `M15` |
| `MY_IP_RGB_VERDE` | `0x43C70000` | LD5 verde, `L14` |
| `MY_IP_RGB_AZUL` | `0x43C50000` | LD5 azul, `G14` |
| `MY_IP_RGB_ROJO_2` | `0x43CC0000` | LD4 rojo, `N15` |
| `MY_IP_RGB_VERDE_2` | `0x43CD0000` | LD4 verde, `G17` |
| `MY_IP_RGB_AZUL_2` | `0x43CB0000` | LD4 azul, `L15` |

| Offset | Acceso | Campo |
|---|---|---|
| `0x00` | R/W | Bit 0. Reset activo a 1 |
| `0x04` | R/W | Frecuencia del reloj en Hz |
| `0x08` | R/W | Frecuencia del PWM en Hz (bits 15:0, hasta 50 kHz) |
| `0x0C` | R/W | Duty de 0 a 100 % (bits 6:0) |
| `0x10` | R | Bit 0. Indicador `terror` |

`rgb_iniciar` configura cada canal con reloj de 100 MHz, PWM de 1 kHz y duty 0. El LED LD5 indica la temperatura (`rgb_por_temperatura`) y el LD4 el estado de la regulación (`estado_regulacion`). Los colores usan un brillo de `BRILLO_RGB = 30` %.

Fuentes de referencia: `IPS/MY_IP_RGB_1_0/hdl/RGB_1pin_23_24.vhd`.

[Catálogo](../README.md)
