# MY_IP_DC_DIV · Motor DC

La instancia `MY_IP_DC_DIV_0` tiene base AXI `0x43C00000`. Recibe el duty por el puerto `duty_cycle_in[31:0]` desde la salida `pwm_out` del selector de modos y genera `pwm_dc_motor[1:0]` hacia el driver.

| Offset | Acceso | Campo |
|---|---|---|
| `0x00` | R/W | Bit 0. Reset activo a 1. Con reset, el PWM queda a 0 |
| `0x04` | R/W | Bit 0. Sentido: `0` saca el PWM por el bit 0 y `1` por el bit 1 |
| `0x08` | R | Duty que llega por `duty_cycle_in`, de 0 a 100 % |
| `0x0C` | R/W | Frecuencia del PWM en Hz (bits 16:0) |
| `0x10` | R | Bit 0. `error_dc`: el duty recibido es mayor que 100 |

Un núcleo Divider Generator (`div_gen_0`) calcula `50000 / frecuencia`. Con ese cociente, la IP obtiene el periodo y el ancho de pulso solo con multiplicaciones registradas. El firmware la configura a 500 Hz con `DIRECCION_MOTOR = 1` y lee el registro `0x08` para mostrar el duty real.

| Puerto | Uso |
|---|---|
| `duty_cycle_in[31:0]` | Duty desde `MY_IP_MOD_SELECT_2_0/pwm_out` |
| `duty_cycle_out[31:0]` | Copia del duty (sin conectar) |
| `pwm_dc_motor[1:0]` | Salidas hacia el driver, pines `Y18` y `Y19` |

Fuentes de referencia en el repositorio: `IPS/MY_IP_DC_DIV_1_0/hdl/my_dc_div.vhd` y `main_menu_oled.c` (`motor_arrancar`).

[Catálogo](../README.md)
