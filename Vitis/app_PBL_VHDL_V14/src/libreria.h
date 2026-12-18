/*
 * libreria.h  -  todo lo que comparten main_menu_oled.c y libreria.c:
 *   includes, direcciones de las IPs, parametros, variables (extern) y declaraciones de las funciones
 */
#ifndef LIBRERIA_H
#define LIBRERIA_H

#include <stdio.h>
#include <string.h>
#include "platform.h"
#include "xil_printf.h"
#include "xil_io.h"
#include "xparameters.h"
#include "sleep.h"
#include "xiic_l.h"
#include "xuartps_hw.h"
#include "oled96.h"
#include "MY_IP_DC_DIV.h"
#include "MY_IP_HALL_2_DIV.h"
#include "MY_IP_PI_REG_G5.h"
#include "MY_IP_RGB.h"
#include "my_ip_distancia.h"
#include "my_ip_temperatura.h"
#include "MY_IP_MOD_SELECT_2.h"

/* ===================== DIRECCIONES Y REGISTROS ===================== */

// MOTOR DC (duty llega por pin desde el PI)
#define ADDRESS_DC        XPAR_MY_IP_DC_DIV_0_BASEADDR
#define RESET_DC          MY_IP_DC_DIV_S00_AXI_SLV_REG0_OFFSET
#define DIR_DC            MY_IP_DC_DIV_S00_AXI_SLV_REG1_OFFSET
#define DUTY_DC           MY_IP_DC_DIV_S00_AXI_SLV_REG2_OFFSET   // R: duty que pone el PI
#define FREQ_DC           MY_IP_DC_DIV_S00_AXI_SLV_REG3_OFFSET

// FILTROS de las señales hall (IP MY_IP_FILTRO_REBOTES: reg0 reset, reg1 ventana us)
#define ADDRESS_FILTRO_AZUL  XPAR_MY_IP_FILTRO_AZUL_BASEADDR
#define ADDRESS_FILTRO_VERDE XPAR_MY_IP_FILTRO_VERDE_BASEADDR
#define RESET_FILTRO      0x0
#define VENTANA_FILTRO    0x4
#define VENTANA_HALL_US   100

// HALL
#define ADDRESS_RPM       XPAR_MY_IP_HALL_2_DIV_0_BASEADDR
#define RESET_RPM         MY_IP_HALL_2_DIV_S00_AXI_SLV_REG0_OFFSET
#define RPM_MEDIA_RPM     MY_IP_HALL_2_DIV_S00_AXI_SLV_REG1_OFFSET

// REGULADOR PI (MY_IP_PI_REG_G5) - valores en Q16.16 (x65536)
#define ADDRESS_REG_PI    XPAR_MY_IP_PI_REG_G5_0_BASEADDR
#define RESET_REG_PI      MY_IP_PI_REG_G5_S00_AXI_SLV_REG0_OFFSET
#define ENABLE_REG_PI     MY_IP_PI_REG_G5_S00_AXI_SLV_REG1_OFFSET
#define CONSIGNA_REG_PI   MY_IP_PI_REG_G5_S00_AXI_SLV_REG2_OFFSET
#define KP_REG_PI         MY_IP_PI_REG_G5_S00_AXI_SLV_REG3_OFFSET
#define KI_REG_PI         MY_IP_PI_REG_G5_S00_AXI_SLV_REG4_OFFSET

// RGB (una IP por color)
#define ADDRESS_ROJO      XPAR_MY_IP_RGB_ROJO_BASEADDR
#define ADDRESS_VERDE     XPAR_MY_IP_RGB_VERDE_BASEADDR
#define ADDRESS_AZUL      XPAR_MY_IP_RGB_AZUL_BASEADDR
#define RESET_RGB         MY_IP_RGB_S00_AXI_SLV_REG0_OFFSET
#define FREQ_CLOCK_RGB    MY_IP_RGB_S00_AXI_SLV_REG1_OFFSET
#define FREQ_PWM_RGB      MY_IP_RGB_S00_AXI_SLV_REG2_OFFSET
#define DUTY_RGB          MY_IP_RGB_S00_AXI_SLV_REG3_OFFSET

// TEMPERATURA DS18B20 (IP my_ip_temperatura: entero en reg0, decimal en reg1)
#define ADDRESS_TEMP      XPAR_MY_IP_TEMPERATURA_0_BASEADDR
#define TEMP_ENTERO       MY_IP_TEMPERATURA_S00_AXI_SLV_REG0_OFFSET   // reg0
#define TEMP_DECIMAL      MY_IP_TEMPERATURA_S00_AXI_SLV_REG1_OFFSET   // reg1

// DISTANCIA HC-SR04
#define ADDRESS_DIST      XPAR_MY_IP_DISTANCIA_0_BASEADDR
#define RESET_DIST        MY_IP_DISTANCIA_S00_AXI_SLV_REG0_OFFSET
#define ECHO_DIST         MY_IP_DISTANCIA_S00_AXI_SLV_REG1_OFFSET

// IIC: INA219 en IIC_0 (0x41600000, puerto IIC_INA), OLED en IIC_1 (0x41610000, puerto IIC_OLED)
#define IIC_BASE_ADDRESS  XPAR_AXI_IIC_1_BASEADDR   // OLED   en 0x41610000
// OJO: oled96.c tiene la direccion del IIC ESCRITA DENTRO: debe ser 0x41610000.
#define ADDRESS_IIC       XPAR_AXI_IIC_0_BASEADDR   // INA219 en 0x41600000
#define ADDRESS_OLED      0x3C
#define ADDRESS_INA219    0x40

// POTENCIOMETRO por I2C (tercer AXI IIC, pines W19/W18)
// >>> Comprueba el nombre en tu xparameters.h (busca "IIC_2" o "AXI_IIC") <<<
#define ADDRESS_POT_IIC   XPAR_AXI_IIC_2_BASEADDR

// SEGUNDO LED RGB (estado de la regulacion)
// >>> Comprueba estos 3 nombres en tu xparameters.h (busca "RGB") <<<
#define ADDRESS_ROJO_2    XPAR_MY_IP_RGB_ROJO_2_BASEADDR
#define ADDRESS_VERDE_2   XPAR_MY_IP_RGB_VERDE_2_BASEADDR
#define ADDRESS_AZUL_2    XPAR_MY_IP_RGB_AZUL_2_BASEADDR
#define INA219_REG_CONFIG        (0x00)
#define INA219_REG_CURRENT       (0x04)
#define INA219_REG_CALIBRATION   (0x05)

// UART (teclado sin bloquear)
#define UART_BASE         XPAR_XUARTPS_0_BASEADDR

// MENU: IP MY_IP_MOD_SELECT_2 (lee switches y botones; registros segun su S00_AXI.vhd)
// >>> Si da error, busca MOD_SELECT en xparameters.h y pon el nombre que acabe en _BASEADDR <<<
#define ADDRESS_SEL       XPAR_MY_IP_MOD_SELECT_2_0_BASEADDR
#define SEL_INICIO        0x00    // W  bit0 = inicio (se da un pulso al arrancar)
#define SEL_ESTADO        0x04    // R  00 APP, 01 TETRIS, 10 PI, 11 RUN
#define SEL_OPCION        0x08    // R  cursor en las pantallas _sel
#define SEL_MODO          0x0C    // R  modo confirmado (0 STOP .. 4 A3)
#define SEL_PI            0x10    // R  ajuste PI confirmado (0 Optima .. 3 Custom)
#define SEL_VIS           0x14    // R  pantalla dentro del estado
#define SEL_CONSIGNA      0x18    // R  consigna (rpm)
#define SEL_DUTY          0x1C    // R  duty manual (%)
#define SEL_KP            0x20    // R  Kp custom (en crudo)
#define SEL_KI            0x24    // R  Ki custom (en crudo)

// Escala de Kp/Ki que da la IP (cada + suma 1 en crudo). Ajustalo cuando sepas la escala real.
#define KP_ESCALA         0.1f    // crudo 16 -> Kp 1.6
#define KI_ESCALA         1.0f    // crudo 35 -> Ki 35
#define SP_PASO_RUN       5       // rpm que sube/baja cada -/+ en el estado 11 RUN
#define DUTY_PASO_RUN     10      // % que sube/baja cada -/+ en el estado 11 RUN (modo Manual)
#define KP_KI_MAX_CRUDO   1000    // tope de Kp/Ki custom (en crudo)

/* ===================== PARÁMETROS QUE SE PUEDEN TOCAR ===================== */

#define FREQ_PWM_MOTOR    500
#define DIRECCION_MOTOR   1

#define SP_MAX            100     // rpm maximas de consigna (todos los modos): 0..100

// Modo Manual: el duty del motor llega del PI por cable (no se puede escribir directo),
// asi que el duty manual se pasa a consigna:  consigna = duty% * SP_MAX / 100
// Modo A2 (temperatura): T_A2_MIN -> 0 rpm ... T_A2_MAX -> SP_MAX (como un ventilador)
#define T_A2_MIN          20.0f
#define T_A2_MAX          35.0f
// Modo A3 (ultrasonidos): D_A3_MIN cm -> 0 rpm ... D_A3_MAX cm -> SP_MAX (mas cerca, mas lento)
#define D_A3_MIN          5.0f
#define D_A3_MAX          50.0f

// Potenciometro (ADC121 en el IIC_2): direccion I2C y lectura al maximo
#define POT_DIR           0x50
#define POT_MAX_ADC121    2048

// Estado de la regulacion (segundo LED RGB)
#define BANDA_REG_RPM     1.0f
#define BANDA_REG_PCT     0.03f
#define T_TRANSITORIO_MS  6000    // tiempo que se da para llegar a la consigna (los PI de Matlab son mas lentos)
#define T_ESTABLE_MS      1000
#define T_CERO_11_MS      5000    // al entrar en 11 RUN: tiempo maximo esperando a que se pare el motor

#define PERIODO_MS        100     // periodo del bucle
#define REFRESCO_TEXTO    5       // datos en pantalla y printf cada 5 periodos (0,5 s)

// Umbrales de temperatura (ºC) del RGB 1
#define T_AZUL            25.0f
#define T_VERDE           30.0f
#define T_PARO            35.0f   // >= 35 -> rojo y PARO
#define T_HISTERESIS      3.0f
#define BRILLO_RGB        30
#define PARAR_SI_SENSOR_MAL 0

// Grafica (pantalla RUN 3)
#define GRAF_ANCHO        128
#define GRAF_RPM_MAX      100.0f  // rpm del borde de arriba (= SP_MAX)
#define GRAF_I_MIN        0.0f    // mA del borde de abajo  (escala FIJA de la intensidad)
#define GRAF_I_MAX        250.0f  // mA del borde de arriba (0,25 A)
#define GRAF_CADA         2       // nueva columna cada 2 periodos (200 ms -> 25,6 s de ventana)
#define BANDA_ESTAB       0.02f

/* ===================== CONSTANTES DEL MENU ===================== */

enum { M_STOP, M_MAN, M_A1, M_A2, M_A3 };
#define PI_OPTIMO_KP       0x00018AE4   // Kp = 1.5425
#define PI_OPTIMO_KI       0x0006484C   // Ki = 6.2824
#define PI_SUBAMORT_KP     0x000269D2   // Kp = 2.4134
#define PI_SUBAMORT_KI     0x00126FB3   // Ki = 18.4363
#define PI_SOBREAMORT_KP   0x0000C784   // Kp = 0.7794
#define PI_SOBREAMORT_KI   0x0002233B   // Ki = 2.1376
#define N_VIS01 5
#define ctrl01_duty  (vis01 == 2 || vis01 == 4)     // pantallas que mandan duty
#define ctrl01_pot   (vis01 == 1 || vis01 == 2)     // pantallas que usan el potenciometro

/* ===================== CONSTANTES DE CADA PARTE (Tetris, graficas, I2C...) ===================== */

#define IIC_TIMEOUT_US    5000


// Grafica 11 v3
//   Si se manda RPM : consigna (rpm)      + velocidad (rpm)       + intensidad
//   Si se manda DUTY: duty pedido (%)     + duty real del motor (%) + intensidad
//   velocidad / duty real = continua (───), consigna / duty pedido = puntos (· · ·),
//   intensidad = guion-punto (─ · ─ ·) con escala fija GRAF_I_MIN..GRAF_I_MAX
//   izquierda: leyenda    derecha: valor actual de cada linea, a la altura de su linea
#define GX0   25      // primera columna de la grafica

#define GX1   100     // ultima columna de la grafica

#define GY0   10      // fila de arriba

#define GY1   62      // fila de abajo


/* ===================== RESPUESTA AL ESCALON (pantalla del velocimetro, 11 v2) =====================
 * Cada vez que cambia la consigna se guardan las rpm desde ese momento hasta que se estabilizan
 * (T_ESTABLE_MS dentro de la banda del LED verde). Despues la grafica se queda congelada hasta el
 * siguiente cambio. Si tarda mas de lo que cabe, se guarda una muestra de cada 2 (y luego de cada 4). */
#define CAP_N   64                       // muestras que caben (64 x 100 ms = 6,4 s)

// Potenciometro = mover la pieza. sel = girar, - = bajar rapido, + = caer del todo, vis = nueva partida.
// Al salir del estado 01 la partida se queda en pausa.

#define TT_W            10

#define TT_H            20

#define TT_CEL          3

#define TT_X0           2

#define TT_Y0           2

#define TT_POT_INVERTIR 0       // 1 si la pieza va al reves que el potenciometro

#define TT_LINEAS_NIVEL 1       // cada linea sube un nivel (cae mas rapido)

#define TT_CAIDA_MS     600     // ms que tarda en bajar una fila en el nivel 0

#define TT_CAIDA_PASO   50      // ms menos por cada nivel (cae un poco mas rapido)

#define TT_CAIDA_MIN    100     // lo mas rapido que puede caer

#define TT_GO_MS        8000    // tiempo que se ve el GAME OVER antes de empezar otra partida

// Girar con el potenciometro: unos 20 grados hacia un lado y otros 20 de vuelta, en menos de 1 s
//   derecha y vuelta -> gira a la derecha (horario)    izquierda y vuelta -> gira a la izquierda
//   el resto del tiempo la pieza sigue al pot como siempre
#define TT_GIRO_ANGULO  0.07f   // 20 grados de unos 300 del pot = 7 % del recorrido

#define TT_GIRO_VENTANA 10      // todo el gesto en menos de 10 ciclos (1 s)

/* ===================== VARIABLES (se definen en main_menu_oled.c) ===================== */

extern int estado;
extern int vis;
extern int opcion;
extern int cur_modo;
extern int cur_pi;
extern const char * MODO_NOM[5];
extern int modo;
extern int duty_man;
extern int sp_fija;
extern u32 kp_crudo, ki_crudo;
extern const char * PI_NOM[4];
extern const u32 PI_KP_Q16[3];
extern const u32 PI_KI_Q16[3];
extern int pi_sel;
extern float kp_custom, ki_custom;
extern float kp, ki;
extern int consigna;
extern int pot_tipo;
extern u8 pot_dir;
extern float pot_filtrado;
extern float pot_crudo;
extern int estado_reg;
extern int paro_temp;
extern int paro_manual;
extern int motor_en_marcha;
extern int oled_ok;
extern int ina_ok;
extern int temp_ok;
extern float h_sp[GRAF_ANCHO], h_rpm[GRAF_ANCHO], h_i[GRAF_ANCHO], h_duty[GRAF_ANCHO], h_dmed[GRAF_ANCHO];
extern u32 h_total;
extern int h_n;
extern int esc_sp_ini, esc_sp_fin;
extern int esc_t0;
extern float esc_pico;
extern int esc_ult_fuera;
extern float esc_suma_e;
extern int esc_n_e;
extern float ind_mp, ind_ess;
extern int ind_ts, ind_valido;
extern int p_nueva, p_sel, p_menos, p_mas;
extern int campo_conf;
extern int campo_pi;
extern int vis01;
extern unsigned char ucSmallFont[];
extern u8 fb[8][GRAF_ANCHO];
extern u8 fb_ant[8][GRAF_ANCHO];
extern const u8 ICO_APP[8];
extern const u8 ICO_PI[8];
extern const u8 ICO_RUN[8];
extern const u8 ICO_POT[8];
extern const u8 ICO_DIST[8];
extern const u8 ICO_OK[8];
extern const u8 ICO_ONDA[8];
extern const u8 ICO_AVISO[8];
extern const u8 ICO_STOP[8];
extern const u8 ICO_TERM[8];
extern int oled_fallos;
extern u8 fb_valida[8];
extern float o_rpm, o_err, o_temp, o_i, o_dist;
extern int o_sp, o_duty;
extern const char *PI_CORTO[4];
extern float cap[CAP_N];
extern int cap_n, cap_paso, cap_cuenta, cap_dentro, cap_fin;
extern int cap_ini, cap_obj;
extern const u16 tt_piezas[7][4];
extern u8 tt_tab[TT_H][TT_W];
extern int tt_p, tt_rot, tt_x, tt_y, tt_sig;
extern int tt_puntos, tt_lineas, tt_nivel, tt_fin, tt_cuenta;
extern int tt_ms_fin;
extern int tt_record;
extern u32 tt_semilla;

/* ===================== FUNCIONES DEL BLOQUE PRINCIPAL (main_menu_oled.c) ===================== */

int iic_tx_seguro(u32 b, u8 dir, u8 *d, int n);
int iic_rx_seguro(u32 b, u8 dir, u8 reg, u8 *d, int n);
void ina219_escribir(u8 reg, u16 valor);
u16 ina219_leer(u8 reg);
void rgb_iniciar(u32 base);
void rgb_color(int r, int g, int b);
void pi_consigna(int rpm);
void motor_arrancar(void);
void pi_aplicar(void);
float mapa(float v, float v0, float v1, float s1);
int ctrl01_activo(void);
float ctrl01_fraccion(float distancia_cm);
int manda_duty(void);
void rgb2_color(int r, int g, int b);
int sumar_limite(int v, int d, int lo, int hi);
void sel_leer(void);
void fb_borrar(void);
void fb_pixel(int x, int y);
void fb_texto(int col, int pag, const char *s);
void fb_pixel_xor(int x, int y);
void fb_linea_h(int x0, int x1, int y);
void fb_linea_v(int x, int y0, int y1);
void fb_linea(int x0, int y0, int x1, int y1);
void fb_marco(int x0, int y0, int x1, int y1);
void fb_invertir_zona(int x0, int y0, int x1, int y1);
void fb_texto_xy(int x, int y, const char *s);
void fb_texto_centro(int y, const char *s);
void fb_texto_der(int x_fin, int y, const char *s);
void fb_icono(int x, int y, const u8 *ico);
void fb_puntos(int n, int actual);
void fb_cabecera(const u8 *ico, const char *nombre, int n_pant, int actual, int con_reg);
void fb_enviar(void);
void fb_texto_grande(int x, int y, const char *s);
void fb_pie(const char *s);
void lista_opcion(int y, const char *txt, int cursor, int elegida);
void tarjeta(int y0, const char *etq, const char *num, const char *uni, int sel);
void fila_dato(int y, const char *etq, const char *val);
void fila_barra(int y, const char *etq, float f, const char *val);
float seno_g(float d);
float coseno_g(float d);
void gauge_punto(int cx, int cy, float r, float a, int *x, int *y);
void pantalla_arranque(int paso, int total, const char *txt);
float recortar(float v, float lo, float hi);
int recortar_y(int y);
int gy(float v, float max);
int punto_linea(int tipo, u32 n);
void leyenda_linea(int tipo, int y);
int tt_azar(void);
int tt_celda(int p, int rot, int r, int c);
int tt_choca(int p, int rot, int x, int y);
void tt_pieza_nueva(void);
void tt_nueva_partida(void);
int tt_intervalo(void);
void tt_fijar(void);
void tt_bloque(int px, int py);

/* ===================== FUNCIONES DE LA LIBRERIA (libreria.c): se usan una sola vez ===================== */

void pot_buscar(void);
float pot_leer(void);
void rgb_por_temperatura(float t, int parpadeo);
void motor_parar(void);
int ctrl01_consigna(float distancia_cm);
float duty_pedido(float distancia_cm);
int consigna_modo(float temperatura, float distancia_cm);
void escalon_nuevo(int sp_ant, int sp_nuevo, int ciclo, float rpm);
void escalon_actualizar(int ciclo, float rpm);
void estado_regulacion(int sp, float rpm, int ciclo, int ciclo_cambio, int en_marcha, int lazo_abierto);
void sel_iniciar(void);
int paso_ip(int nuevo, int ant);
void leer_teclado(float temperatura);
void fb_invertir(int pag);
const u8 *icono_regulacion(void);
int oled_pagina(int pag, u8 *datos);
void pantalla_modo_sel(void);
void pantalla_modo_conf(void);
void pantalla_pi_sel(void);
void pantalla_pi_conf(void);
void pantalla_valores(void);
void pantalla_pi_run(void);
void pantalla_mod_sp(void);
void pantalla_control01(float distancia_cm);
void pantalla_paro_temp(int parpadeo);
void pantalla_dibujar(void);
void historico_meter(float sp, float rpm, float corriente, float duty_pct, float duty_real);
int gy_rango(float v, float lo, float hi);
void pantalla_grafica(void);
void captura_nueva(int sp_ini, int sp_fin, float rpm);
void captura_meter(float rpm);
void dibujar_escalon(int x0, int y0, int x1, int y1);
int tt_objetivo(float pot);
void tt_girar(int dir);
int tt_gesto_giro(float p);
void tt_paso(float pot);
void pantalla_game_over(void);
void pantalla_tetris(float rpm, int sp);

#endif
