# Puertos y pines de la PYNQ-Z2

Esta guía recoge las asignaciones del archivo de restricciones `Constraints.xdc` del proyecto de Vivado. La columna **Pin FPGA** indica el `PACKAGE_PIN` del Zynq. `JA…` y `JB…` son los contactos de los conectores PMODA y PMODB. Todos los puertos usan `LVCMOS33` (lógica de 3,3 V). [Diagrama de bloques](../dise%C3%B1o.pdf)

## Botones e interruptores de la placa

| Control | Puerto Vivado | Pin FPGA | Función |
| --- | --- | --- | --- |
| SW0 | `sw_1[0]` | `M20` | Bit 0 del estado. |
| SW1 | `sw_1[1]` | `M19` | Bit 1 del estado. |
| BTN3 | `boton_mas` | `L19` | `+`: avanza o aumenta el valor. |
| BTN2 | `boton_menos` | `L20` | `−`: retrocede o disminuye el valor. |
| BTN0 | `boton_vis` | `D19` | `VIS`: cambia de pantalla. |
| BTN1 | `boton_reg` | `D20` | `REG`: confirma o cambia el parámetro seleccionado. |

Cada botón pasa por una instancia de `my_ip_filtro` antes de llegar al selector de modos.

## Motor, sensores y actuadores

| Señal | Puerto Vivado | Pin FPGA | Conector | Sentido desde la FPGA |
| --- | --- | --- | --- | --- |
| PWM motor (bit 1) | `pwm_dc_motor_0[1]` | `Y18` | `JA1_P` | Salida |
| PWM motor (bit 0) | `pwm_dc_motor_0[0]` | `Y19` | `JA1_N` | Salida |
| Hall azul | `entrada_azul` | `T11` | `JB2_P` | Entrada |
| Hall verde | `entrada_verde` | `T10` | `JB2_N` | Entrada |
| Temperatura 1-Wire (DS18B20) | `ds_data_bus_0` | `W16` | `JB3_N` | Bidireccional |
| Trigger HC-SR04 | `Distancia` | `V12` | `JB4_P` | Salida |
| Echo HC-SR04 | `Echo` | `W13` | `JB4_N` | Entrada |
| LED RGB 1 rojo | `pwm_color_Rojo` | `M15` | LD5 de la placa | Salida |
| LED RGB 1 verde | `pwm_color_Verde` | `L14` | LD5 de la placa | Salida |
| LED RGB 1 azul | `pwm_color_Azul` | `G14` | LD5 de la placa | Salida |
| LED RGB 2 rojo | `pwm_color_Rojo_2` | `N15` | LD4 de la placa | Salida |
| LED RGB 2 verde | `pwm_color_Verde_2` | `G17` | LD4 de la placa | Salida |
| LED RGB 2 azul | `pwm_color_Azul_2` | `L15` | LD4 de la placa | Salida |

`direccion = 0` lleva el PWM al bit 0 y deja el bit 1 a 0. `direccion = 1` hace lo contrario. El firmware arranca con `DIRECCION_MOTOR = 1`.

## Buses I²C

Cada par SDA/SCL es bidireccional. Las direcciones son las de 7 bits que usa la aplicación de Vitis.

| Dispositivo | Controlador y dirección | Puerto SDA | Pin SDA | Puerto SCL | Pin SCL |
| --- | --- | --- | --- | --- | --- |
| INA219 | `axi_iic_0`, `0x40` | `IIC_INA_sda_io` | `Y14` (`JB1_N`) | `IIC_INA_scl_io` | `W14` (`JB1_P`) |
| OLED | `axi_iic_1`, `0x3C` | `IIC_OLED_sda_io` | `U18` (`JA3_P`) | `IIC_OLED_scl_io` | `U19` (`JA3_N`) |
| Potenciómetro (ADC121) | `axi_iic_2`, `0x50` | `Potenciometro_sda_io` | `W18` (`JA4_P`) | `Potenciometro_scl_io` | `W19` (`JA4_N`) |

Las líneas de la OLED tienen `PULLUP` activado en el XDC.

## Resumen por conector

| Contacto | PMODA | PMODB |
| --- | --- | --- |
| 1 P / N | Motor `Y18` / `Y19` | INA219 SCL `W14` / SDA `Y14` |
| 2 P / N | Libre (`Y16` / `Y17`) | Hall azul `T11` / Hall verde `T10` |
| 3 P / N | OLED SDA `U18` / SCL `U19` | Libre (`V16`) / DS18B20 `W16` |
| 4 P / N | Potenciómetro SDA `W18` / SCL `W19` | Trigger `V12` / Echo `W13` |

El XDC conserva líneas de puertos de versiones anteriores (`Temperatura`, `HECHO`, `trigger`, `sw_0`). Esos puertos ya no existen en el diseño, así que Vivado ignora esas líneas con un aviso.

[Proyecto](../README.md) · [Catálogo de IP](IPS/README.md)
