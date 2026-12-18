# Processing System 7 · Zynq

La instancia `processing_system7_0` alberga el Cortex-A9 que ejecuta la aplicación de Vitis en el dominio `standalone_ps7_cortexa9_0`. El firmware usa el mapa de direcciones que exportan Vivado y `xparameters.h`. La UART del PS sirve para la salida CSV y para el teclado.

| Puerto | Uso |
|---|---|
| `M_AXI_GP0` | Maestro AXI hacia `axi_smc/S00_AXI` |
| `M_AXI_GP0_ACLK`, `FCLK_CLK0` | Reloj del acceso AXI y reloj de 100 MHz distribuido en la PL |
| `FCLK_RESET0_N` | Reset del PS hacia el bloque de reset |
| `DDR`, `FIXED_IO` | Interfaces dedicadas del Zynq en la PYNQ-Z2 |

[Catálogo](../README.md)
