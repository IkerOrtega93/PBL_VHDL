library IEEE;
use IEEE.STD_LOGIC_1164.ALL;
use IEEE.NUMERIC_STD.ALL;
use IEEE.std_logic_unsigned.all;

-- =============================================================
-- Autómata de modos del ventilador
--   sw = 00 -> CONF_APP
--   sw = 11 -> EJECUCION
--   sw = 10 -> CONF_PI
--   sw = 01 -> LIBRE
-- Los botones llegan ya filtrados y cada uno actúa al soltarlo.
-- =============================================================

entity my_mod_select_2 is
    port (
        inicio    : in  std_logic;
        clk       : in  std_logic;
        sw        : in  std_logic_vector (1 downto 0);
        btn_mas   : in  std_logic;
        btn_menos : in  std_logic;
        btn_vis   : in  std_logic;
        btn_reg   : in  std_logic;
        estado    : out std_logic_vector (1 downto 0);
        opcion    : out std_logic_vector (2 downto 0);
        modo_app  : out std_logic_vector (2 downto 0);
        modo_pi   : out std_logic_vector (2 downto 0);
        menu_vis  : out std_logic_vector (2 downto 0);
        duty : out std_logic_vector (31 downto 0);
        kp : out std_logic_vector (31 downto 0);
	    ki : out std_logic_vector (31 downto 0);
        consigna  : out std_logic_vector (31 downto 0);
        pwm_pi    : in  std_logic_vector (31 downto 0);   -- PWM que viene del controlador PI
        pwm_out   : out std_logic_vector (31 downto 0)    -- PWM hacia el ventilador
    );
end my_mod_select_2;

architecture Behavioral of my_mod_select_2 is

    type estado_modos_nombre is (CONF_APP, EJECUCION, CONF_PI, LIBRE);
    signal estado_modos : estado_modos_nombre;
    signal estado_anterior : estado_modos_nombre;

    -- Valor anterior de cada botón
    signal mas_anterior   : std_logic;
    signal menos_anterior : std_logic;
    signal vis_anterior   : std_logic;
    signal reg_anterior   : std_logic;

    -- Vale 1 justo cuando se suelta el botón
    signal suelta_mas   : std_logic;
    signal suelta_menos : std_logic;
    signal suelta_vis   : std_logic;
    signal suelta_reg   : std_logic;

    -- Señales auxiliares de las salidas
    signal opcion_app_aux : std_logic_vector (2 downto 0);
    signal opcion_pi_aux  : std_logic_vector (2 downto 0);
    signal opcion_app_select_aux  : std_logic_vector (2 downto 0);
    signal opcion_pi_select_aux  : std_logic_vector (2 downto 0);
    signal modo_app_aux   : std_logic_vector (2 downto 0);
    signal modo_pi_aux    : std_logic_vector (2 downto 0);
    signal menu_vis_aux   : std_logic_vector (2 downto 0);
    signal consigna_aux   : std_logic_vector (31 downto 0);
    signal duty_aux: std_logic_vector (31 downto 0);
    signal kp_aux: std_logic_vector (31 downto 0);
    signal ki_aux: std_logic_vector (31 downto 0);
    
    -- duty cycle del motor
    signal pwm_out_aux : std_logic_vector (31 downto 0);


begin

    -- ---------------------------------------------------------
    -- 1. Guardamos el valor anterior de cada botón
    -- ---------------------------------------------------------
    process(inicio, clk)
    begin
        if inicio = '1' then
            mas_anterior   <= '0';
            menos_anterior <= '0';
            vis_anterior   <= '0';
            reg_anterior   <= '0';
        elsif rising_edge(clk) then
            mas_anterior   <= btn_mas;
            menos_anterior <= btn_menos;
            vis_anterior   <= btn_vis;
            reg_anterior   <= btn_reg;
        end if;
    end process;

    -- Botón soltado: antes valía 1 y ahora vale 0
    suelta_mas   <= mas_anterior   and not btn_mas;
    suelta_menos <= menos_anterior and not btn_menos;
    suelta_vis   <= vis_anterior   and not btn_vis;
    suelta_reg   <= reg_anterior   and not btn_reg;

    -- ---------------------------------------------------------
    -- 2. Autómata: los switches eligen el estado
    -- ---------------------------------------------------------
    process(inicio, clk)
    begin
        if inicio = '1' then
            estado_modos <= CONF_APP;
        elsif rising_edge(clk) then
            case estado_modos is

                when CONF_APP =>
                    if sw = "11" then
                        estado_modos <= EJECUCION;
                    elsif sw = "10" then
                        estado_modos <= CONF_PI;
                    elsif sw = "01" then
                        estado_modos <= LIBRE;
                    end if;

                when EJECUCION =>
                    if sw = "00" then
                        estado_modos <= CONF_APP;
                    elsif sw = "10" then
                        estado_modos <= CONF_PI;
                    elsif sw = "01" then
                        estado_modos <= LIBRE;
                    end if;

                when CONF_PI =>
                    if sw = "00" then
                        estado_modos <= CONF_APP;
                    elsif sw = "11" then
                        estado_modos <= EJECUCION;
                    elsif sw = "01" then
                        estado_modos <= LIBRE;
                    end if;

                when LIBRE =>
                    if sw = "00" then
                        estado_modos <= CONF_APP;
                    elsif sw = "11" then
                        estado_modos <= EJECUCION;
                    elsif sw = "10" then
                        estado_modos <= CONF_PI;
                    end if;

                when others =>
                    estado_modos <= CONF_APP;

            end case;
        end if;
    end process;

    -- ---------------------------------------------------------
    -- 3. Salida del estado
    -- ---------------------------------------------------------
    process(estado_modos)
    begin
        case estado_modos is
            when CONF_APP  => estado <= "00";
            when EJECUCION => estado <= "11";
            when CONF_PI   => estado <= "10";
            when LIBRE     => estado <= "01";
            when others    => estado <= "00";
        end case;
    end process;

    -- ---------------------------------------------------------
    -- 4. CONF_APP: + y - cambian la opción (0 a 5)
    --    REG la guarda en modo_app
    --    0 Stop, 1 Manual, 2 A1, 3 A2, 4 A3, 5 A4
    --
    --    CONF_APP en menu_vis_aux = 001: REG guarda y cambia la opcion (0 a 1)
    --    0 Duty, 1 consigna 
    --    opcion_app_select_aux es de 3 bits mas valores a cambiar disponibles
    -- ---------------------------------------------------------
    process(inicio, clk)
    begin
        if inicio = '1' then
            opcion_app_aux <= "000";
            opcion_app_select_aux <= "000";
            modo_app_aux   <= "000";
        elsif rising_edge(clk) then
            -- Reset del selector de parametros se puede quitar si no se necesita
            if not(estado_modos = CONF_APP and menu_vis_aux = 1) then
                opcion_app_select_aux <= "000";
            end if;
            
            if estado_modos = CONF_APP and menu_vis_aux = 0 then
                if suelta_mas = '1' then
                    if opcion_app_aux = 5 then
                        opcion_app_aux <= "000";
                    else
                        opcion_app_aux <= opcion_app_aux + 1;
                    end if;
                elsif suelta_menos = '1' then
                    if opcion_app_aux = 0 then
                        opcion_app_aux <= "101";
                    else
                        opcion_app_aux <= opcion_app_aux - 1;
                    end if;
                elsif suelta_reg = '1' then
                    modo_app_aux <= opcion_app_aux;
                end if;
            elsif estado_modos = CONF_APP and menu_vis_aux = 1 then
                if suelta_reg = '1' then
                    if opcion_app_select_aux = 1 then
                        opcion_app_select_aux <= "000";
                    else    
                        opcion_app_select_aux <= opcion_app_select_aux + 1;
                    end if;
                 end if;
            end if;
        end if;
    end process;

    -- ---------------------------------------------------------
    -- 5. CONF_PI: + y - cambian la opción (0 a 5)
    --    REG la guarda en modo_pi
    --    0 PI1, 1 PI2, 2 PI3, 3 PI4, 4 PI5, 5 PI6
    --
    --    CONF_PI en menu_vis_aux = 001: REG guarda y cambia la opcion (0 a 1)
    --    0 Kp, 1 Ki 
    --    opcion_pi_select_aux es de 3 bits mas valores a cambiar disponibles
    -- ---------------------------------------------------------
    process(inicio, clk)
    begin
        if inicio = '1' then
            opcion_pi_aux <= "000";
            opcion_pi_select_aux <= "000";
            modo_pi_aux   <= "000";
        elsif rising_edge(clk) then
        
            -- Reset del selector de parametros se puede quitar si no se necesita
            if not(estado_modos = CONF_PI and menu_vis_aux = 1) then
                opcion_pi_select_aux <= "000";
            end if;
        
            if estado_modos = CONF_PI and menu_vis_aux = 0 then
                if suelta_mas = '1' then
                    if opcion_pi_aux = 5 then
                        opcion_pi_aux <= "000";
                    else
                        opcion_pi_aux <= opcion_pi_aux + 1;
                    end if;
                elsif suelta_menos = '1' then
                    if opcion_pi_aux = 0 then
                        opcion_pi_aux <= "101";
                    else
                        opcion_pi_aux <= opcion_pi_aux - 1;
                    end if;
                elsif suelta_reg = '1' then
                    modo_pi_aux <= opcion_pi_aux;
                end if;
            elsif estado_modos = CONF_PI and menu_vis_aux = 1 then
                if suelta_reg = '1' then
                    if opcion_pi_select_aux = 1 then
                        opcion_pi_select_aux <= "000";
                    else    
                        opcion_pi_select_aux <= opcion_pi_select_aux + 1;
                    end if;
                 end if;
            end if;
        end if;
    end process;

    -- ---------------------------------------------------------
    -- 6. EJECUCION: + y - suben o bajan la consigna
    --    de 100 en 100, entre 0 y 3000
    -- ---------------------------------------------------------
    process(inicio, clk)
    begin
        if inicio = '1' then
            consigna_aux <= "00000000000000000000000000000000";
        elsif rising_edge(clk) then
            if estado_modos = EJECUCION and modo_app_aux = "010" then
                if suelta_mas = '1' then
                    if consigna_aux < 100 then
                        consigna_aux <= consigna_aux + 10;
                    end if;
                elsif suelta_menos = '1' then
                    if consigna_aux > 0 then
                        consigna_aux <= consigna_aux - 10;
                    end if;
                end if;
            elsif estado_modos = CONF_APP and menu_vis_aux = "001" and opcion_app_select_aux = "001" then
                if suelta_mas = '1' then
                    if consigna_aux < 100 then
                        consigna_aux <= consigna_aux + 10;
                    end if;
                elsif suelta_menos = '1' then
                    if consigna_aux > 0 then
                        consigna_aux <= consigna_aux - 10;
                    end if;
                end if;
            end if;
        end if;
    end process;


    ------------------------------------------------------------
    -- 6 B. EJECUCION: + y - suben o bajan el duty
    -- el duty de 10 en 10, entre 0 y 100%
    -- ---------------------------------------------------------
    process(inicio, clk)
    begin
        if inicio= '1' then
            duty_aux <= "00000000000000000000000000000000";
        elsif rising_edge(clk) then
            if estado_modos = EJECUCION and modo_app_aux = "001" then
                if suelta_mas = '1' then
                    if duty_aux < 100 then
                        duty_aux <= duty_aux + 10;
                    end if;
                elsif suelta_menos = '1' then
                    if duty_aux > 0 then
                        duty_aux <= duty_aux - 10;
                    end if;
                end if;
            elsif estado_modos = CONF_APP and menu_vis_aux = "001" and opcion_app_select_aux = "000" then
                if suelta_mas = '1' then
                    if duty_aux < 100 then
                        duty_aux <= duty_aux + 10;
                    end if;
                elsif suelta_menos = '1' then
                    if duty_aux > 0 then
                        duty_aux <= duty_aux - 10;
                    end if;
                end if;
            end if;
        end if;
    end process;


    ------------------------------------------------------------
    -- 	6 C. Lo de los registros del Kp y Ki
    -- 	
    --  Kp 0-5 con pasos de 0.1 
    --  se hace 0-50 en Vitis dividir entre 10
    --
    --  Ki 0-100 con pasos de 1
    -- ---------------------------------------------------------
    process(inicio, clk)
    begin
	if inicio= '1' then
      kp_aux <= "00000000000000000000000000000000";
      ki_aux <= "00000000000000000000000000000000";
    elsif rising_edge(clk) then
        if estado_modos = CONF_PI and menu_vis_aux = "001" and opcion_pi_select_aux = "000" then
            if suelta_mas = '1' then
                if kp_aux < 50 then
                    kp_aux <= kp_aux + 1;
                end if;
            elsif suelta_menos = '1' then
                if kp_aux > 0 then
                    kp_aux <= kp_aux - 1;
                end if;
            end if;
        elsif estado_modos = CONF_PI and menu_vis_aux = "001" and opcion_pi_select_aux = "001" then
            if suelta_mas = '1' then
                if ki_aux < 100 then
                    ki_aux <= ki_aux + 1;
                end if;
            elsif suelta_menos = '1' then
                if ki_aux > 0 then
                    ki_aux <= ki_aux - 1;
                end if;
            end if;
        end if;
    end if;

    end process;

    -- ---------------------------------------------------------
    -- 7. VIS:
    --    En MODO EJECUCION cambia el menú del OLED (0 a 4)
    --    0 Configuración, 1 Valores, 2 Parámetros PI,
    --    3 Gráficas, 4 Otros
    --    
    --    En MODO CONF_APP cambia el menu del OLED (0 a 1)
    --    0 Configuracion Mode
    --    1 Parametros Duty RPM
    --
    --    En MODO CONF_PI cambia el menu del OLED (0 a 1)
    --    0 Configuracion PI
    --    1 Parametros KP KI
    -- ---------------------------------------------------------
    process(inicio, clk)
    begin
        if inicio = '1' then
            menu_vis_aux <= "000";
            estado_anterior <= CONF_APP;
        elsif rising_edge(clk) then
            estado_anterior <= estado_modos;
            if estado_modos /= estado_anterior then
                menu_vis_aux <= "000";
            elsif suelta_vis = '1' and estado_modos=EJECUCION then
                if menu_vis_aux = 4 then
                    menu_vis_aux <= "000";
                else
                    menu_vis_aux <= menu_vis_aux + 1;
                end if;
            elsif suelta_vis ='1' and estado_modos=CONF_APP then
                if menu_vis_aux = 1 then
                    menu_vis_aux <= "000";
                else
                    menu_vis_aux <= menu_vis_aux + 1;
                end if;
            elsif suelta_vis ='1' and estado_modos=CONF_PI then
                if menu_vis_aux = 1 then
                    menu_vis_aux <= "000";
                else
                    menu_vis_aux <= menu_vis_aux + 1;
                end if;
            end if;
        end if;
    end process;

    -- ---------------------------------------------------------
    -- 8. Opción que se está mirando:
    --    la del PI en CONF_PI o el selector de KP KI 
    --    la de la app en CONF_APP o el selector de duty consigna
    -- ---------------------------------------------------------
    process(estado_modos, opcion_app_aux, opcion_pi_aux, opcion_app_select_aux, opcion_pi_select_aux, menu_vis_aux)
    begin
        case estado_modos is
            when CONF_PI =>
                if menu_vis_aux = "001" then
                    opcion <= opcion_pi_select_aux; -- 0 = Kp, 1 = Ki
                else
                    opcion <= opcion_pi_aux;
                end if;
            when CONF_APP =>
                if menu_vis_aux = "001" then
                    opcion <= opcion_app_select_aux; -- 0 = Duty, 1 = Consigna
                else
                    opcion <= opcion_app_aux;
                end if;
            when others  => opcion <= opcion_app_aux;
        end case;
    end process;

    -- ---------------------------------------------------------
    -- 11. Selector de la salida PWM (solo en EJECUCION)
    --    Manual (1)        -> PWM de los botones (duty)
    --    A1..A4 (2 a 5)    -> PWM del controlador PI
    --    Stop (0) o fuera de EJECUCION -> 0
    -- ---------------------------------------------------------
    process(inicio, clk)
    begin
        if inicio = '1' then
            pwm_out_aux <= std_logic_vector(to_unsigned(0, 32));
        elsif rising_edge(clk) then
            if estado_modos = EJECUCION then
                case modo_app_aux is
                    when "001"                         => pwm_out_aux <= duty_aux;
                    when "010" | "011" | "100" | "101" => pwm_out_aux <= pwm_pi;
                    when others                        => pwm_out_aux <= std_logic_vector(to_unsigned(0, 32));
                end case;
            else
                pwm_out_aux <= std_logic_vector(to_unsigned(0, 32));
            end if;
        end if;
    end process;

    -- ---------------------------------------------------------
    -- 9. Salidas
    -- ---------------------------------------------------------
    modo_app <= modo_app_aux;
    modo_pi  <= modo_pi_aux;
    menu_vis <= menu_vis_aux;
    consigna <= consigna_aux;
    duty <= duty_aux;
    kp <= kp_aux;
    ki <= ki_aux;
    pwm_out <= pwm_out_aux;
end Behavioral;