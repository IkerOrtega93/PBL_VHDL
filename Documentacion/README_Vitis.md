# Aplicación C de Vitis

El firmware de [app_PBL_VHDL_V14](../Vitis/app_PBL_VHDL_V14/src/) se ejecuta en el Cortex-A9 de la PYNQ-Z2. Lee el estado del selector de modos y las medidas, calcula la consigna de cada modo, configura el regulador PI, actualiza los dos LED RGB y dibuja la OLED.

| Archivo | Contenido |
| --- | --- |
| [libreria.h](../Vitis/app_PBL_VHDL_V14/src/libreria.h) | Includes, direcciones y offsets de las IP, parámetros ajustables, variables compartidas (`extern`) y declaraciones. |
| [main_menu_oled.c](../Vitis/app_PBL_VHDL_V14/src/main_menu_oled.c) | Variables globales, funciones que se usan desde varios sitios (I²C, motor, PI, RGB, menú, framebuffer) y `main`. |
| [libreria.c](../Vitis/app_PBL_VHDL_V14/src/libreria.c) | Funciones que se usan una sola vez: pantallas, consigna de cada modo, indicadores del escalón, LED de estado, teclado y Tetris. |
| `oled96.c`, `oled96.h`, `fonts.c` | Biblioteca de la OLED. [Ficha](IPS/oled/README.md) |

## libreria.h

| Elemento | Uso |
| --- | --- |
| `ADDRESS_*`, `*_REG_PI`, `SEL_*` | Direcciones base de `xparameters.h` y offsets de cada IP. |
| `FREQ_PWM_MOTOR`, `DIRECCION_MOTOR` | PWM del motor a 500 Hz y sentido de giro. |
| `SP_MAX` | Límite de consigna de 100 RPM en todos los modos. |
| `T_A2_MIN`, `T_A2_MAX`, `D_A3_MIN`, `D_A3_MAX` | Rangos de A2 (20–35 °C) y A3 (5–50 cm). |
| `T_AZUL`, `T_VERDE`, `T_PARO`, `T_HISTERESIS` | Umbrales del LED de temperatura y del paro a 35 °C con rearme por debajo de 32 °C. |
| `BANDA_REG_RPM`, `BANDA_REG_PCT`, `T_TRANSITORIO_MS`, `T_ESTABLE_MS` | Criterios del LED de regulación. |
| `PERIODO_MS`, `REFRESCO_TEXTO`, `GRAF_CADA` | Bucle de 100 ms, texto cada 0,5 s y una columna de gráfica cada 200 ms. |
| `PI_OPTIMO_*`, `PI_SUBAMORT_*`, `PI_SOBREAMORT_*` | Ganancias de Matlab en Q16.16. |
| `KP_ESCALA`, `KI_ESCALA` | Conversión de los valores crudos del selector: Kp = crudo × 0,1 y Ki = crudo × 1. |

## main_menu_oled.c

| Función | Qué hace |
| --- | --- |
| `main` | Inicializa la OLED, los filtros Hall con una ventana de 100 µs, el Hall, los seis canales RGB (con una prueba rojo-verde-azul), el HC-SR04, el potenciómetro, el INA219, el motor, el PI y el selector. Después ejecuta el bucle cada 100 ms. |
| `motor_arrancar` | Reinicia el motor, fija sentido y frecuencia, reinicia el PI, carga Kp, Ki y la consigna y lo habilita. |
| `pi_aplicar` | Carga en el PI las ganancias del ajuste elegido, de la tabla de Matlab o de `Custom`. |
| `pi_consigna` | Escribe la consigna en Q16.16 (`rpm × 65536`). |
| `sel_leer` | Lee estado, pantalla, cursor, modo, ajuste PI, consigna, duty, Kp y Ki del selector. Mantiene cursores propios para que la opción resaltada sea siempre la que se guarda con `REG` y aplica los cambios con límites. |
| `iic_tx_seguro`, `iic_rx_seguro` | Transferencias I²C con tiempo máximo, para que un dispositivo que no responde no bloquee el bucle. |
| `ina219_escribir`, `ina219_leer` | Acceso a los registros del INA219. |
| `rgb_iniciar`, `rgb_color`, `rgb2_color` | Configuran los canales RGB a 1 kHz y fijan el color de cada LED. |
| `fb_*` | Framebuffer de 128 × 64. Dibuja texto, líneas, iconos y marcos, y `fb_enviar` manda a la OLED solo las páginas que cambian. |

El bucle sigue siete pasos:

1. Lee las RPM medias del Hall, el duty real, la temperatura, la corriente, la distancia y el potenciómetro.
2. Lee el teclado y el selector.
3. Comprueba la temperatura.
4. Calcula la consigna del modo.
5. Actualiza los indicadores del escalón y los LED.
6. Dibuja la OLED.
7. Escribe la línea CSV.

Al entrar en `11`, el bucle mantiene la consigna a 0 hasta que el motor baja de 1 RPM, con un máximo de 5 s, para que el escalón empiece desde parado. Con consigna 0, el PI se mantiene en reset para vaciar el integral.

## libreria.c

| Función | Qué hace |
| --- | --- |
| `consigna_modo` | Devuelve la consigna de cada modo. En Manual convierte el duty en consigna (`duty × SP_MAX / 100`). En A1 usa la consigna fija, en A2 la temperatura y en A3 la distancia. |
| `ctrl01_consigna`, `duty_pedido` | Calculan la orden de las pantallas de control del estado libre a partir del potenciómetro o de la distancia. |
| `motor_parar` | Pone la consigna a 0, deshabilita y reinicia el PI y reinicia el motor. |
| `rgb_por_temperatura` | Colorea el LED RGB 1 según la temperatura. |
| `estado_regulacion` | Decide el color del LED RGB 2: regulado, en transitorio, fuera de regulación o parado. |
| `escalon_nuevo`, `escalon_actualizar` | Miden la sobreoscilación, el tiempo de establecimiento y el error permanente de cada escalón de consigna. |
| `captura_nueva`, `captura_meter`, `dibujar_escalon` | Guardan hasta 64 muestras de la respuesta al escalón y la dibujan en la pantalla del velocímetro. |
| `historico_meter`, `pantalla_grafica` | Guardan y dibujan la consigna o el duty pedido, la velocidad o el duty real y la corriente. |
| `pantalla_*` | Dibujan cada pantalla del menú: `modo_sel`, `modo_conf`, `pi_sel`, `pi_conf`, `valores`, `pi_run`, `mod_sp`, `control01`, `paro_temp` y `tetris`. `pantalla_dibujar` elige la que toca según el estado y la pantalla. |
| `pot_buscar`, `pot_leer` | Configuran y leen el ADC121 del potenciómetro en la dirección `0x50`. |
| `leer_teclado` | Atiende las teclas de la UART sin bloquear el bucle. |
| `tt_*` | Tetris: piezas, colisiones, líneas, niveles y el gesto de giro con el potenciómetro (unos 20° hacia un lado y vuelta en menos de 1 s). |

[Catálogo de IP](IPS/README.md) · [Proyecto](README_Proyecto.md)
