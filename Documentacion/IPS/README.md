# Catálogo de IP · Grupo 5

El diseño de la PYNQ-Z2 tiene **21 periféricos AXI** (18 bloques propios y 3 controladores I²C) y **3 bloques de infraestructura**. Los offsets de cada ficha se suman a la dirección base de su instancia. **R** indica lectura y **R/W** lectura y escritura.

| Bloque | Instancias | Dirección base | Función |
|---|---:|---|---|
| [Filtro antirrebotes Hall](MY_IP_FILTRO_REBOTES_1_0/README.md) | 2 | `0x43C10000`, `0x43C20000` | Filtra las señales Hall azul y verde |
| [Filtro de botones](MY_IP_FILTRO_1_0/README.md) | 4 | `0x43CE0000` a `0x43D10000` | Filtra `+`, `−`, `VIS` y `REG` |
| [Hall](MY_IP_HALL_2_DIV_1_0/README.md) | 1 | `0x43C30000` | Mide la velocidad y el sentido del motor |
| [Regulador PI](../REGULADOR/README.md) | 1 | `0x43C40000` | Calcula el duty a partir de la consigna y de las RPM |
| [Selector de modos](MY_IP_MOD_SELECT_2_1_0/README.md) | 1 | `0x43CA0000` | Procesa interruptores y botones y elige el duty del motor |
| [Motor DC](MY_IP_DC_DIV_1_0/README.md) | 1 | `0x43C00000` | Genera el PWM y selecciona el sentido de giro |
| [RGB](MY_IP_RGB_1_0/README.md) | 6 | `0x43C50000` a `0x43C70000` y `0x43CB0000` a `0x43CD0000` | Un canal PWM por color en los dos LED |
| [DS18B20](my_ip_temperatura_1_0/README.md) | 1 | `0x43C90000` | Lee la temperatura por 1-Wire |
| [HC-SR04](my_ip_distancia_1_0/README.md) | 1 | `0x43C80000` | Mide la duración del eco de ultrasonidos |
| [AXI IIC](AXI_IIC/README.md) | 3 | `0x41600000` a `0x41620000` | Comunica el INA219, la OLED y el potenciómetro |
| [Zynq Processing System](processing_system7/README.md) | 1 | — | Ejecuta el firmware y proporciona reloj, reset y acceso AXI |
| [AXI SmartConnect](smartconnect/README.md) | 1 | — | Conecta el procesador con los 21 periféricos AXI |
| [Processor System Reset](proc_sys_reset/README.md) | 1 | — | Distribuye el reset sincronizado del sistema |

La [biblioteca de la OLED](oled/README.md) utiliza el controlador `axi_iic_1`.

## Cadena del motor

```
Hall azul/verde → MY_IP_FILTRO_REBOTES (×2) → MY_IP_HALL_2_DIV ──rpm_medio_sal──► MY_IP_PI_REG_G5
                                                                                     │ duty_out
botones → my_ip_filtro (×4) ─► MY_IP_MOD_SELECT_2 ◄──────────── pwm_pi ──────────────┘
switches ─────────────────────►        │ pwm_out
                                       ▼
                               MY_IP_DC_DIV ──► pwm_dc_motor_0[1:0] → driver
```

[Proyecto](../../README.md) · [Diagrama de bloques](../../dise%C3%B1o.pdf) · [Puertos y pines](../README_puertos_y_pines.md)
