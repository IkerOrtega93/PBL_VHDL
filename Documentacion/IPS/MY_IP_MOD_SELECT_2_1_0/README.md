# MY_IP_MOD_SELECT_2 · Selector de modos

La instancia `MY_IP_MOD_SELECT_2_0` tiene base AXI `0x43CA0000`. Recibe los dos interruptores y los cuatro botones filtrados, mantiene el estado del menú y decide qué duty llega al motor.

| Offset | Acceso | Campo |
|---|---|---|
| `0x00` | R/W | Bit 0. Inicio (reset) activo a 1 |
| `0x04` | R | Estado: `00` CONF_APP, `01` LIBRE, `10` CONF_PI, `11` EJECUCION |
| `0x08` | R | Opción resaltada |
| `0x0C` | R | Modo de aplicación confirmado |
| `0x10` | R | Ajuste PI confirmado |
| `0x14` | R | Pantalla dentro del estado (`VIS`) |
| `0x18` | R | Consigna |
| `0x1C` | R | Duty manual, de 0 a 100 % en pasos de 10 |
| `0x20` | R | Kp en crudo, en pasos de 1 |
| `0x24` | R | Ki en crudo, en pasos de 1 |

Cada botón actúa al soltarlo. En `CONF_APP` y `CONF_PI`, `+` y `−` mueven la opción y `REG` la guarda. En la segunda pantalla de cada estado, `REG` alterna el parámetro que se edita.

| Puerto | Uso |
|---|---|
| `sw[1:0]` | Interruptores `SW1 SW0` |
| `btn_mas`, `btn_menos`, `btn_vis`, `btn_reg` | Salidas de los cuatro `my_ip_filtro` |
| `pwm_pi[31:0]` | Duty calculado por `MY_IP_PI_REG_G5_0` |
| `pwm_out[31:0]` | Duty hacia `MY_IP_DC_DIV_0/duty_cycle_in` |

En EJECUCION, con modo `1` (Manual), `pwm_out` toma el duty de los botones. Con los modos `2` a `5`, toma el duty del PI. Con STOP, o fuera de EJECUCION, vale 0.

La aplicación mantiene cursores propios sobre los registros de la IP para que la opción resaltada en la OLED sea siempre la que se guarda con `REG` (`sel_leer`). Convierte Kp y Ki con `KP_ESCALA = 0,1` y `KI_ESCALA = 1`.

Fuentes de referencia: `IPS/MY_IP_MOD_SELECT_2_1_0/hdl/my_mod_select_2.vhd` y `sel_leer` en `main_menu_oled.c`.

[Catálogo](../README.md)
