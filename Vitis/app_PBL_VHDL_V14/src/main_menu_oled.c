/*
 * main_menu_oled.c  -  PYNQ-Z2 (menu de 9 pantallas en la OLED): BLOQUE PRINCIPAL
 *   Aqui: variables, funciones que se usan en varios sitios y el main.
 *   libreria.c: las funciones que se usan una sola vez (pantallas, Tetris, indicadores...)
 *   libreria.h: includes, parametros y declaraciones que comparten los dos
 *
 *
 * El MENU lo lleva la IP MY_IP_MOD_SELECT_2 (switches + 4 botones en hardware).
 * El ARM lee de ella estado, pantalla, cursor, modo, ajuste PI, consigna, duty, Kp y Ki,
 * los aplica al motor/PI y dibuja la pantalla que toca.
 *
 * ESTADO (2 switches)                  PANTALLAS (boton vis)
 *   00 APP    configurar el modo       0 Modo_sel   1 Modo_conf
 *   01 TETRIS/CTRL                     0 Tetris  1 Pot->RPM  2 Pot->DUTY  3 Dist->RPM  4 Dist->DUTY
 *   10 PI     configurar el PI         0 PI_sel     1 PI_conf
 *   11 RUN    ver funcionamiento       0 Valores  1 PI  2 Mod SP (velocimetro + escalon)  3 Grafica
 *
 * BOTONES (los procesa la IP):  vis = pantalla,  -/+ = cursor o valor,  reg = confirmar / campo
 *   - el cursor de las listas solo pasa por las opciones y da la vuelta (ultimo -> primero)
 *   - consigna 0..SP_MAX (100 rpm) y duty 0..100 %: al tope se quedan y bajan a la primera
 *   - en 11 RUN: -/+ cambian la consigna (A1, de SP_PASO_RUN en SP_PASO_RUN) o el duty (Manual)
 * MODOS: 0 STOP, 1 Manual (duty), 2 A1 consigna, 3 A2 temperatura, 4 A3 ultrasonidos
 * PI:    0 Optima, 1 Subamortiguada, 2 Sobreamortiguada (presets Matlab), 3 Custom (Kp/Ki de PI_conf)
 *
 * ESTADO 01: cualquier boton = siguiente pantalla
 *            (Tetris -> Pot RPM -> Pot DUTY -> Dist RPM -> Dist DUTY)
 *   Tetris: potenciometro = mover; ~20 grados a un lado y vuelta en < 1 s = girar hacia ese lado.
 *           Teclado: v pantalla, x girar, - bajar, + caer, n nueva
 * TECLADO: p = paro / marcha   r = rearmar tras paro por temperatura
 */

#include "libreria.h"
#include "oled96.c"         // el driver de la OLED (en esta app Vitis no lo compila por su cuenta)

/* ===================== VARIABLES ===================== */

/* ===================== VARIABLES GLOBALES ===================== */

// Menu
int estado = 0;               // 0 = 00 APP, 1 = 01 TETRIS, 2 = 10 PI, 3 = 11 RUN
int vis = 0;                  // pantalla dentro del estado
int opcion = 0;               // cursor que da la IP (crudo, solo para ver si se ha pulsado - o +)
int cur_modo = 0;             // cursor PROPIO en MODO (0..4, da la vuelta)
int cur_pi   = 0;             // cursor PROPIO en PI   (0..3, da la vuelta)

// Configuracion
const char *MODO_NOM[5]   = { "STOP", "Manual", "A1 consigna", "A2 temperat.", "A3 ultrason." };
int modo     = M_STOP;
int duty_man = 0;             // % (modo Manual)   <- -/+ de la IP, guardado aqui con limite 0..100
int sp_fija  = 0;             // rpm (modo A1)     <- -/+ de la IP, guardado aqui con limite 0..SP_MAX
u32 kp_crudo = 0, ki_crudo = 0;

// Ajustes del PI
// === Presets de los 3 PIs disenados en Matlab (formato Q16.16, ya x65536) ===

// Orden de la IP: 0 Optima, 1 Subamortiguada, 2 Sobreamortiguada, 3 Custom
const char *PI_NOM[4] = { "Optima", "Subamortiguada", "Sobreamortiguada", "Custom" };
const u32 PI_KP_Q16[3] = { PI_OPTIMO_KP, PI_SUBAMORT_KP, PI_SOBREAMORT_KP };
const u32 PI_KI_Q16[3] = { PI_OPTIMO_KI, PI_SUBAMORT_KI, PI_SOBREAMORT_KI };
int   pi_sel = 0;
float kp_custom = 0.0f, ki_custom = 0.0f;
float kp = 0.0f, ki = 0.0f;   // las que tiene el PI ahora

int consigna = 0;
int pot_tipo  = 0;            // 2 = ADC121 (se pone en pot_buscar)
u8  pot_dir   = 0;
float pot_filtrado = 0.5f;
float pot_crudo = 0.5f;           // ultima lectura del pot sin filtrar (gesto de giro del Tetris)
int estado_reg = -1;
int paro_temp = 0;
int paro_manual = 0;
int motor_en_marcha = 0;
int oled_ok = 0;
int ina_ok = 0;
int temp_ok = 0;

// Historico para la grafica (columna 127 = la mas nueva)
float h_sp[GRAF_ANCHO], h_rpm[GRAF_ANCHO], h_i[GRAF_ANCHO], h_duty[GRAF_ANCHO], h_dmed[GRAF_ANCHO];
u32   h_total = 0;              // muestras metidas desde el arranque (para que la grafica se vea avanzar)
int   h_n = 0;

// Indicadores de calidad del escalon actual
int   esc_sp_ini = 0, esc_sp_fin = 0;
int   esc_t0 = 0;
float esc_pico = 0;
int   esc_ult_fuera = 0;
float esc_suma_e = 0; int esc_n_e = 0;
float ind_mp = 0, ind_ess = 0; int ind_ts = 0, ind_valido = 0;

// Ordenes de este periodo (teclado o cambios de la IP)
int p_nueva = 0, p_sel = 0, p_menos = 0, p_mas = 0;

// Campo marcado con '>' en las pantallas _conf (sigue al ultimo valor que cambia)
int campo_conf = 0;           // Modo_conf: 0 Duty, 1 Consigna
int campo_pi   = 0;           // PI_conf:   0 Kp,   1 Ki

// Estado 01: 0 Tetris, 1 Pot->RPM, 2 Pot->DUTY, 3 Distancia->RPM, 4 Distancia->DUTY
int vis01 = 0;

// Toda la pantalla se dibuja en fb[8 paginas][128] y se envian solo las paginas que cambian
// (no parpadea y va rapido).

u8 fb[8][GRAF_ANCHO];

u8 fb_ant[8][GRAF_ANCHO];

// Iconos 8x8 (cada byte es una fila, bit 7 = izquierda). Se dibujan en XOR para que
// se vean tambien encima de una barra invertida.
const u8 ICO_APP[8]   = { 0x18, 0x7E, 0x66, 0xC3, 0xC3, 0x66, 0x7E, 0x18 };   // engranaje

const u8 ICO_PI[8]    = { 0x44, 0xE4, 0xE4, 0x44, 0x4E, 0x4E, 0x44, 0x44 };   // deslizadores

const u8 ICO_RUN[8]   = { 0x80, 0xE0, 0xF8, 0xFE, 0xF8, 0xE0, 0x80, 0x00 };   // play

const u8 ICO_POT[8]   = { 0x3C, 0x42, 0x91, 0x89, 0x81, 0x42, 0x3C, 0x00 };   // mando giratorio

const u8 ICO_DIST[8]  = { 0x00, 0xFF, 0x81, 0xD5, 0xD5, 0x81, 0xFF, 0x00 };   // regla

const u8 ICO_OK[8]    = { 0x00, 0x01, 0x03, 0x86, 0xCC, 0x78, 0x30, 0x00 };   // check

const u8 ICO_ONDA[8]  = { 0x00, 0x00, 0x60, 0x91, 0x0A, 0x04, 0x00, 0x00 };   // ~ regulandose

const u8 ICO_AVISO[8] = { 0x18, 0x18, 0x18, 0x18, 0x18, 0x00, 0x18, 0x00 };   // !

const u8 ICO_STOP[8]  = { 0x00, 0x7E, 0x7E, 0x7E, 0x7E, 0x7E, 0x7E, 0x00 };   // cuadrado

const u8 ICO_TERM[8]  = { 0x30, 0x48, 0x48, 0x48, 0x78, 0xFC, 0xFC, 0x78 };   // termometro

int oled_fallos = 0;                // fallos seguidos de I2C con la OLED

u8  fb_valida[8];                   // 0 = esa pagina hay que volver a mandarla

/* ===================== LAS PANTALLAS DEL MENU (+ Tetris) ===================== */

// Datos que se ven (se actualizan cada REFRESCO_TEXTO para que no bailen)
float o_rpm = 0, o_err = 0, o_temp = 0, o_i = 0, o_dist = 0;

int   o_sp = 0, o_duty = 0;

const char *PI_CORTO[4] = { "Optima", "Subamort.", "Sobreamort.", "Custom" };

float cap[CAP_N];

int   cap_n = 0, cap_paso = 1, cap_cuenta = 0, cap_dentro = 0, cap_fin = 1;

int   cap_ini = 0, cap_obj = 0;

const u16 tt_piezas[7][4] = {
    {0x0F00, 0x2222, 0x00F0, 0x4444},   // I
    {0x44C0, 0x8E00, 0x6440, 0x0E20},   // J
    {0x4460, 0x0E80, 0xC440, 0x2E00},   // L
    {0xCC00, 0xCC00, 0xCC00, 0xCC00},   // O
    {0x06C0, 0x8C40, 0x6C00, 0x4620},   // S
    {0x0E40, 0x4C40, 0x4E00, 0x4640},   // T
    {0x0C60, 0x4C80, 0xC600, 0x2640}    // Z
};

u8  tt_tab[TT_H][TT_W];

int tt_p, tt_rot, tt_x, tt_y, tt_sig;

int tt_puntos, tt_lineas, tt_nivel, tt_fin, tt_cuenta;

int tt_ms_fin = 0;              // ms que lleva el GAME OVER en pantalla

int tt_record = 0;              // mejor puntuacion desde que se encendio

u32 tt_semilla = 12345;

int iic_tx_seguro(u32 b, u8 dir, u8 *d, int n)
{
    int t;
    for (t = 0; (Xil_In32(b + 0x104) & 0x04) && t < IIC_TIMEOUT_US; t += 10) usleep(10);   // bus libre
    if (t >= IIC_TIMEOUT_US) goto error;

    Xil_Out32(b + 0x020, Xil_In32(b + 0x020));          // limpiar interrupciones
    Xil_Out32(b + 0x100, 0x02);                         // vaciar FIFO TX
    Xil_Out32(b + 0x100, 0x01);                         // habilitar
    Xil_Out32(b + 0x108, 0x100 | (dir << 1));           // START + direccion (escritura)

    for (int i = 0; i < n; i++)
    {
        for (t = 0; (Xil_In32(b + 0x104) & 0x10) && t < IIC_TIMEOUT_US; t += 10)   // FIFO llena
        {
            if (Xil_In32(b + 0x020) & 0x03) goto error;                             // NACK
            usleep(10);
        }
        if (t >= IIC_TIMEOUT_US) goto error;
        Xil_Out32(b + 0x108, (i == n - 1 ? 0x200 : 0) | d[i]);                     // ultimo con STOP
    }
    for (t = 0; (Xil_In32(b + 0x104) & 0x04) && t < IIC_TIMEOUT_US; t += 10)       // hasta que acabe
    {
        if (Xil_In32(b + 0x020) & 0x03) goto error;
        usleep(10);
    }
    if (t >= IIC_TIMEOUT_US) goto error;
    return 0;

error:
    Xil_Out32(b + 0x040, 0xA);                          // reset del AXI IIC (sale del cuelgue)
    usleep(100);
    return -1;
}

// Lectura de un registro: START+dir(W), reg, START repetido+dir(R), n bytes, STOP. Con timeout.
//   RX_FIFO 0x10C   SR bit6 = FIFO RX vacia
int iic_rx_seguro(u32 b, u8 dir, u8 reg, u8 *d, int n)
{
    int t;
    for (t = 0; (Xil_In32(b + 0x104) & 0x04) && t < IIC_TIMEOUT_US; t += 10) usleep(10);   // bus libre
    if (t >= IIC_TIMEOUT_US) goto error;

    Xil_Out32(b + 0x020, Xil_In32(b + 0x020));          // limpiar interrupciones
    Xil_Out32(b + 0x100, 0x02);                         // vaciar FIFO TX
    Xil_Out32(b + 0x100, 0x01);                         // habilitar
    for (int k = 0; k < 16 && !(Xil_In32(b + 0x104) & 0x40); k++) Xil_In32(b + 0x10C);   // vaciar FIFO RX
    Xil_Out32(b + 0x108, 0x100 | (dir << 1));           // START + direccion (escritura)
    Xil_Out32(b + 0x108, reg);                          // registro
    Xil_Out32(b + 0x108, 0x100 | (dir << 1) | 1);       // START repetido + direccion (lectura)
    Xil_Out32(b + 0x108, 0x200 | n);                    // STOP al final + numero de bytes

    for (int i = 0; i < n; i++)
    {
        for (t = 0; (Xil_In32(b + 0x104) & 0x40) && t < IIC_TIMEOUT_US; t += 10)   // FIFO RX vacia
        {
            if (Xil_In32(b + 0x020) & 0x01) goto error;                             // arbitraje perdido
            usleep(10);
        }
        if (t >= IIC_TIMEOUT_US) goto error;
        d[i] = (u8)Xil_In32(b + 0x10C);
    }
    return 0;

error:
    Xil_Out32(b + 0x040, 0xA);                          // reset del AXI IIC
    usleep(100);
    return -1;
}

/* ===================== INA219 ===================== */

void ina219_escribir(u8 reg, u16 valor)
{
    u8 WriteBuffer[3] = { reg, (valor >> 8) & 0xFF, valor & 0xFF };
    iic_tx_seguro(ADDRESS_IIC, ADDRESS_INA219, WriteBuffer, 3);
}

u16 ina219_leer(u8 reg)
{
    static u16 ultimo = 0;                       // si falla la lectura, se repite el ultimo valor
    u8 ReadBuffer[2] = { 0, 0 };
    if (iic_rx_seguro(ADDRESS_IIC, ADDRESS_INA219, reg, ReadBuffer, 2)) return ultimo;
    ultimo = (u16)((ReadBuffer[0] << 8) | ReadBuffer[1]);
    return ultimo;
}

void rgb_iniciar(u32 base)
{
    MY_IP_RGB_mWriteReg(base, RESET_RGB, 1);
    MY_IP_RGB_mWriteReg(base, FREQ_CLOCK_RGB, 100000000);
    MY_IP_RGB_mWriteReg(base, FREQ_PWM_RGB, 1000);
    MY_IP_RGB_mWriteReg(base, DUTY_RGB, 0);
    usleep(10);
    MY_IP_RGB_mWriteReg(base, RESET_RGB, 0);
}

void rgb_color(int r, int g, int b)          // duty 0..100 de cada color
{
    MY_IP_RGB_mWriteReg(ADDRESS_ROJO,  DUTY_RGB, r);
    MY_IP_RGB_mWriteReg(ADDRESS_VERDE, DUTY_RGB, g);
    MY_IP_RGB_mWriteReg(ADDRESS_AZUL,  DUTY_RGB, b);
}

/* ===================== MOTOR + PI ===================== */

void pi_consigna(int rpm)
{
    MY_IP_PI_REG_G5_mWriteReg(ADDRESS_REG_PI, CONSIGNA_REG_PI, (u32)(rpm * 65536));
}

void motor_arrancar(void)
{
    // Motor: reset, dirección y frecuencia
    MY_IP_DC_DIV_mWriteReg(ADDRESS_DC, RESET_DC, 1);
    usleep(100);
    MY_IP_DC_DIV_mWriteReg(ADDRESS_DC, DIR_DC, DIRECCION_MOTOR);
    MY_IP_DC_DIV_mWriteReg(ADDRESS_DC, FREQ_DC, FREQ_PWM_MOTOR);
    MY_IP_DC_DIV_mWriteReg(ADDRESS_DC, RESET_DC, 0);

    // PI: reset (borra el integral), ganancias, consigna y enable
    MY_IP_PI_REG_G5_mWriteReg(ADDRESS_REG_PI, RESET_REG_PI, 1);
    usleep(10);
    MY_IP_PI_REG_G5_mWriteReg(ADDRESS_REG_PI, RESET_REG_PI, 0);
    MY_IP_PI_REG_G5_mWriteReg(ADDRESS_REG_PI, KP_REG_PI, (u32)(kp * 65536));
    MY_IP_PI_REG_G5_mWriteReg(ADDRESS_REG_PI, KI_REG_PI, (u32)(ki * 65536));
    pi_consigna(consigna);
    MY_IP_PI_REG_G5_mWriteReg(ADDRESS_REG_PI, ENABLE_REG_PI, 1);

    motor_en_marcha = 1;
}

/* ===================== PI: APLICAR AJUSTE ===================== */

void pi_aplicar(void)
{
    u32 kp_q, ki_q;
    if (pi_sel < 3) { kp_q = PI_KP_Q16[pi_sel]; ki_q = PI_KI_Q16[pi_sel]; }     // presets Matlab
    else            { kp_q = (u32)(kp_custom * 65536); ki_q = (u32)(ki_custom * 65536); }
    kp = kp_q / 65536.0f;
    ki = ki_q / 65536.0f;
    MY_IP_PI_REG_G5_mWriteReg(ADDRESS_REG_PI, KP_REG_PI, kp_q);
    MY_IP_PI_REG_G5_mWriteReg(ADDRESS_REG_PI, KI_REG_PI, ki_q);
    printf("PI: %s  Kp = %.2f  Ki = %.1f\n\r", PI_NOM[pi_sel], kp, ki);
}

/* ===================== ESTADO 01: CONTROL CON POTENCIOMETRO O DISTANCIA ===================== */

float mapa(float v, float v0, float v1, float s1)        // v0 -> 0 ... v1 -> s1
{
    float s = (v - v0) * s1 / (v1 - v0);
    if (s < 0) s = 0;
    if (s > s1) s = s1;
    return s;
}

// En DUTY el % se convierte a consigna (duty% * SP_MAX / 100), porque el duty del motor
// lo pone el PI por cable y el ARM no lo puede escribir directamente.

int ctrl01_activo(void) { return estado == 1 && vis01 > 0; }

float ctrl01_fraccion(float distancia_cm)          // 0.0 .. 1.0 segun pot o distancia
{
    if (ctrl01_pot) return pot_tipo ? pot_filtrado : 0.0f;
    if (distancia_cm <= 0) return 0.0f;
    return mapa(distancia_cm, D_A3_MIN, D_A3_MAX, 1.0f);
}

// 1 si lo que se esta mandando al motor es un DUTY (modo Manual o pantallas "-> DUTY" del 01)
int manda_duty(void)
{
    return (modo == M_MAN && !ctrl01_activo()) || (ctrl01_activo() && ctrl01_duty);
}

/* ===================== SEGUNDO RGB: ESTADO DE LA REGULACION ===================== */

void rgb2_color(int r, int g, int b)
{
    MY_IP_RGB_mWriteReg(ADDRESS_ROJO_2,  DUTY_RGB, r);
    MY_IP_RGB_mWriteReg(ADDRESS_VERDE_2, DUTY_RGB, g);
    MY_IP_RGB_mWriteReg(ADDRESS_AZUL_2,  DUTY_RGB, b);
}

int sumar_limite(int v, int d, int lo, int hi)
{
    v += d;
    return v < lo ? lo : (v > hi ? hi : v);
}

// Lee todo lo que decide la IP y aplica lo que haya cambiado
void sel_leer(void)
{
    const char *EST[4] = { "00 APP", "01 TETRIS/CONTROL", "10 PI", "11 RUN" };
    static int primera = 1;
    static int modo_ip = 0, pi_ip = 0;              // ultimo valor crudo de la IP
    static u32 sp_ip = 0, duty_ip = 0, kp_ip = 0, ki_ip = 0;
    int est_n  = MY_IP_MOD_SELECT_2_mReadReg(ADDRESS_SEL, SEL_ESTADO) & 0x3;
    int vis_n  = MY_IP_MOD_SELECT_2_mReadReg(ADDRESS_SEL, SEL_VIS)    & 0x7;
    int opc_n  = MY_IP_MOD_SELECT_2_mReadReg(ADDRESS_SEL, SEL_OPCION) & 0x7;
    int modo_n = MY_IP_MOD_SELECT_2_mReadReg(ADDRESS_SEL, SEL_MODO)   & 0x7;
    int pi_n   = MY_IP_MOD_SELECT_2_mReadReg(ADDRESS_SEL, SEL_PI)     & 0x7;
    u32 sp_n   = MY_IP_MOD_SELECT_2_mReadReg(ADDRESS_SEL, SEL_CONSIGNA);
    u32 duty_n = MY_IP_MOD_SELECT_2_mReadReg(ADDRESS_SEL, SEL_DUTY);
    u32 kp_n   = MY_IP_MOD_SELECT_2_mReadReg(ADDRESS_SEL, SEL_KP);
    u32 ki_n   = MY_IP_MOD_SELECT_2_mReadReg(ADDRESS_SEL, SEL_KI);

    if (primera)                                    // al arrancar solo se apuntan los valores
    {
        primera = 0;
        estado = est_n; vis = vis_n; opcion = opc_n;
        modo_ip = modo_n; pi_ip = pi_n;
        sp_ip = sp_n; duty_ip = duty_n; kp_ip = kp_n; ki_ip = ki_n;
        sp_fija  = sumar_limite((int)sp_n,   0, 0, SP_MAX);     // se empieza igual que la IP
        duty_man = sumar_limite((int)duty_n, 0, 0, 100);
        cur_modo = modo; cur_pi = pi_sel;
        return;
    }

    int misma_pantalla = (est_n == estado && vis_n == vis);
    int pulsa = misma_pantalla ? paso_ip(opc_n, opcion) : 0;   // -1 = menos, +1 = mas

    // Estado 01: cualquier boton que cambie algo en la IP -> siguiente pantalla del 01
    if (est_n == 1 && estado == 1)
    {
        if (vis_n != vis || opc_n != opcion) vis01 = (vis01 + 1) % N_VIS01;
    }

    // Al entrar en una pantalla de seleccion el cursor empieza en lo que esta elegido
    if (est_n == 0 && vis_n == 0 && !misma_pantalla) cur_modo = modo;
    if (est_n == 2 && vis_n == 0 && !misma_pantalla) cur_pi   = pi_sel;

    // - / + en las listas: solo opciones, del ultimo al primero y del primero al ultimo
    if (est_n == 0 && vis_n == 0 && pulsa) cur_modo = (cur_modo + pulsa + 5) % 5;
    if (est_n == 2 && vis_n == 0 && pulsa) cur_pi   = (cur_pi   + pulsa + 4) % 4;

    // Si el cursor de la IP vuelve a estar en el numero que la IP tiene guardado como elegido,
    // la IP no cambiaria nada al pulsar reg: en ese punto el cursor se pone en lo elegido,
    // asi lo que se ve con la barra es SIEMPRE lo que se elige al pulsar reg.
    if (est_n == 0 && vis_n == 0 && opc_n == modo_ip) cur_modo = modo;
    if (est_n == 2 && vis_n == 0 && opc_n == pi_ip)   cur_pi   = pi_sel;

    // reg: la IP cambia su modo / pi -> se elige la opcion del cursor propio
    if (modo_n != modo_ip)
    {
        modo_ip = modo_n;
        if (cur_modo != modo) xil_printf("MODO: %s\n\r", MODO_NOM[cur_modo]);
        modo = cur_modo;
    }
    int pi_nuevo = pi_sel;
    if (pi_n != pi_ip) { pi_ip = pi_n; pi_nuevo = cur_pi; }

    // Valores: se suma lo que cambia la IP, con limite (al tope se queda y baja a la primera)
    int d_sp   = (int)(sp_n - sp_ip);     sp_ip   = sp_n;
    int d_duty = (int)(duty_n - duty_ip); duty_ip = duty_n;
    int d_kp   = (int)(kp_n - kp_ip);     kp_ip   = kp_n;
    int d_ki   = (int)(ki_n - ki_ip);     ki_ip   = ki_n;
    sp_fija  = sumar_limite(sp_fija,  d_sp,   0, SP_MAX);
    duty_man = sumar_limite(duty_man, d_duty, 0, 100);
    int kp_c = sumar_limite((int)kp_crudo, d_kp, 0, KP_KI_MAX_CRUDO);
    int ki_c = sumar_limite((int)ki_crudo, d_ki, 0, KP_KI_MAX_CRUDO);
    // La IP no baja de 0: cuando llega a 0, el valor propio tambien es 0 (si no, se quedaria
    // un "suelo" que no se puede bajar, p. ej. tras subir la consigna con -/+ en 11 RUN)
    if (d_sp   < 0 && sp_n   == 0) sp_fija  = 0;
    if (d_duty < 0 && duty_n == 0) duty_man = 0;
    if (d_kp   < 0 && kp_n   == 0) kp_c = 0;
    if (d_ki   < 0 && ki_n   == 0) ki_c = 0;

    // 11 RUN: - / + cambian la consigna (A1) o el duty (Manual) con el motor girando
    if (est_n == 3 && pulsa)
    {
        if (modo == M_A1)  sp_fija  = sumar_limite(sp_fija,  pulsa * SP_PASO_RUN,   0, SP_MAX);
        if (modo == M_MAN) duty_man = sumar_limite(duty_man, pulsa * DUTY_PASO_RUN, 0, 100);
    }

    // Campo marcado en las pantallas _conf: el valor que acaba de cambiar (o el del cursor)
    if (est_n == 0 && vis_n == 1)
    {
        if (opc_n != opcion) campo_conf = opc_n & 1;
        if (d_duty) campo_conf = 0;
        if (d_sp)   campo_conf = 1;
    }
    if (est_n == 2 && vis_n == 1)
    {
        if (opc_n != opcion) campo_pi = opc_n & 1;
        if (d_kp) campo_pi = 0;
        if (d_ki) campo_pi = 1;
    }

    if (est_n != estado) xil_printf("ESTADO %s\n\r", EST[est_n]);
    estado = est_n; vis = vis_n; opcion = opc_n;

    if (pi_nuevo != pi_sel || kp_c != (int)kp_crudo || ki_c != (int)ki_crudo)
    {
        pi_sel = pi_nuevo; kp_crudo = (u32)kp_c; ki_crudo = (u32)ki_c;
        kp_custom = kp_crudo * KP_ESCALA;
        ki_custom = ki_crudo * KI_ESCALA;
        pi_aplicar();
    }
}

void fb_borrar(void) { memset(fb, 0, sizeof(fb)); }

void fb_pixel(int x, int y)
{
    if (x < 0 || x >= GRAF_ANCHO || y < 0 || y >= 64) return;
    fb[y >> 3][x] |= (u8)(1 << (y & 7));
}

// Texto 6x8 en la pagina 'pag' (0..7) empezando en la columna de caracter 'col' (0..20)
void fb_texto(int col, int pag, const char *s)
{
    int x = col * 6;
    for (; *s && x + 6 <= GRAF_ANCHO; s++, x += 6)
        for (int k = 0; k < 6; k++)
            fb[pag][x + k] |= ucSmallFont[(unsigned char)*s * 6 + k];
}

/* ---- Utilidades de dibujo para la interfaz ---- */
void fb_pixel_xor(int x, int y)
{
    if (x < 0 || x >= GRAF_ANCHO || y < 0 || y >= 64) return;
    fb[y >> 3][x] ^= (u8)(1 << (y & 7));
}

void fb_linea_h(int x0, int x1, int y) { for (int x = x0; x <= x1; x++) fb_pixel(x, y); }

void fb_linea_v(int x, int y0, int y1) { for (int y = y0; y <= y1; y++) fb_pixel(x, y); }

void fb_linea(int x0, int y0, int x1, int y1)             // Bresenham
{
    int dx = x1 > x0 ? x1 - x0 : x0 - x1, sx = x0 < x1 ? 1 : -1;
    int dy = -(y1 > y0 ? y1 - y0 : y0 - y1), sy = y0 < y1 ? 1 : -1;
    int err = dx + dy;
    for (int i = 0; i < 300; i++)
    {
        fb_pixel(x0, y0);
        if (x0 == x1 && y0 == y1) break;
        int e2 = 2 * err;
        if (e2 >= dy) { err += dy; x0 += sx; }
        if (e2 <= dx) { err += dx; y0 += sy; }
    }
}

// Rectangulo con esquinas redondeadas
void fb_marco(int x0, int y0, int x1, int y1)
{
    fb_linea_h(x0 + 1, x1 - 1, y0); fb_linea_h(x0 + 1, x1 - 1, y1);
    fb_linea_v(x0, y0 + 1, y1 - 1); fb_linea_v(x1, y0 + 1, y1 - 1);
}

// Invierte una zona (barra blanca con letras negras) con esquinas redondeadas
void fb_invertir_zona(int x0, int y0, int x1, int y1)
{
    for (int y = y0; y <= y1; y++)
        for (int x = x0; x <= x1; x++) fb_pixel_xor(x, y);
    fb_pixel_xor(x0, y0); fb_pixel_xor(x1, y0); fb_pixel_xor(x0, y1); fb_pixel_xor(x1, y1);
}

// Texto 6x8 en cualquier fila de pixel (no solo en paginas)
void fb_texto_xy(int x, int y, const char *s)
{
    for (; *s && x + 6 <= GRAF_ANCHO; s++, x += 6)
        for (int k = 0; k < 6; k++)
        {
            u8 col = ucSmallFont[(unsigned char)*s * 6 + k];
            for (int b = 0; b < 8; b++)
                if (col & (1 << b)) fb_pixel(x + k, y + b);
        }
}

void fb_texto_centro(int y, const char *s) { fb_texto_xy((GRAF_ANCHO - 6 * (int)strlen(s)) / 2, y, s); }

void fb_texto_der(int x_fin, int y, const char *s) { fb_texto_xy(x_fin + 1 - 6 * (int)strlen(s), y, s); }

void fb_icono(int x, int y, const u8 *ico)
{
    for (int j = 0; j < 8; j++)
        for (int i = 0; i < 8; i++)
            if (ico[j] & (0x80 >> i)) fb_pixel_xor(x + i, y + j);
}

// Puntos de pantalla (como en los moviles): lleno = la pantalla en la que estas
void fb_puntos(int n, int actual)
{
    static const u8 LLENO[5] = { 0x70, 0xF8, 0xF8, 0xF8, 0x70 };
    static const u8 HUECO[5] = { 0x70, 0x88, 0x88, 0x88, 0x70 };
    int x0 = GRAF_ANCHO - n * 6;
    for (int k = 0; k < n; k++)
    {
        const u8 *p = (k == actual) ? LLENO : HUECO;
        for (int j = 0; j < 5; j++)
            for (int i = 0; i < 5; i++)
                if (p[j] & (0x80 >> i)) fb_pixel(x0 + k * 6 + i, 1 + j);
    }
}

// Cabecera: barra invertida con icono, nombre, estado de la regulacion y puntos de pantalla
void fb_cabecera(const u8 *ico, const char *nombre, int n_pant, int actual, int con_reg)
{
    fb_icono(2, 0, ico);
    fb_texto_xy(13, 0, nombre);
    if (con_reg) fb_icono(GRAF_ANCHO - n_pant * 6 - 12, 0, icono_regulacion());
    fb_puntos(n_pant, actual);
    fb_invertir_zona(0, 0, GRAF_ANCHO - 1, 7);
}

void fb_enviar(void)
{
    for (int p = 0; p < 8; p++)
        if (!fb_valida[p] || memcmp(fb[p], fb_ant[p], GRAF_ANCHO) != 0)
        {
            if (oled_pagina(p, fb[p]) == 0)
            {
                memcpy(fb_ant[p], fb[p], GRAF_ANCHO);
                fb_valida[p] = 1;
                oled_fallos = 0;
            }
            else
            {
                fb_valida[p] = 0;                       // se reintenta en el siguiente refresco
                if (++oled_fallos == 20) xil_printf("OLED: 20 fallos seguidos de I2C (sigo intentando)\n\r");
                return;                                 // no insistir en este periodo
            }
        }
}

// Texto al doble de tamano (12x16) para el GAME OVER
void fb_texto_grande(int x, int y, const char *s)
{
    for (; *s && x + 12 <= GRAF_ANCHO; s++, x += 12)
        for (int k = 0; k < 6; k++)
        {
            u8 col = ucSmallFont[(unsigned char)*s * 6 + k];
            for (int b = 0; b < 8; b++)
                if (col & (1 << b))
                {
                    fb_pixel(x + 2 * k, y + 2 * b);     fb_pixel(x + 2 * k + 1, y + 2 * b);
                    fb_pixel(x + 2 * k, y + 2 * b + 1); fb_pixel(x + 2 * k + 1, y + 2 * b + 1);
                }
        }
}

// Linea de ayuda abajo, separada con una linea de puntos
void fb_pie(const char *s)
{
    for (int x = 4; x < 124; x += 2) fb_pixel(x, 53);
    fb_texto_centro(56, s);
}

// Fila de una lista: cursor = barra invertida, elegida = check a la derecha
void lista_opcion(int y, const char *txt, int cursor, int elegida)
{
    fb_texto_xy(6, y, txt);
    if (elegida) fb_icono(116, y, ICO_OK);
    if (cursor)  fb_invertir_zona(0, y - 1, GRAF_ANCHO - 1, y + 7);
}

// Tarjeta de un valor editable: etiqueta a la izquierda y numero grande a la derecha.
// La seleccionada sale invertida (blanca), la otra con marco.
void tarjeta(int y0, const char *etq, const char *num, const char *uni, int sel)
{
    int y1 = y0 + 19;
    int w = 12 * (int)strlen(num) + (uni[0] ? 6 * (int)strlen(uni) + 2 : 0);
    int x = 122 - w;
    fb_texto_xy(6, y0 + 6, etq);
    fb_texto_grande(x, y0 + 2, num);
    if (uni[0]) fb_texto_xy(x + 12 * (int)strlen(num) + 2, y0 + 9, uni);
    if (sel) fb_invertir_zona(0, y0, GRAF_ANCHO - 1, y1);
    else     fb_marco(0, y0, GRAF_ANCHO - 1, y1);
}

// Fila "etiqueta ........ valor"
void fila_dato(int y, const char *etq, const char *val)
{
    fb_texto_xy(2, y, etq);
    fb_texto_der(126, y, val);
}

// Fila con barra: etiqueta, barra 0..1 y valor
void fila_barra(int y, const char *etq, float f, const char *val)
{
    f = recortar(f, 0, 1);
    fb_texto_xy(2, y, etq);
    fb_marco(26, y, 86, y + 6);
    int xf = 28 + (int)(f * 56);
    if (f > 0) for (int x = 28; x <= xf; x++) fb_linea_v(x, y + 2, y + 4);
    fb_texto_der(126, y, val);
}

// seno aproximado (Bhaskara) para no necesitar math.h; grados 0..180
float seno_g(float d)
{
    if (d < 0) d = 0;
    if (d > 180) d = 180;
    float p = d * (180 - d);
    return 4 * p / (40500 - p);
}

float coseno_g(float d) { return d <= 90 ? seno_g(90 - d) : -seno_g(d - 90); }

// Punto del velocimetro: angulo 0 = izquierda, 180 = derecha
void gauge_punto(int cx, int cy, float r, float a, int *x, int *y)
{
    *x = cx - (int)(r * coseno_g(a) + (coseno_g(a) >= 0 ? 0.5f : -0.5f));
    *y = cy - (int)(r * seno_g(a) + 0.5f);
}

// Pantalla de arranque con barra de progreso
void pantalla_arranque(int paso, int total, const char *txt)
{
    fb_borrar();
    fb_marco(0, 0, 127, 63);
    fb_texto_grande(16, 6, "MOTOR DC");
    fb_texto_centro(26, "PBL - PYNQ-Z2");
    fb_marco(14, 38, 113, 45);
    int xf = 16 + paso * 95 / total;
    for (int x = 16; x < xf; x++) fb_linea_v(x, 40, 43);
    fb_texto_centro(51, txt);
    fb_enviar();
}

// Recorta un valor a [lo, hi]. Si llega un valor raro (NaN, infinito) devuelve lo.
float recortar(float v, float lo, float hi)
{
    if (!(v == v)) return lo;            // NaN
    if (v < lo) return lo;
    if (v > hi) return hi;               // si se sale por arriba, se queda en el maximo
    return v;
}

int recortar_y(int y) { return y < GY0 ? GY0 : (y > GY1 ? GY1 : y); }

int gy(float v, float max)
{
    v = recortar(v, 0, max);
    return recortar_y(GY1 - (int)(v * (GY1 - GY0) / max));
}

// Tipos de linea:  0 = puntos (consigna)   1 = continua (velocidad)   2 = guion-punto (intensidad)
int punto_linea(int tipo, u32 n)
{
    if (tipo == 0) return (n % 2) == 0;                   // .  .  .  .
    if (tipo == 1) return 1;                              // ──────────
    return (n % 6) < 3 || (n % 6) == 4;                   // ─── . ─── .
}

// Muestra de cada tipo de linea para la leyenda
void leyenda_linea(int tipo, int y)
{
    for (int x = 2; x < 22; x++)
        if (punto_linea(tipo, x)) fb_pixel(x, y);
}

int tt_azar(void) { tt_semilla = tt_semilla * 1103515245u + 12345u; return (tt_semilla >> 16) % 7; }

int tt_celda(int p, int rot, int r, int c) { return (tt_piezas[p][rot] >> (15 - (r * 4 + c))) & 1; }

int tt_choca(int p, int rot, int x, int y)
{
    for (int r = 0; r < 4; r++)
        for (int c = 0; c < 4; c++)
            if (tt_celda(p, rot, r, c))
            {
                int bx = x + c, by = y + r;
                if (bx < 0 || bx >= TT_W || by >= TT_H) return 1;
                if (by >= 0 && tt_tab[by][bx]) return 1;
            }
    return 0;
}

void tt_pieza_nueva(void)
{
    tt_p = tt_sig; tt_sig = tt_azar();
    tt_rot = 0; tt_x = 3; tt_y = -1; tt_cuenta = 0;
    if (tt_choca(tt_p, tt_rot, tt_x, tt_y))
    {
        tt_fin = 1;
        if (tt_puntos > tt_record) tt_record = tt_puntos;
        xil_printf("TETRIS: GAME OVER  puntos %d  lineas %d  record %d\n\r", tt_puntos, tt_lineas, tt_record);
    }
}

void tt_nueva_partida(void)
{
    memset(tt_tab, 0, sizeof(tt_tab));
    tt_semilla ^= Xil_In32(0xF8F00200);          // global timer del Zynq como semilla
    tt_puntos = 0; tt_lineas = 0; tt_nivel = 0; tt_fin = 0; tt_ms_fin = 0;
    tt_sig = tt_azar();
    tt_pieza_nueva();
}

// ms entre filas segun el nivel: cada nivel cae TT_CAIDA_PASO ms mas rapido
int tt_intervalo(void)
{
    int ms = TT_CAIDA_MS - TT_CAIDA_PASO * tt_nivel;
    return ms < TT_CAIDA_MIN ? TT_CAIDA_MIN : ms;
}

void tt_fijar(void)
{
    static const int pts[5] = { 0, 100, 300, 500, 800 };
    for (int r = 0; r < 4; r++)
        for (int c = 0; c < 4; c++)
            if (tt_celda(tt_p, tt_rot, r, c))
            {
                int by = tt_y + r;
                if (by < 0) tt_fin = 1; else tt_tab[by][tt_x + c] = 1;
            }
    int hechas = 0;
    for (int r = TT_H - 1; r >= 0; r--)
    {
        int llena = 1;
        for (int c = 0; c < TT_W; c++) if (!tt_tab[r][c]) llena = 0;
        if (llena)
        {
            for (int rr = r; rr > 0; rr--) memcpy(tt_tab[rr], tt_tab[rr - 1], TT_W);
            memset(tt_tab[0], 0, TT_W);
            hechas++; r++;
        }
    }
    tt_puntos += pts[hechas] * (tt_nivel + 1);
    tt_lineas += hechas;
    int nivel_ant = tt_nivel;
    tt_nivel = tt_lineas / TT_LINEAS_NIVEL;
    if (tt_nivel != nivel_ant) xil_printf("TETRIS: nivel %d (cae cada %d ms)\n\r", tt_nivel, tt_intervalo());
    if (tt_fin)
    {
        if (tt_puntos > tt_record) tt_record = tt_puntos;
        xil_printf("TETRIS: GAME OVER  puntos %d  lineas %d  record %d\n\r", tt_puntos, tt_lineas, tt_record);
    }
    else        tt_pieza_nueva();
}

void tt_bloque(int px, int py)
{
    fb_pixel(px, py); fb_pixel(px + 1, py); fb_pixel(px, py + 1); fb_pixel(px + 1, py + 1);
}

/* ===================== MAIN ===================== */

int main()
{
    init_platform();
    print("\n\rRegulacion motor DC + menu OLED (00 APP, 01 TETRIS, 10 PI, 11 RUN)\n\r");

    float rpm_media = 0, corriente_mA = 0, temperatura = 0, error = 0;
    float distancia_cm = 0;
    u32 duty = 0;
    int ciclo = 0, parpadeo = 0;
    int consigna_ant = 0;
    int ciclo_cambio = 0;
    int estado_ant = -1;
    int cero_11 = 0;            // ciclos que quedan con la consigna a 0 al entrar en 11 RUN

    // OLED (se inicializa directamente, como en el codigo que funciona)
    oledInit(IIC_BASE_ADDRESS, OLED_128x64, 0, 0);
    oledFill(0);
    oled_ok = 1;
    memset(fb_ant, 0, sizeof(fb_ant));          // la pantalla esta en negro tras oledFill(0)
    memset(fb_valida, 1, sizeof(fb_valida));
    print("OLED ok\n\r");
    #define N_PASOS 7
    pantalla_arranque(0, N_PASOS, "Iniciando...");

    // Filtros de las señales hall
    Xil_Out32(ADDRESS_FILTRO_AZUL  + RESET_FILTRO, 1);
    Xil_Out32(ADDRESS_FILTRO_VERDE + RESET_FILTRO, 1);
    usleep(10);
    Xil_Out32(ADDRESS_FILTRO_AZUL  + RESET_FILTRO, 0);
    Xil_Out32(ADDRESS_FILTRO_VERDE + RESET_FILTRO, 0);
    Xil_Out32(ADDRESS_FILTRO_AZUL  + VENTANA_FILTRO, VENTANA_HALL_US);
    Xil_Out32(ADDRESS_FILTRO_VERDE + VENTANA_FILTRO, VENTANA_HALL_US);
    print("Filtros ok\n\r");
    pantalla_arranque(1, N_PASOS, "Filtros hall");

    // Hall
    MY_IP_HALL_2_DIV_mWriteReg(ADDRESS_RPM, RESET_RPM, 1);
    usleep(10);
    MY_IP_HALL_2_DIV_mWriteReg(ADDRESS_RPM, RESET_RPM, 0);
    print("Hall ok\n\r");
    pantalla_arranque(2, N_PASOS, "Sensor hall");

    // RGB
    rgb_iniciar(ADDRESS_ROJO);
    rgb_iniciar(ADDRESS_VERDE);
    rgb_iniciar(ADDRESS_AZUL);
    rgb_iniciar(ADDRESS_ROJO_2);
    rgb_iniciar(ADDRESS_VERDE_2);
    rgb_iniciar(ADDRESS_AZUL_2);
    // Prueba de los dos LEDs: rojo, verde, azul (0,3 s cada uno)
    for (int c = 0; c < 3; c++)
    {
        int r = c == 0 ? BRILLO_RGB : 0, g = c == 1 ? BRILLO_RGB : 0, b = c == 2 ? BRILLO_RGB : 0;
        rgb_color(r, g, b);
        rgb2_color(r, g, b);
        usleep(300000);
    }
    rgb_color(0, 0, 0);
    rgb2_color(0, 0, 0);
    pantalla_arranque(3, N_PASOS, "LEDs RGB");
    print("RGB ok (si no has visto rojo-verde-azul en los 2 LEDs, mira sus pines)\n\r");

    // Distancia
    MY_IP_DISTANCIA_mWriteReg(ADDRESS_DIST, RESET_DIST, 1);
    usleep(10);
    MY_IP_DISTANCIA_mWriteReg(ADDRESS_DIST, RESET_DIST, 0);
    print("Distancia ok\n\r");
    pantalla_arranque(4, N_PASOS, "Ultrasonidos");

    // Potenciometro (para el Tetris)
    pot_buscar();
    pantalla_arranque(5, N_PASOS, "Potenciometro");

    // INA219
    ina_ok = 1;                                 // el INA219 esta siempre en 0x40 del IIC_0
    ina219_escribir(INA219_REG_CONFIG, 0x8000);
    usleep(1000);
    ina219_escribir(INA219_REG_CALIBRATION, 0x2000);
    usleep(100);
    ina219_escribir(INA219_REG_CONFIG, 0x07FF);
    usleep(100);
    xil_printf("INA219 config = 0x%04x (debe ser 0x07FF)\n\r", ina219_leer(INA219_REG_CONFIG));

    pantalla_arranque(6, N_PASOS, "INA219");

    // Motor + PI (arranca en modo STOP: elige el modo en 00 APP)
    motor_arrancar();
    sel_iniciar();
    sel_leer();
    pi_aplicar();
    tt_nueva_partida();
    pantalla_arranque(7, N_PASOS, "Listo");
    usleep(600000);
    print("Menu: switches + botones (IP MOD_SELECT_2). Teclado: p paro, r rearmar, Tetris x - + v\n\r");
    print("t_ms;estado;vis;modo;consigna;rpm;duty;error;T;I_mA;dist_cm\n\r");

    while (1)
    {
        /* ---------- 1. LECTURAS ---------- */
        rpm_media = MY_IP_HALL_2_DIV_mReadReg(ADDRESS_RPM, RPM_MEDIA_RPM) / 65536.0f;
        duty      = MY_IP_DC_DIV_mReadReg(ADDRESS_DC, DUTY_DC);
        u32 t_ent = MY_IP_TEMPERATURA_mReadReg(ADDRESS_TEMP, TEMP_ENTERO)  & 0xFF;
        u32 t_dec = MY_IP_TEMPERATURA_mReadReg(ADDRESS_TEMP, TEMP_DECIMAL) & 0x0F;
        temp_ok = !(t_ent == 255 || (t_ent == 85 && t_dec == 0) || (t_ent == 0 && t_dec == 0));
        temperatura = temp_ok ? t_ent + t_dec * 0.0625f : 0;
        corriente_mA = ina_ok ? ((s16)ina219_leer(INA219_REG_CURRENT)) * 0.05f : 0;
        distancia_cm = MY_IP_DISTANCIA_mReadReg(ADDRESS_DIST, ECHO_DIST) / 58.0f;
        if (pot_tipo) { pot_crudo = pot_leer(); pot_filtrado = 0.6f * pot_filtrado + 0.4f * pot_crudo; }

        /* ---------- 2. MENU (IP MOD_SELECT_2) Y TECLADO ---------- */
        leer_teclado(temperatura);
        sel_leer();
        if (estado == 1 && vis01 == 0) tt_paso(pot_filtrado);   // el Tetris solo avanza en su pantalla
        p_nueva = p_sel = p_menos = p_mas = 0;

        /* ---------- 3. SEGURIDAD POR TEMPERATURA ---------- */
        if (!temp_ok && PARAR_SI_SENSOR_MAL && !paro_temp)
        {
            paro_temp = 1;
            xil_printf("!!! PARO: sensor de temperatura no responde !!!\n\r");
        }
        if (temp_ok && temperatura >= T_PARO && !paro_temp)
        {
            paro_temp = 1;
            xil_printf("!!! PARO POR TEMPERATURA (>= %d C) !!!\n\r", (int)T_PARO);
        }
        // Rearme automatico: en cuanto baja de T_PARO - T_HISTERESIS (32 C) vuelve a arrancar
        if (paro_temp && temp_ok && temperatura < T_PARO - T_HISTERESIS)
        {
            paro_temp = 0;
            xil_printf("Rearmado automatico: T = %.1f C (< %d C)\n\r", temperatura, (int)(T_PARO - T_HISTERESIS));
        }

        int debe_girar = (modo != M_STOP || ctrl01_activo()) && !paro_temp && !paro_manual;
        if (!debe_girar && motor_en_marcha)      motor_parar();
        else if (debe_girar && !motor_en_marcha) { motor_arrancar(); pi_aplicar(); }

        /* ---------- 4. CONSIGNA SEGUN EL MODO ---------- */
        consigna = ctrl01_activo() ? ctrl01_consigna(distancia_cm)       // 01: pot o distancia
                                   : consigna_modo(temperatura, distancia_cm);

        // Al entrar en 11 RUN el escalon empieza desde 0: se para el motor (consigna 0 y PI en
        // reset) hasta que baje de 1 rpm (o 5 s como mucho) y luego se da el escalon 0 -> consigna
        if (estado == 3 && estado_ant != 3)
        {
            cero_11 = T_CERO_11_MS / PERIODO_MS;
            xil_printf("11 RUN: escalon desde 0\n\r");
        }
        estado_ant = estado;
        if (cero_11 > 0)
        {
            if (consigna_ant == 0 && rpm_media < 1.0f) cero_11 = 0;    // ya esta parado: escalon 0 -> SP
            else { consigna = 0; cero_11--; }
        }
        if (motor_en_marcha)
        {
            pi_consigna(consigna);
            // con consigna 0 el integral deja un duty residual: PI en reset
            MY_IP_PI_REG_G5_mWriteReg(ADDRESS_REG_PI, RESET_REG_PI, consigna == 0 ? 1 : 0);
        }
        int sp_actual = motor_en_marcha ? consigna : 0;
        error = sp_actual - rpm_media;

        /* ---------- 5. INDICADORES Y LEDS ---------- */
        if (sp_actual != consigna_ant)
        {
            escalon_nuevo(consigna_ant, sp_actual, ciclo, rpm_media);
            captura_nueva(consigna_ant, sp_actual, rpm_media);       // grafica del escalon (11 v2)
            consigna_ant = sp_actual;
            ciclo_cambio = ciclo;
        }
        escalon_actualizar(ciclo, rpm_media);
        captura_meter(rpm_media);
        estado_regulacion(sp_actual, rpm_media, ciclo, ciclo_cambio, motor_en_marcha,
                          modo == M_MAN && !ctrl01_activo());
        parpadeo = !parpadeo;
        rgb_por_temperatura(temperatura, parpadeo);

        /* ---------- 6. OLED ---------- */
        if (ciclo % GRAF_CADA == 0)
            historico_meter(sp_actual, rpm_media, corriente_mA,
                            manda_duty() ? duty_pedido(distancia_cm) : (float)duty, (float)duty);
        if (ciclo % REFRESCO_TEXTO == 0)
        {
            o_rpm = rpm_media; o_err = error; o_sp = sp_actual; o_duty = (int)duty;
            o_temp = temperatura; o_i = corriente_mA; o_dist = distancia_cm;
        }
        if (oled_ok) pantalla_dibujar();

        /* ---------- 7. TERMINAL (CSV) ---------- */
        if (ciclo % REFRESCO_TEXTO == 0)
        {
            const char *est[4] = { "00", "01", "10", "11" };
            printf("%d;%s;%d;%d;%d;%.2f;%d;%.2f;%.2f;%.1f;%.1f\n\r",
                   ciclo * PERIODO_MS, est[estado], vis, modo, sp_actual, rpm_media, (int)duty,
                   error, temperatura, corriente_mA, distancia_cm);
            fflush(stdout);
        }

        ciclo++;
        usleep(PERIODO_MS * 1000);
    }

    cleanup_platform();
    return 0;
}
