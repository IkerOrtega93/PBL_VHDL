# PBL DASD · Control de velocidad de un motor DC

El proyecto utiliza una PYNQ-Z2 para controlar un motor DC y observar su funcionamiento desde la placa. Permite fijar el ciclo de trabajo manualmente o regular la velocidad con un PI implementado en la lógica programable. La OLED sirve para elegir el modo y el ajuste del PI y para consultar las medidas, la calidad de la respuesta al escalón y las gráficas. El estado libre incluye un Tetris que se maneja con el potenciómetro.

## En qué consta

| Elemento | Función en el montaje |
| --- | --- |
| PYNQ-Z2 | El Cortex-A9 ejecuta la aplicación C. La lógica programable filtra las entradas, gestiona el menú, ejecuta el regulador PI y genera las salidas PWM. |
| Motor DC, sensor Hall y driver | El sensor Hall mide la velocidad y el sentido. El driver aplica potencia al motor según el PWM y el sentido ordenados. |
| OLED, botones e interruptores | Permiten configurar el modo y el PI y consultar el estado, las medidas y las gráficas. |
| DS18B20 e INA219 | Miden la temperatura y la corriente del motor. El primer LED RGB indica la temperatura y la temperatura alta detiene el motor. |
| HC-SR04 y potenciómetro | En A3 la distancia fija la consigna. En el estado libre, el potenciómetro o la distancia mandan sobre el motor y el potenciómetro mueve las piezas del Tetris. |
| Segundo LED RGB | Indica si la velocidad está regulada, en transitorio o fuera de regulación. |

El firmware lee el estado del selector de modos y calcula la consigna según el modo. En automático, el PI compara esa consigna con las RPM del Hall y ajusta el duty. En Manual se aplica el duty elegido con los botones. El programa repite cada 100 ms la lectura de las medidas, el menú, la seguridad por temperatura, la consigna, los LED y la OLED.

## Modos de funcionamiento

| Modo | Qué hace |
| --- | --- |
| STOP | Deshabilita la salida del motor y deja el regulador en reset. |
| Manual | Aplica el duty configurado, de 0 a 100 %. En `11` los botones `+` y `−` lo cambian en pasos del 10 %. |
| A1 consigna | Regula a la consigna configurada con los botones, hasta 100 RPM. En `11` los botones la cambian en pasos de 5 RPM. |
| A2 temperatura | Convierte la temperatura en consigna, como un ventilador. A 20 °C o menos pide 0 RPM, entre 20 y 35 °C aumenta linealmente y a partir de 35 °C pide 100 RPM. |
| A3 ultrasonidos | Convierte la distancia en consigna. A 5 cm o menos pide 0 RPM, entre 5 y 50 cm aumenta linealmente y a partir de 50 cm pide 100 RPM. |

| Ajuste PI | Kp | Ki |
| --- | ---: | ---: |
| Óptima | 1,5425 | 6,2824 |
| Subamortiguada | 2,4134 | 18,4363 |
| Sobreamortiguada | 0,7794 | 2,1376 |
| Custom | Editable de 0,1 en 0,1 | Editable de 1 en 1 |

Los tres primeros ajustes se diseñaron en Matlab y están guardados en Q16.16 en `libreria.h`.

## Uso desde la placa

1. Pon `SW1 SW0` en `00` para configurar la aplicación. Usa `+` y `−` para resaltar el modo y `REG` para confirmarlo. Pulsa `VIS` para ver el duty y la consigna. En esa página, `REG` alterna entre los dos parámetros y `+` y `−` ajustan el seleccionado.
2. Pon los interruptores en `10` para configurar el PI. Resalta un ajuste con `+` o `−` y confírmalo con `REG`. Pulsa `VIS` para entrar en la edición de `Custom`. Allí `REG` alterna entre Kp y Ki, y `+` y `−` cambian el parámetro.
3. Pon los interruptores en `11` para ejecutar el modo confirmado. Al entrar, el motor parte de 0 RPM para que la respuesta al escalón empiece desde parado. `VIS` recorre cuatro pantallas: valores, PI con los indicadores del escalón, velocímetro con la curva del escalón y gráfica de consigna, velocidad y corriente.
4. Pon los interruptores en `01` para entrar en el estado libre. Cada botón pasa a la siguiente pantalla: Tetris, potenciómetro → RPM, potenciómetro → duty, distancia → RPM y distancia → duty.

## LED de estado

| LED | Color | Significado |
| --- | --- | --- |
| RGB 1 (LD5) | Azul, verde o amarillo | Temperatura por debajo de 25 °C, entre 25 y 30 °C o entre 30 y 35 °C. |
| RGB 1 (LD5) | Rojo parpadeando | 35 °C o más. El motor se detiene hasta que la temperatura baja de 32 °C. |
| RGB 1 (LD5) | Morado parpadeando | El DS18B20 no responde. |
| RGB 2 (LD4) | Verde | Velocidad dentro de la banda durante al menos 1 s. La banda es el mayor de 1 RPM y el 3 % de la consigna. |
| RGB 2 (LD4) | Amarillo | Transitorio: menos de 6 s desde el último cambio de consigna. |
| RGB 2 (LD4) | Rojo | Fuera de regulación una vez pasado el transitorio. |
| RGB 2 (LD4) | Apagado | Motor parado. |

## Terminal serie

La aplicación escribe cada 0,5 s una línea CSV con `t_ms;estado;vis;modo;consigna;rpm;duty;error;T;I_mA;dist_cm`. Desde el teclado, `p` alterna paro y marcha y `r` rearma tras un paro por temperatura. En el Tetris, `v` cambia de pantalla, `x` gira la pieza, `-` la baja, `+` la deja caer y `n` empieza una partida nueva.

## Archivos de referencia

| Archivo o carpeta | Contenido |
| --- | --- |
| [app_PBL_VHDL_V14](../Vitis/app_PBL_VHDL_V14/) | Aplicación C que se compila y ejecuta desde Vitis. |
| [PLAT_PBL_V11](../Vitis/PLAT_PBL_V11/) | Plataforma de Vitis que aporta el dominio para el Cortex-A9 y los archivos de soporte de la aplicación. |
| [XSA_PBL_V11.xsa](../XSA_PBL_V11.xsa) | Exportación del diseño de hardware para Vitis. |
| [Enunciado](../enunciado.pdf) y [diagrama de bloques](../dise%C3%B1o.pdf) | Requisitos de la práctica y esquema del diseño. |
| [Puertos y pines](README_puertos_y_pines.md) | Conexiones de la PYNQ-Z2, sensores y actuadores. |
| [Aplicación C de Vitis](README_Vitis.md) | Archivos de la aplicación y descripción de cada función. |
| [Catálogo de IP](IPS/README.md) | Inventario, puertos, registros y uso de cada IP. |
