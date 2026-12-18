# MY_IP_PI_REG_G5 · Regulador PI

La instancia `MY_IP_PI_REG_G5_0` tiene base AXI `0x43C40000`. Recibe la velocidad media en `rpm_in[31:0]` desde `MY_IP_HALL_2_DIV_0` y saca el duty por `duty_out[31:0]` hacia la entrada `pwm_pi` del selector de modos. Calcula una vez cada 10 ms, con un reloj de 100 MHz.

| Offset | Acceso | Campo |
|---|---|---|
| `0x00` | R/W | Bit 0. Reset activo a 1. Vacía el integral y pone el duty a 0 |
| `0x04` | R/W | Bit 0. Habilitación del núcleo |
| `0x08` | R/W | Consigna en RPM, Q16.16 |
| `0x0C` | R/W | Ganancia Kp, Q16.16 |
| `0x10` | R/W | Ganancia Ki, Q16.16 |
| `0x14` | R | Duty calculado, de 0 a 100 |
| `0x18` | R | Error `consigna − rpm` del último cálculo, Q16.16 |

## Algoritmo

En cada periodo de muestreo `Ts = 10 ms` (`655` en Q16.16), el núcleo calcula:

```
e        = consigna − rpm
P        = Kp · e
I_tent   = I + Ki · e · Ts
u        = P + I_tent
duty     = sat(u, 0, 100)
```

El integral solo se actualiza cuando `u` queda dentro de 0–100 %. Si la salida satura, se conserva el integral anterior: es un anti-windup por integración condicional. Las operaciones se hacen en aritmética con signo de 64 bits para evitar desbordamientos.

## Uso desde el firmware

| Función | Qué hace |
|---|---|
| `motor_arrancar` | Reinicia el PI, carga Kp, Ki y la consigna y lo habilita. |
| `pi_aplicar` | Carga las ganancias del ajuste elegido en el selector. |
| `pi_consigna` | Escribe la consigna como `rpm × 65536`. |
| `motor_parar` | Pone la consigna a 0, deshabilita el PI y lo deja en reset. |

Con consigna 0, el bucle principal mantiene el PI en reset para que el integral no deje un duty residual.

| Ajuste | Kp | Ki | Kp Q16.16 | Ki Q16.16 |
|---|---:|---:|---|---|
| Óptima | 1,5425 | 6,2824 | `0x00018AE4` | `0x0006484C` |
| Subamortiguada | 2,4134 | 18,4363 | `0x000269D2` | `0x00126FB3` |
| Sobreamortiguada | 0,7794 | 2,1376 | `0x0000C784` | `0x0002233B` |
| Custom | crudo × 0,1 | crudo × 1 | `kp × 65536` | `ki × 65536` |

La pantalla PI del estado `11` muestra, para cada escalón de consigna, la sobreoscilación, el tiempo de establecimiento y el error permanente medidos en la placa.

Fuentes de referencia: `IPS/MY_IP_PI_REG_G5_1_0/hdl/pi_regulador_g5.vhd` y `libreria.h`.

[Catálogo](../IPS/README.md)
