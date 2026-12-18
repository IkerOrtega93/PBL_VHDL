# AXI IIC · Controladores I²C de Xilinx

El diseño usa tres instancias de `axi_iic` 2.1. El firmware las maneja con las funciones de bajo nivel de `xiic_l.h` y con `iic_tx_seguro` e `iic_rx_seguro`, que añaden un tiempo máximo de 5 ms (`IIC_TIMEOUT_US`).

| Instancia | Base AXI | Puerto externo | Dispositivo | Dirección |
|---|---|---|---|---|
| `axi_iic_0` | `0x41600000` | `IIC_INA` | INA219, corriente del motor | `0x40` |
| `axi_iic_1` | `0x41610000` | `IIC_OLED` | OLED SSD1306 de 128 × 64 | `0x3C` |
| `axi_iic_2` | `0x41620000` | `Potenciometro` | ADC121 del potenciómetro | `0x50` |

El INA219 se calibra con `0x2000` y se configura con `0x07FF`. El firmware convierte el registro de corriente con `I(mA) = valor × 0,05`. El potenciómetro se lee como fracción de 0 a 1 respecto a `POT_MAX_ADC121 = 2048` y se suaviza con un filtro de primer orden.

[Catálogo](../README.md)
