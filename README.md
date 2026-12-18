# PBL DASD · Grupo 5 · Regulación de un motor DC con PYNQ-Z2

El proyecto usa una PYNQ-Z2 para regular la velocidad de un motor DC y mostrar su estado en una pantalla OLED. El sensor Hall mide las revoluciones por minuto (RPM). El regulador PI, implementado en la lógica programable, compara las RPM medidas con la consigna y calcula el ciclo de trabajo del PWM que llega al driver del motor.

La lógica de la FPGA filtra las señales Hall y los botones, gestiona el menú con el selector de modos y genera el PWM del motor y de los dos LED RGB. Además, mide la temperatura con el DS18B20 y la distancia con el HC-SR04. La aplicación de Vitis se ejecuta en el Cortex-A9 del Zynq y se comunica con las IP por AXI. Lee la corriente del motor con el INA219 y el potenciómetro por I²C, y dibuja en la OLED los menús, las medidas, la respuesta al escalón y las gráficas. Un LED RGB indica la temperatura y el otro, el estado de la regulación.

El diseño integra **21 periféricos AXI** y **3 bloques de infraestructura**. Los periféricos incluyen seis filtros, seis canales RGB y tres controladores I²C. [Catálogo de IP](Documentacion/IPS/README.md)

## Cómo se usa

1. Pon los interruptores `SW1 SW0` en `00` para configurar la aplicación. En la primera pantalla, usa `+` y `−` para elegir el modo y `REG` para guardarlo. Pulsa `VIS` para pasar a la pantalla de duty y consigna, y ajusta los valores con `+` y `−`.
2. Pon `SW1 SW0` en `10` para configurar el PI. Elige uno de los tres ajustes diseñados en Matlab o el ajuste `Custom` y confírmalo con `REG`. Pulsa `VIS` para editar Kp y Ki del ajuste `Custom`.
3. Pon `SW1 SW0` en `11` para ejecutar el modo guardado. `VIS` recorre las pantallas de valores, PI, velocímetro con respuesta al escalón y gráfica. En A1, `+` y `−` cambian la consigna en pasos de 5 RPM. En Manual, cambian el duty en pasos del 10 %.
4. Pon `SW1 SW0` en `01` para entrar en modo libre. Cada pulsación pasa a la siguiente pantalla: Tetris, potenciómetro → RPM, potenciómetro → duty, distancia → RPM y distancia → duty.

| Modo | Comportamiento implementado |
| --- | --- |
| STOP | Detiene el motor y deja el PI en reset. |
| Manual | Aplica el duty configurado con los botones, de 0 a 100 %. |
| A1 consigna | Regula a la consigna de RPM fijada con los botones, con un límite de 100 RPM. |
| A2 temperatura | Convierte la temperatura en consigna: 20 °C → 0 RPM y 35 °C → 100 RPM, de forma lineal. |
| A3 ultrasonidos | Convierte la distancia del HC-SR04 en consigna: 5 cm → 0 RPM y 50 cm → 100 RPM. |

Si la temperatura llega a 35 °C, el firmware para el motor y la OLED muestra un aviso. El motor vuelve a arrancar solo cuando la temperatura baja de 32 °C. [Diagrama de bloques](dise%C3%B1o.pdf) · [Puertos y pines](Documentacion/README_puertos_y_pines.md)

## Archivos del PBL

| Ruta | Contenido |
| --- | --- |
| [`IPS/`](IPS/) | IP propias del diseño final y biblioteca de la OLED. |
| [`Vitis/app_PBL_VHDL_V14/`](Vitis/app_PBL_VHDL_V14/) | Aplicación. `src/main_menu_oled.c` contiene las variables compartidas, las funciones comunes y el bucle principal. `src/libreria.c` contiene las pantallas, el Tetris y los indicadores. `src/libreria.h` reúne direcciones, parámetros y declaraciones. |
| [`Vitis/PLAT_PBL_V11/`](Vitis/PLAT_PBL_V11/) | Plataforma Vitis con el dominio `standalone_ps7_cortexa9_0` y la exportación de hardware `hw/XSA_PBL_V11.xsa`. |
| [Catálogo de IP](Documentacion/IPS/README.md) | Fichas de función, puertos, registros y uso. |
| [Guía del proyecto](Documentacion/README_Proyecto.md) y [guía de Vitis](Documentacion/README_Vitis.md) | Uso desde la placa y descripción de los módulos del firmware. |
| [Regulador PI](Documentacion/REGULADOR/README.md) | Interfaz AXI, ajustes y funcionamiento del regulador. |
| [Enunciado](enunciado.pdf) y [diagrama de bloques](dise%C3%B1o.pdf) | Referencias de la práctica y del diseño en Vivado. |
| [`entrega/`](entrega/) | Documentos de la entrega. |

El XSA se exportó con Vivado 2025.2. Abre o importa `PLAT_PBL_V11` y `app_PBL_VHDL_V14` en Vitis. Si la plataforma solicita el hardware, selecciona el XSA de la raíz. Compila primero la plataforma y después la aplicación para el dominio `standalone_ps7_cortexa9_0`. Ejecuta la aplicación en la PYNQ-Z2 mediante JTAG. [Exportación de hardware](XSA_PBL_V11.xsa)
