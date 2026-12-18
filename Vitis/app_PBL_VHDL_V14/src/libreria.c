/*
 * libreria.c  -  funciones que se usan una sola vez (pantallas de la OLED, bucle del Tetris,
 *                indicadores del escalon, lectura de la IP del menu...)
 */
#include "libreria.h"

/* ===================== POTENCIOMETRO I2C ===================== */

// Potenciometro: ADC121C021 en la direccion POT_DIR del IIC_2
void pot_buscar(void)
{
    pot_tipo = 2;
    pot_dir  = POT_DIR;
    xil_printf("Potenciometro: ADC121 en 0x%02x\n\r", pot_dir);
}

// Lee el potenciometro y lo devuelve en tanto por uno (0.0 .. 1.0)
float pot_leer(void)
{
    static float ultimo = 0.5f;                  // si falla la lectura, se repite el ultimo valor
    u8 rb[2] = { 0, 0 };
    if (iic_rx_seguro(ADDRESS_POT_IIC, pot_dir, 0x00, rb, 2)) return ultimo;

    u16 raw = ((rb[0] & 0x0F) << 8) | rb[1];    // ADC121: 12 bits
    float v = (float)raw / POT_MAX_ADC121;
    if (v > 1.0f) v = 1.0f;
    ultimo = v;
    return v;
}

void rgb_por_temperatura(float t, int parpadeo)
{
    if (!temp_ok)          rgb_color(parpadeo ? BRILLO_RGB : 0, 0, parpadeo ? BRILLO_RGB : 0); // morado: sensor mal
    else if (t < T_AZUL)        rgb_color(0, 0, BRILLO_RGB);                  // azul
    else if (t < T_VERDE)  rgb_color(0, BRILLO_RGB, 0);                  // verde
    else if (t < T_PARO)   rgb_color(BRILLO_RGB, BRILLO_RGB, 0);         // amarillo
    else                   rgb_color(parpadeo ? 100 : 0, 0, 0);          // rojo parpadeando
}

void motor_parar(void)
{
    pi_consigna(0);
    MY_IP_PI_REG_G5_mWriteReg(ADDRESS_REG_PI, ENABLE_REG_PI, 0);
    MY_IP_PI_REG_G5_mWriteReg(ADDRESS_REG_PI, RESET_REG_PI, 1);   // vacía el integral
    MY_IP_DC_DIV_mWriteReg(ADDRESS_DC, RESET_DC, 1);              // PWM del motor a 0
    motor_en_marcha = 0;
}

int ctrl01_consigna(float distancia_cm)
{
    float f = ctrl01_fraccion(distancia_cm);
    if (ctrl01_duty) return (int)(f * 100.0f + 0.5f) * SP_MAX / 100;   // duty % -> consigna
    return (int)(f * SP_MAX + 0.5f);                                   // rpm directas
}

// Duty (%) que se ha pedido en ese caso
float duty_pedido(float distancia_cm)
{
    if (ctrl01_activo()) return ctrl01_fraccion(distancia_cm) * 100.0f;
    return (float)duty_man;
}

/* ===================== CONSIGNA SEGUN EL MODO ===================== */

int consigna_modo(float temperatura, float distancia_cm)
{
    switch (modo)
    {
        case M_MAN: return duty_man * SP_MAX / 100;
        case M_A1:  return sp_fija;                          // 0 = motor quieto
        case M_A2:  return temp_ok ? (int)(mapa(temperatura, T_A2_MIN, T_A2_MAX, SP_MAX) + 0.5f) : 0;
        case M_A3:  return distancia_cm > 0 ? (int)(mapa(distancia_cm, D_A3_MIN, D_A3_MAX, SP_MAX) + 0.5f) : 0;
        default:    return 0;                                // STOP
    }
}

/* ===================== INDICADORES DE CALIDAD ===================== */

// Se llama cuando cambia la consigna: cierra el escalon anterior y empieza otro
void escalon_nuevo(int sp_ant, int sp_nuevo, int ciclo, float rpm)
{
    if (esc_sp_fin != esc_sp_ini && esc_n_e > 0)      // imprimir el que acaba
        printf("ESCALON %d->%d rpm: sobreoscilacion %.1f %%, t_estab %d ms, e_perm %+.2f rpm (Kp %.2f Ki %.1f)\n\r",
               esc_sp_ini, esc_sp_fin, ind_mp, ind_ts, ind_ess, kp, ki);
    esc_sp_ini = sp_ant;
    esc_sp_fin = sp_nuevo;
    esc_t0 = ciclo;
    esc_pico = rpm;
    esc_ult_fuera = ciclo;
    esc_suma_e = 0; esc_n_e = 0;
    ind_valido = 0;
}

// Se llama cada periodo: actualiza sobreoscilacion, t. establecimiento y error permanente
void escalon_actualizar(int ciclo, float rpm)
{
    int paso = esc_sp_fin - esc_sp_ini;
    if (paso == 0) return;

    if (paso > 0 && rpm > esc_pico) esc_pico = rpm;            // subida: maximo
    if (paso < 0 && rpm < esc_pico) esc_pico = rpm;            // bajada: minimo
    ind_mp = (esc_pico - esc_sp_fin) * 100.0f / paso;          // % del salto
    if (ind_mp < 0) ind_mp = 0;

    float banda = BANDA_ESTAB * (esc_sp_fin ? esc_sp_fin : 1);
    if (banda < 0.3f) banda = 0.3f;
    float e = esc_sp_fin - rpm;
    if (e > banda || e < -banda) esc_ult_fuera = ciclo;
    ind_ts = (esc_ult_fuera - esc_t0) * PERIODO_MS;

    if ((ciclo - esc_t0) * PERIODO_MS >= 2000)                 // regimen permanente: desde 2 s
    {
        esc_suma_e += e; esc_n_e++;
        ind_ess = esc_suma_e / esc_n_e;
        ind_valido = 1;
    }
}

// VERDE    = regulado (dentro de la banda al menos T_ESTABLE_MS)
// AMARILLO = regulandose (transitorio tras un cambio de consigna, o recuperandose)
// ROJO     = fuera de regulacion (perturbacion externa o no llega a la consigna)
// lazo_abierto = 1 en modo Manual: no hay consigna en rpm con la que comparar, asi que
// "regulado" = velocidad estable (comparada con su propia media lenta)
void estado_regulacion(int sp, float rpm, int ciclo, int ciclo_cambio, int en_marcha, int lazo_abierto)
{
    static int ciclos_dentro = 0;
    static float rpm_lenta = 0;
    int nuevo;

    rpm_lenta = 0.9f * rpm_lenta + 0.1f * rpm;
    if (lazo_abierto) sp = (int)(rpm_lenta + 0.5f);

    if (!en_marcha)
        nuevo = 3;
    else
    {
        float banda = BANDA_REG_PCT * sp;
        if (banda < BANDA_REG_RPM) banda = BANDA_REG_RPM;
        float e = (lazo_abierto ? rpm_lenta : sp) - rpm;

        if (e <= banda && e >= -banda)
        {
            ciclos_dentro++;
            nuevo = (ciclos_dentro * PERIODO_MS >= T_ESTABLE_MS) ? 0 : 1;
        }
        else
        {
            ciclos_dentro = 0;
            nuevo = ((ciclo - ciclo_cambio) * PERIODO_MS < T_TRANSITORIO_MS) ? 1 : 2;
        }
    }

    if (nuevo != estado_reg)
    {
        const char *nom[4] = { "VERDE (regulado)", "AMARILLO (regulandose)",
                               "ROJO (fuera de regulacion)", "APAGADO (motor parado)" };
        xil_printf("Regulacion: %s\n\r", nom[nuevo]);
        estado_reg = nuevo;
    }

    switch (estado_reg)
    {
        case 0:  rgb2_color(0, BRILLO_RGB, 0);          break;   // verde
        case 1:  rgb2_color(BRILLO_RGB, BRILLO_RGB, 0); break;   // amarillo
        case 2:  rgb2_color(BRILLO_RGB, 0, 0);          break;   // rojo
        default: rgb2_color(0, 0, 0);                   break;   // apagado
    }
}

void sel_iniciar(void)
{
    MY_IP_MOD_SELECT_2_mWriteReg(ADDRESS_SEL, SEL_INICIO, 1);   // pulso de inicio
    usleep(1000);
    MY_IP_MOD_SELECT_2_mWriteReg(ADDRESS_SEL, SEL_INICIO, 0);
}

/* El C ya no usa directamente los numeros de la IP, solo mira CUANTO cambian:
 *  - cursor (opcion): cada cambio = una pulsacion de - o +. El cursor propio solo recorre las
 *    opciones (nunca el titulo) y del ultimo pasa al primero (y del primero al ultimo).
 *  - reg: la IP cambia su "modo"/"pi" -> se confirma la opcion donde esta el cursor propio.
 *  - consigna, duty, Kp, Ki: cada cambio de la IP se suma a un valor propio con limite, asi que
 *    al llegar al maximo se queda ahi y la primera pulsacion de - ya baja.
 *  - 11 RUN: - / + cambian la consigna (o el duty en Manual) con el motor en marcha. */

// Una pulsacion de - o + segun como cambia el cursor de la IP: +1, -1 o 0
int paso_ip(int nuevo, int ant)
{
    int d = nuevo - ant;
    if (d == 0) return 0;
    if (d > 2)  return -1;              // la IP ha dado la vuelta hacia abajo (0 -> 7)
    if (d < -2) return +1;              // la IP ha dado la vuelta hacia arriba (7 -> 0)
    return d > 0 ? 1 : -1;              // aunque salte 2 (rebote), cuenta como una
}

// Teclado del terminal: paro, rearme y mandos del Tetris
void leer_teclado(float temperatura)
{
    if (!XUartPs_IsReceiveData(UART_BASE)) return;
    char c = XUartPs_RecvByte(UART_BASE);
    switch (c)
    {
        case 'v': if (estado == 1) vis01 = (vis01 + 1) % N_VIS01; break;  // siguiente pantalla del 01
        case 'x': p_sel = 1; break;                                       // Tetris: girar
        case 'n': p_nueva = 1; break;
        case '-': p_menos = 1; break;
        case '+': p_mas = 1; break;
        case 'p':
            paro_manual = !paro_manual;
            xil_printf(paro_manual ? "PARO manual\n\r" : "MARCHA\n\r");
            break;
        case 'r':
            if (paro_temp && temperatura < T_PARO - T_HISTERESIS) { paro_temp = 0; xil_printf("Rearmado\n\r"); }
            else if (paro_temp) xil_printf("Aun caliente, espera a bajar de %d C\n\r", (int)(T_PARO - T_HISTERESIS));
            break;
        default: break;
    }
}

// Invierte una pagina entera (barra blanca con letras negras)
void fb_invertir(int pag)
{
    for (int x = 0; x < GRAF_ANCHO; x++) fb[pag][x] ^= 0xFF;
}

const u8 *icono_regulacion(void)
{
    switch (estado_reg)
    {
        case 0:  return ICO_OK;      // regulado
        case 1:  return ICO_ONDA;    // regulandose
        case 2:  return ICO_AVISO;   // fuera de regulacion
        default: return ICO_STOP;    // parado
    }
}

// Envia una pagina entera (128 columnas) a la OLED. Devuelve 0 si ha ido bien.
int oled_pagina(int pag, u8 *datos)
{
    u8 cmd[4] = { 0x00, (u8)(0xB0 | pag), 0x00, 0x10 };
    u8 buf[GRAF_ANCHO + 1];
    buf[0] = 0x40;
    for (int x = 0; x < GRAF_ANCHO; x++) buf[x + 1] = datos[x];
    if (iic_tx_seguro(IIC_BASE_ADDRESS, ADDRESS_OLED, cmd, 4)) return -1;
    return iic_tx_seguro(IIC_BASE_ADDRESS, ADDRESS_OLED, buf, GRAF_ANCHO + 1);
}

void pantalla_modo_sel(void)                 // 00 v0
{
    const char *txt[5] = { "STOP", "Manual", "A1 Consigna", "A2 Temperatura", "A3 Ultrasonidos" };
    fb_cabecera(ICO_APP, "MODO", 2, 0, 1);
    for (int m = 0; m < 5; m++) lista_opcion(9 + 9 * m, txt[m], m == cur_modo, m == modo);
    fb_pie("-/+ mover  reg = OK");
}

void pantalla_modo_conf(void)                // 00 v1
{
    char a[12], b[12];
    fb_cabecera(ICO_APP, "AJUSTE MODO", 2, 1, 1);
    snprintf(a, sizeof(a), "%d", duty_man);
    snprintf(b, sizeof(b), "%d", sp_fija);
    tarjeta(10, "Duty",     a, "%",   campo_conf == 0);
    tarjeta(32, "Consigna", b, "rpm", campo_conf == 1);
    fb_pie("-/+ valor  reg campo");
}

void pantalla_pi_sel(void)                   // 10 v0
{
    char t[24];
    fb_cabecera(ICO_PI, "PI", 2, 0, 1);
    for (int s = 0; s < 4; s++) lista_opcion(9 + 9 * s, PI_NOM[s], s == cur_pi, s == pi_sel);
    snprintf(t, sizeof(t), "Kp %.2f   Ki %.2f", kp, ki);
    fb_texto_centro(44, t);
    fb_pie("-/+ mover  reg = OK");
}

void pantalla_pi_conf(void)                  // 10 v1
{
    char a[12], b[12], t[24];
    fb_cabecera(ICO_PI, "AJUSTE PI", 2, 1, 1);
    snprintf(a, sizeof(a), "%.2f", kp_custom);
    snprintf(b, sizeof(b), "%.1f", ki_custom);
    tarjeta(10, "Kp", a, "", campo_pi == 0);
    tarjeta(32, "Ki", b, "", campo_pi == 1);
    if (pi_sel == 3) fb_pie("-/+ valor  reg campo");
    else { snprintf(t, sizeof(t), "Activo: %s", PI_CORTO[pi_sel]); fb_pie(t); }
}

void pantalla_valores(void)                  // 11 v0
{
    char t[24];
    fb_cabecera(ICO_RUN, "VALORES", 4, 0, 1);

    // rpm en grande
    if (o_rpm >= 100 || o_rpm <= -10) snprintf(t, sizeof(t), "%d", (int)o_rpm);
    else                              snprintf(t, sizeof(t), "%.1f", o_rpm);
    fb_texto_grande(2, 10, t);
    fb_texto_xy(2 + 12 * (int)strlen(t) + 2, 17, "rpm");
    snprintf(t, sizeof(t), "SP %d", o_sp);       fb_texto_der(126, 10, t);
    snprintf(t, sizeof(t), "e%+.1f", o_err);     fb_texto_der(126, 19, t);

    // barras: duty, intensidad y temperatura
    snprintf(t, sizeof(t), "%d%%", o_duty);
    fila_barra(29, "Duty", o_duty / 100.0f, t);

    if (o_i < 1000) snprintf(t, sizeof(t), ".%03dA", (int)(o_i + 0.5f));
    else            snprintf(t, sizeof(t), "%.2fA", o_i / 1000.0f);
    fila_barra(38, "I", o_i / GRAF_I_MAX, t);

    if (temp_ok) snprintf(t, sizeof(t), "%.1fC", o_temp);
    else         snprintf(t, sizeof(t), "ERR");
    fila_barra(47, "T", temp_ok ? (o_temp - 15.0f) / 30.0f : 0, t);     // escala 15..45 C
    float umbral[3] = { T_AZUL, T_VERDE, T_PARO };                       // marcas de los umbrales
    for (int k = 0; k < 3; k++)
    {
        int x = 28 + (int)((umbral[k] - 15.0f) / 30.0f * 56);
        fb_pixel(x, 46); fb_pixel(x, 54);
    }

    // abajo: distancia y modo, o PARO MANUAL
    if (paro_manual)
    {
        fb_texto_centro(56, "PARO MANUAL (p)");
        fb_invertir_zona(16, 55, 111, 63);
    }
    else
    {
        const char *corto[5] = { "STOP", "Manual", "A1", "A2", "A3" };
        snprintf(t, sizeof(t), "Dist %.0fcm", o_dist);  fb_texto_xy(2, 56, t);
        fb_texto_der(126, 56, corto[modo]);
    }
}

void pantalla_pi_run(void)                   // 11 v1
{
    char t[24];
    const char *reg[4] = { "REGULADO", "AJUSTANDO", "FUERA REG", "PARADO" };
    fb_cabecera(ICO_RUN, "PI ACTIVO", 4, 1, 1);
    fb_texto_xy(2, 10, PI_NOM[pi_sel]);
    snprintf(t, sizeof(t), "Kp %.2f  Ki %.2f", kp, ki);   fb_texto_xy(2, 19, t);
    for (int x = 2; x < 126; x += 2) fb_pixel(x, 28);

    snprintf(t, sizeof(t), "Esc %d>%d", esc_sp_ini, esc_sp_fin);   fb_texto_xy(2, 31, t);
    if (estado_reg >= 0)
    {
        int w = 6 * (int)strlen(reg[estado_reg]);
        fb_texto_der(124, 31, reg[estado_reg]);
        fb_invertir_zona(124 - w - 1, 30, 126, 38);
    }
    snprintf(t, sizeof(t), "%.1f %%", ind_mp);         fila_dato(40, "Sobreosc.", t);
    if (ind_ts >= 1000) snprintf(t, sizeof(t), "%.2f s", ind_ts / 1000.0f);
    else                snprintf(t, sizeof(t), "%d ms", ind_ts);
    fila_dato(48, "T. estab.", t);
    if (ind_valido) snprintf(t, sizeof(t), "%+.2f rpm", ind_ess);
    else            snprintf(t, sizeof(t), "midiendo");
    fila_dato(56, "E. perm.", t);
}

void pantalla_mod_sp(void)                   // 11 v2: velocimetro + respuesta al escalon
{
    char t[24];
    const int cx = 28, cy = 62, r = 25;          // velocimetro (mas pequeno, a la izquierda)
    fb_cabecera(ICO_RUN, "CONSIGNA", 4, 2, 1);

    switch (modo)                                     // de donde sale la consigna
    {
        case M_MAN: snprintf(t, sizeof(t), "Manual  duty %d%%", duty_man); break;
        case M_A1:  snprintf(t, sizeof(t), "A1  fija %d rpm", sp_fija); break;
        case M_A2:  if (temp_ok) snprintf(t, sizeof(t), "A2  T %.1fC (%d-%d)", o_temp, (int)T_A2_MIN, (int)T_A2_MAX);
                    else         snprintf(t, sizeof(t), "A2  T ERR -> SP 0");
                    break;
        case M_A3:  snprintf(t, sizeof(t), "A3  %.1fcm (%d-%d)", o_dist, (int)D_A3_MIN, (int)D_A3_MAX); break;
        default:    snprintf(t, sizeof(t), "STOP  motor parado"); break;
    }
    fb_texto_xy(2, 10, t);

    // rpm y consigna encima del velocimetro
    if (o_rpm >= 100) snprintf(t, sizeof(t), "%drpm", (int)o_rpm);
    else              snprintf(t, sizeof(t), "%.1frpm", o_rpm);
    fb_texto_xy(2, 20, t);
    snprintf(t, sizeof(t), "SP %d", o_sp);
    fb_texto_xy(2, 28, t);

    // arco y marcas cada 10 rpm (escala 0..GRAF_RPM_MAX)
    int x, y, x2, y2;
    for (int a = 0; a <= 180; a += 3) { gauge_punto(cx, cy, r, a, &x, &y); fb_pixel(x, y); }
    for (int v = 0; v <= (int)GRAF_RPM_MAX; v += 10)
    {
        float a = v * 180.0f / GRAF_RPM_MAX;
        gauge_punto(cx, cy, r - 3, a, &x, &y); gauge_punto(cx, cy, r, a, &x2, &y2);
        fb_linea(x, y, x2, y2);
    }
    // consigna: marca gruesa en el borde
    float a_sp = recortar((float)o_sp, 0, GRAF_RPM_MAX) * 180.0f / GRAF_RPM_MAX;
    for (int d = -2; d <= 2; d += 2)
    {
        gauge_punto(cx, cy, r - 7, a_sp + d, &x, &y); gauge_punto(cx, cy, r + 1, a_sp + d, &x2, &y2);
        fb_linea(x, y, x2, y2);
    }
    // aguja: rpm
    float a_rpm = recortar(o_rpm, 0, GRAF_RPM_MAX) * 180.0f / GRAF_RPM_MAX;
    gauge_punto(cx, cy, r - 5, a_rpm, &x, &y);
    fb_linea(cx, cy, x, y);
    fb_linea(cx + 1, cy, x + 1, y);
    for (int dx = -2; dx <= 2; dx++) for (int dy = -2; dy <= 0; dy++) fb_pixel(cx + dx, cy + dy);   // eje

    // derecha: respuesta al ultimo escalon (consigna a puntos, rpm continua)
    dibujar_escalon(58, 19, 127, 63);
}

void pantalla_control01(float distancia_cm)    // 01 v1..v4 (pot o distancia -> rpm o duty)
{
    char t[24];
    float f = ctrl01_fraccion(distancia_cm);
    const char *nom[N_VIS01] = { "", "POT > RPM", "POT > DUTY", "DIST > RPM", "DIST > DUTY" };
    fb_cabecera(ctrl01_pot ? ICO_POT : ICO_DIST, nom[vis01], N_VIS01, vis01, 1);

    // izquierda: lo que se manda al motor, en grande
    fb_texto_xy(2, 11, ctrl01_duty ? "Duty pedido" : "Consigna");
    if (ctrl01_duty) snprintf(t, sizeof(t), "%d", (int)(f * 100 + 0.5f));
    else             snprintf(t, sizeof(t), "%d", o_sp);
    fb_texto_grande(2, 21, t);
    fb_texto_xy(2 + 12 * (int)strlen(t) + 2, 28, ctrl01_duty ? "%" : "rpm");

    // derecha: la entrada
    fb_texto_der(126, 11, ctrl01_pot ? "Pot" : "Dist");
    if (ctrl01_pot) snprintf(t, sizeof(t), "%d%%", (int)(f * 100 + 0.5f));
    else            snprintf(t, sizeof(t), "%.1fcm", o_dist);
    fb_texto_der(126, 21, t);

    // barra de la entrada con su escala
    fb_marco(2, 38, 125, 45);
    int xf = 4 + (int)(recortar(f, 0, 1) * 119);
    if (f > 0) for (int x = 4; x <= xf; x++) fb_linea_v(x, 40, 43);
    if (ctrl01_pot) { fb_texto_xy(2, 47, "0"); fb_texto_der(125, 47, "100%"); }
    else
    {
        snprintf(t, sizeof(t), "%dcm", (int)D_A3_MIN); fb_texto_xy(2, 47, t);
        snprintf(t, sizeof(t), "%dcm", (int)D_A3_MAX); fb_texto_der(125, 47, t);
    }

    // abajo: lo que hace el motor
    snprintf(t, sizeof(t), "RPM %.1f  duty %d%%", o_rpm, o_duty);
    fb_texto_centro(56, t);
}

// Aviso a pantalla completa (tapa cualquier pantalla mientras dure el paro)
void pantalla_paro_temp(int parpadeo)
{
    char t[24];
    fb_marco(0, 0, 127, 63);
    fb_marco(2, 2, 125, 61);
    fb_icono(14, 8, ICO_TERM);
    fb_icono(106, 8, ICO_TERM);
    fb_texto_grande(40, 6, "PARO");
    fb_texto_centro(25, "TEMPERATURA");
    if (temp_ok) snprintf(t, sizeof(t), "T = %.1f C", o_temp);
    else         snprintf(t, sizeof(t), "T = ERR");
    fb_texto_centro(36, t);
    snprintf(t, sizeof(t), "Rearma solo a <%d C", (int)(T_PARO - T_HISTERESIS));
    fb_texto_centro(48, t);
    if (parpadeo) fb_invertir_zona(0, 0, 127, 63);
}

void pantalla_dibujar(void)
{
    static u32 tic = 0;
    tic++;
    fb_borrar();
    if (paro_temp) pantalla_paro_temp((tic / 5) % 2);      // parpadea cada 0,5 s
    else switch (estado)
    {
        case 0: if (vis == 0) pantalla_modo_sel(); else pantalla_modo_conf(); break;
        case 1: if (vis01 == 0) pantalla_tetris(o_rpm, o_sp); else pantalla_control01(o_dist); break;
        case 2: if (vis == 0) pantalla_pi_sel(); else pantalla_pi_conf(); break;
        case 3:
            if (vis == 0)      pantalla_valores();
            else if (vis == 1) pantalla_pi_run();
            else if (vis == 2) pantalla_mod_sp();
            else               pantalla_grafica();
            break;
    }
    fb_enviar();
}

// Guarda una muestra: consigna (rpm), velocidad (rpm), intensidad (mA), duty pedido (%) y duty real (%)
void historico_meter(float sp, float rpm, float corriente, float duty_pct, float duty_real)
{
    h_total++;
    duty_real = recortar(duty_real, 0, 100);
    sp        = recortar(sp, 0, 1000);           // valores raros fuera (no cuelgan la grafica)
    rpm       = recortar(rpm, 0, 1000);
    corriente = recortar(corriente, 0, 5000);
    duty_pct  = recortar(duty_pct, 0, 100);
    if (h_n < GRAF_ANCHO)
    {
        h_sp[h_n] = sp; h_rpm[h_n] = rpm; h_i[h_n] = corriente; h_duty[h_n] = duty_pct; h_dmed[h_n] = duty_real; h_n++;
    }
    else
    {
        for (int x = 0; x < GRAF_ANCHO - 1; x++)
        {
            h_sp[x] = h_sp[x + 1]; h_rpm[x] = h_rpm[x + 1]; h_i[x] = h_i[x + 1];
            h_duty[x] = h_duty[x + 1]; h_dmed[x] = h_dmed[x + 1];
        }
        h_sp[GRAF_ANCHO - 1] = sp; h_rpm[GRAF_ANCHO - 1] = rpm;
        h_i[GRAF_ANCHO - 1] = corriente; h_duty[GRAF_ANCHO - 1] = duty_pct; h_dmed[GRAF_ANCHO - 1] = duty_real;
    }
}

// Igual pero con escala lo..hi (para la intensidad)
int gy_rango(float v, float lo, float hi)
{
    if (!(hi > lo)) hi = lo + 1;
    v = recortar(v, lo, hi);
    return recortar_y(GY1 - (int)((v - lo) * (GY1 - GY0) / (hi - lo)));
}

void pantalla_grafica(void)                  // 11 v3
{
    char t[24];
    int por_duty = manda_duty();
    int ref_ult = h_n ? (int)((por_duty ? h_duty[h_n - 1] : h_sp[h_n - 1]) + 0.5f) : 0;

    // Enunciado: lo que se manda al motor
    if (por_duty) snprintf(t, sizeof(t), "11 GRAF DUTY %3d%%", ref_ult);
    else          snprintf(t, sizeof(t), "11 GRAF SP %3drpm", ref_ult);
    fb_texto(0, 0, t);
    fb_texto(19, 0, "v3");
    fb_invertir(0);

    for (int y = GY0; y <= GY1 + 1; y++) fb_pixel(GX0 - 1, y);          // ejes
    for (int x = GX0 - 1; x <= GX1; x++) fb_pixel(x, GY1 + 1);

    // Leyenda (izquierda)
    fb_texto(0, 2, por_duty ? "Dref" : "SP");   leyenda_linea(0, 26);
    fb_texto(0, 4, por_duty ? "Duty" : "RPM");  leyenda_linea(1, 42);
    fb_texto(0, 6, "A");                         leyenda_linea(2, 58);

    // Escalas: rpm 0..GRAF_RPM_MAX, duty 0..100 %, intensidad automatica
    float max_ref = por_duty ? 100.0f : GRAF_RPM_MAX;
    int ancho = GX1 - GX0 + 1;
    int ini = h_n > ancho ? h_n - ancho : 0;

    float i_lo = GRAF_I_MIN, i_hi = GRAF_I_MAX;                // escala fija de la intensidad

    // Curvas
    int y_ant = -1, y_ref = GY1, y_med = GY1, y_i = GY1;
    for (int k = ini; k < h_n; k++)
    {
        int x = GX0 + (k - ini);
        u32 n = h_total - h_n + k;              // numero de muestra: los dibujos se desplazan con ella
        if ((n % 10) == 0) { fb_pixel(x, GY1); fb_pixel(x, GY1 - 1); }  // marca de tiempo cada 2 s

        y_ref = gy(por_duty ? h_duty[k] : h_sp[k], max_ref);             // consigna: puntos
        if (punto_linea(0, n)) fb_pixel(x, y_ref);

        y_i = gy_rango(h_i[k], i_lo, i_hi);                              // intensidad: guion-punto
        if (punto_linea(2, n)) fb_pixel(x, y_i);

        y_med = gy(por_duty ? h_dmed[k] : h_rpm[k], max_ref);            // medida continua
        if (y_ant >= 0)
        {
            int a = y_ant < y_med ? y_ant : y_med, b = y_ant < y_med ? y_med : y_ant;
            for (int yy = a; yy <= b; yy++) fb_pixel(x, yy);
        }
        else fb_pixel(x, y_med);
        y_ant = y_med;
    }

    // Valores a la derecha, a la altura de su linea (sin pisarse)
    char v[3][8];
    int yy[3] = { y_ref - 3, y_med - 3, y_i - 3 };
    float med_ult = h_n ? (por_duty ? h_dmed[h_n - 1] : h_rpm[h_n - 1]) : 0;
    float i_ult   = h_n ? h_i[h_n - 1] : 0;
    snprintf(v[0], sizeof(v[0]), "%d", ref_ult);
    if (por_duty || med_ult >= 100) snprintf(v[1], sizeof(v[1]), "%d", (int)(med_ult + 0.5f));
    else                            snprintf(v[1], sizeof(v[1]), "%.1f", med_ult);
    if (i_ult < 1000) snprintf(v[2], sizeof(v[2]), ".%03d", (int)(i_ult + 0.5f));      // 138 mA -> .138
    else              snprintf(v[2], sizeof(v[2]), "%.2f", i_ult / 1000.0f);         // 1.23 A
    int orden[3] = { 0, 1, 2 };                                // ordenar de arriba a abajo
    for (int a = 0; a < 2; a++)
        for (int b = 0; b < 2 - a; b++)
            if (yy[orden[b]] > yy[orden[b + 1]]) { int tmp = orden[b]; orden[b] = orden[b + 1]; orden[b + 1] = tmp; }
    int y_min = GY0 - 1;
    for (int a = 0; a < 3; a++)                                // separar 8 pixeles como minimo
    {
        if (yy[orden[a]] < y_min) yy[orden[a]] = y_min;
        y_min = yy[orden[a]] + 8;
    }
    int exceso = yy[orden[2]] - (63 - 7);                       // si el de abajo se sale, subir todos
    if (exceso > 0) for (int a = 0; a < 3; a++) yy[a] -= exceso;
    for (int a = 0; a < 3; a++) fb_texto_xy(GX1 + 3, yy[a], v[a]);
}

void captura_nueva(int sp_ini, int sp_fin, float rpm)
{
    cap_ini = sp_ini; cap_obj = sp_fin;
    cap_n = 0; cap_paso = 1; cap_cuenta = 0; cap_dentro = 0;
    cap_fin = (sp_ini == sp_fin);
    if (!cap_fin) cap[cap_n++] = recortar(rpm, 0, 1000);
}

// Cada periodo: guarda las rpm hasta que el motor se estabiliza en la consigna
void captura_meter(float rpm)
{
    if (cap_fin) return;
    if (++cap_cuenta < cap_paso) return;
    cap_cuenta = 0;
    if (cap_n == CAP_N)                              // lleno: una de cada 2 para que quepa mas tiempo
    {
        if (cap_paso >= 4) { cap_fin = 1; return; }  // mas de 25 s: se para aqui
        for (int i = 0; i < CAP_N / 2; i++) cap[i] = cap[2 * i];
        cap_n = CAP_N / 2;
        cap_paso *= 2;
    }
    cap[cap_n++] = recortar(rpm, 0, 1000);

    float banda = BANDA_REG_PCT * cap_obj;           // la misma banda que el LED verde
    if (banda < BANDA_REG_RPM) banda = BANDA_REG_RPM;
    float e = cap_obj - rpm;
    if (e <= banda && e >= -banda)
    {
        cap_dentro += cap_paso;
        if (cap_dentro * PERIODO_MS >= T_ESTABLE_MS) cap_fin = 1;   // estabilizado: se congela
    }
    else cap_dentro = 0;
}

// Dibuja la respuesta al escalon en el recuadro (x0,y0)-(x1,y1):
//   consigna = linea de puntos, rpm = linea continua, escala vertical automatica
void dibujar_escalon(int x0, int y0, int x1, int y1)
{
    char t[16];
    fb_marco(x0, y0, x1, y1);
    int ax0 = x0 + 2, ax1 = x1 - 2, ay0 = y0 + 2, ay1 = y1 - 2;
    if (cap_n < 2) { fb_texto_der(ax1, ay0 + (ay1 - ay0) / 2 - 4, "esperando"); return; }

    // escala vertical: de lo mas bajo a lo mas alto (consignas y rpm), con un poco de margen
    float lo = cap_ini < cap_obj ? cap_ini : cap_obj, hi = cap_ini > cap_obj ? cap_ini : cap_obj;
    for (int i = 0; i < cap_n; i++) { if (cap[i] < lo) lo = cap[i]; if (cap[i] > hi) hi = cap[i]; }
    float margen = (hi - lo) * 0.08f;
    if (margen < 1) margen = 1;
    lo -= margen; hi += margen;
    #define ESC_Y(v) (ay1 - (int)(((v) - lo) * (ay1 - ay0) / (hi - lo) + 0.5f))

    // consigna (puntos)
    int ysp = ESC_Y(cap_obj);
    for (int x = ax0; x <= ax1; x += 2) fb_pixel(x, ysp);

    // rpm (continua). Mientras mide, 1 pixel por muestra; al acabar se estira a todo el ancho
    int div = cap_fin ? cap_n - 1 : CAP_N - 1;
    int xa = ax0, ya = ESC_Y(cap[0]);
    for (int i = 1; i < cap_n; i++)
    {
        int x = ax0 + i * (ax1 - ax0) / div, y = ESC_Y(cap[i]);
        fb_linea(xa, ya, x, y);
        xa = x; ya = y;
    }

    // texto en la esquina libre: subida -> abajo a la derecha, bajada -> arriba a la derecha
    if (!cap_fin) snprintf(t, sizeof(t), "midiendo");
    else if (ind_ts >= 1000) snprintf(t, sizeof(t), "Mp%d%% %.1fs", (int)(ind_mp + 0.5f), ind_ts / 1000.0f);
    else          snprintf(t, sizeof(t), "Mp%d%% %dms", (int)(ind_mp + 0.5f), ind_ts);
    fb_texto_der(ax1, cap_obj >= cap_ini ? ay1 - 7 : ay0, t);
}

int tt_objetivo(float pot)
{
    int cmin = 3, cmax = 0;
    for (int r = 0; r < 4; r++)
        for (int c = 0; c < 4; c++)
            if (tt_celda(tt_p, tt_rot, r, c)) { if (c < cmin) cmin = c; if (c > cmax) cmax = c; }
    int xmin = -cmin, xmax = TT_W - 1 - cmax;
    if (TT_POT_INVERTIR) pot = 1.0f - pot;
    int x = xmin + (int)(pot * (xmax - xmin + 1));
    if (x > xmax) x = xmax;
    if (x < xmin) x = xmin;
    return x;
}

// Gira la pieza: dir = +1 derecha (horario), -1 izquierda. Si choca, prueba una columna al lado.
void tt_girar(int dir)
{
    int nr = (tt_rot + dir + 4) & 3;
    if (!tt_choca(tt_p, nr, tt_x, tt_y))          tt_rot = nr;
    else if (!tt_choca(tt_p, nr, tt_x - 1, tt_y)) { tt_rot = nr; tt_x--; }
    else if (!tt_choca(tt_p, nr, tt_x + 1, tt_y)) { tt_rot = nr; tt_x++; }
}

// Detecta el gesto con el pot SIN filtrar (p: 0 = izquierda ... 1 = derecha).
// Devuelve +1 (fue a la derecha y volvio), -1 (fue a la izquierda y volvio) o 0.
int tt_gesto_giro(float p)
{
    static float h[TT_GIRO_VENTANA];
    static int n = 0;

    if (n < TT_GIRO_VENTANA) h[n++] = p;
    else
    {
        for (int i = 0; i < TT_GIRO_VENTANA - 1; i++) h[i] = h[i + 1];
        h[TT_GIRO_VENTANA - 1] = p;
    }
    if (n < 3) return 0;

    // punto mas a la derecha (M) y mas a la izquierda (m) de la ventana, sin contar el ultimo
    int M = 0, m = 0;
    for (int i = 1; i < n - 1; i++)
    {
        if (h[i] > h[M]) M = i;
        if (h[i] < h[m]) m = i;
    }
    // derecha y vuelta: antes de M estaba 20 grados mas a la izquierda y ahora ha vuelto 20 grados
    float ini_d = h[0];
    for (int i = 0; i <= M; i++) if (h[i] < ini_d) ini_d = h[i];
    int der = (h[M] - ini_d >= TT_GIRO_ANGULO) && (h[M] - p >= TT_GIRO_ANGULO);
    // izquierda y vuelta
    float ini_i = h[0];
    for (int i = 0; i <= m; i++) if (h[i] > ini_i) ini_i = h[i];
    int izq = (ini_i - h[m] >= TT_GIRO_ANGULO) && (p - h[m] >= TT_GIRO_ANGULO);

    int dir = 0;
    if (der && izq) dir = (M < m) ? +1 : -1;      // los dos: manda el que empezo antes
    else if (der)   dir = +1;
    else if (izq)   dir = -1;
    if (dir) { h[0] = p; n = 1; }                 // empezar de cero: un gesto = un giro
    return dir;
}

// Un paso del juego (cada PERIODO_MS, solo en el estado 01)
void tt_paso(float pot)
{
    float pc = TT_POT_INVERTIR ? 1.0f - pot_crudo : pot_crudo;
    int giro = tt_gesto_giro(pc);                        // gesto con el pot
    if (p_sel) giro = +1;                                // tecla x = girar a la derecha

    if (p_nueva) { tt_nueva_partida(); return; }
    if (tt_fin)                                          // GAME OVER: nueva partida sola a los 8 s
    {
        tt_ms_fin += PERIODO_MS;
        if (tt_ms_fin >= TT_GO_MS || giro) tt_nueva_partida();    // o con el gesto
        return;
    }

    if (giro) tt_girar(giro);

    int obj = tt_objetivo(pot);                          // mover hacia el potenciometro
    for (int k = 0; k < 2; k++)
    {
        if (tt_x < obj && !tt_choca(tt_p, tt_rot, tt_x + 1, tt_y)) tt_x++;
        else if (tt_x > obj && !tt_choca(tt_p, tt_rot, tt_x - 1, tt_y)) tt_x--;
    }
    if (p_mas)                                           // caer del todo
    {
        while (!tt_choca(tt_p, tt_rot, tt_x, tt_y + 1)) { tt_y++; tt_puntos += 2; }
        tt_fijar();
        return;
    }
    int intervalo = p_menos ? PERIODO_MS : tt_intervalo();   // '-' = bajar rapido
    tt_cuenta += PERIODO_MS;                             // ms acumulados desde la ultima fila
    if (tt_cuenta >= intervalo)
    {
        tt_cuenta -= intervalo;
        if (tt_cuenta > intervalo) tt_cuenta = 0;
        if (!tt_choca(tt_p, tt_rot, tt_x, tt_y + 1)) tt_y++;
        else tt_fijar();
    }
}

void pantalla_game_over(void)
{
    char t[24];
    for (int x = 0; x < GRAF_ANCHO; x++) { fb_pixel(x, 0); fb_pixel(x, 63); }      // marco
    for (int y = 0; y < 64; y++)        { fb_pixel(0, y); fb_pixel(127, y); }
    if ((tt_ms_fin / 500) % 2 == 0) fb_texto_grande(10, 3, "GAME OVER");             // parpadea
    snprintf(t, sizeof(t), "Puntos  %d", tt_puntos);                 fb_texto(2, 3, t);
    snprintf(t, sizeof(t), "Lineas  %d  Niv %d", tt_lineas, tt_nivel); fb_texto(2, 4, t);
    snprintf(t, sizeof(t), "Record  %d", tt_record);                 fb_texto(2, 5, t);
    snprintf(t, sizeof(t), "Nueva en %d s", (TT_GO_MS - tt_ms_fin + 999) / 1000); fb_texto(2, 7, t);
}

void pantalla_tetris(float rpm, int sp)
{
    char t[24];
    if (tt_fin) { pantalla_game_over(); return; }
    int ancho = TT_W * TT_CEL, alto = TT_H * TT_CEL;
    for (int y = TT_Y0 - 1; y <= TT_Y0 + alto; y++) { fb_pixel(TT_X0 - 1, y); fb_pixel(TT_X0 + ancho, y); }
    for (int x = TT_X0 - 1; x <= TT_X0 + ancho; x++) { fb_pixel(x, TT_Y0 - 1); fb_pixel(x, TT_Y0 + alto); }
    for (int r = 0; r < TT_H; r++)
        for (int c = 0; c < TT_W; c++)
            if (tt_tab[r][c]) tt_bloque(TT_X0 + c * TT_CEL, TT_Y0 + r * TT_CEL);
    if (!tt_fin)
        for (int r = 0; r < 4; r++)
            for (int c = 0; c < 4; c++)
                if (tt_celda(tt_p, tt_rot, r, c) && tt_y + r >= 0)
                    tt_bloque(TT_X0 + (tt_x + c) * TT_CEL, TT_Y0 + (tt_y + r) * TT_CEL);

    // Panel derecho
    fb_texto_xy(44, 0, "TETRIS");
    fb_puntos(N_VIS01, 0);
    fb_invertir_zona(38, 0, GRAF_ANCHO - 1, 7);
    snprintf(t, sizeof(t), "%d", tt_puntos);   fb_texto_xy(42, 11, "Pts"); fb_texto_der(126, 11, t);
    snprintf(t, sizeof(t), "%d", tt_lineas);   fb_texto_xy(42, 20, "Lin"); fb_texto_der(126, 20, t);
    snprintf(t, sizeof(t), "%d", tt_nivel);    fb_texto_xy(42, 29, "Niv"); fb_texto_der(126, 29, t);
    fb_texto_xy(42, 41, "Sig");
    fb_marco(66, 36, 83, 51);
    for (int r = 0; r < 4; r++)
        for (int c = 0; c < 4; c++)
            if (tt_celda(tt_sig, 0, r, c)) tt_bloque(69 + c * TT_CEL, 38 + r * TT_CEL);
    snprintf(t, sizeof(t), "SP%d R%.1f", sp, rpm);   fb_texto_xy(42, 56, t);
}
