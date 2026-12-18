library IEEE;
use IEEE.std_logic_1164.all;
use IEEE.numeric_std.all;

entity my_dc is
port(
    clk:          in  std_logic;
    reset:        in  std_logic;
    direccion:    in  std_logic;
    duty_cycle:     in  std_logic_vector (31 downto 0);   -- antes (6 downto 0), ahora viene de fuera
    freq_pwm:       in  std_logic_vector (16 downto 0);
    pwm_dc_motor:   out std_logic_vector (1 downto 0);
    error_dc:       out std_logic;
    duty_cycle_out: out std_logic_vector (31 downto 0)    -- NUEVA: copia del duty_cycle
);
end my_dc;

architecture Behavioral of my_dc is
signal pwm: std_logic;
signal contador_base: integer range 0 to 100000000;
signal pwm_tope: integer range 0 to 100000000;
type estado_pwm_nombre is (START, DUTY_0, DUTY_NO_0, PWM_1, PWM_0);
signal estado_pwm: estado_pwm_nombre;
signal frecuencia_pwm_flancos: integer range 0 to 100000000;
signal duty_cycle_entero: integer range 0 to 100;
signal duty_reg:         integer range 0 to 100;          -- duty registrado (corta camino)
signal cociente_x_duty:  integer range 0 to 6553500;      -- etapa intermedia del producto

-- Component del divider: 16 / 16 / 32 bits (tal como está generado)
component div_gen_0 IS
  PORT (
    aclk                   : IN  STD_LOGIC;
    s_axis_divisor_tvalid  : IN  STD_LOGIC;
    s_axis_divisor_tdata   : IN  STD_LOGIC_VECTOR(15 DOWNTO 0);
    s_axis_dividend_tvalid : IN  STD_LOGIC;
    s_axis_dividend_tdata  : IN  STD_LOGIC_VECTOR(15 DOWNTO 0);
    m_axis_dout_tvalid     : OUT STD_LOGIC;
    m_axis_dout_tdata      : OUT STD_LOGIC_VECTOR(31 DOWNTO 0)
  );
end component;

-- Señales del divider
type estado_div_t is (DIV_INI, DIV_WAIT);
signal estado_div:      estado_div_t;
signal dividendo:       std_logic_vector(15 downto 0);
signal divisor:         std_logic_vector(15 downto 0);
signal div_valid:       std_logic;
signal resultado:       std_logic_vector(31 downto 0);
signal resultado_valid: std_logic;
signal cociente:        integer range 0 to 65535;      -- q = 50000 / freq

begin

-- Sentido de giro
process(direccion, pwm)
begin
    if direccion = '0' then
        pwm_dc_motor(0) <= pwm;
        pwm_dc_motor(1) <= '0';
    else
        pwm_dc_motor(1) <= pwm;
        pwm_dc_motor(0) <= '0';
    end if;
end process;

-- Control del duty cycle
process(duty_cycle)
begin
    if unsigned(duty_cycle) <= 100 then
        duty_cycle_entero <= to_integer(unsigned(duty_cycle(6 downto 0)));  -- <=100, basta con 7 bits
        error_dc <= '0';
    else
        duty_cycle_entero <= 0;
        error_dc <= '1';
    end if;
end process;

-- Instancia del divider
div_gen_0_inst: div_gen_0
  PORT MAP (
    aclk                   => clk,
    s_axis_divisor_tvalid  => div_valid,
    s_axis_divisor_tdata   => divisor,
    s_axis_dividend_tvalid => div_valid,
    s_axis_dividend_tdata  => dividendo,
    m_axis_dout_tvalid     => resultado_valid,
    m_axis_dout_tdata      => resultado
  );

-- FSM del divider: calcula q = 50000 / freq una y otra vez
process(clk, reset)
begin
    if reset = '1' then
        estado_div <= DIV_INI;
        div_valid  <= '0';
        cociente   <= 0;
    elsif rising_edge(clk) then
        case estado_div is
            when DIV_INI =>
                dividendo  <= std_logic_vector(to_unsigned(50000, 16));
                divisor    <= freq_pwm(15 downto 0);    -- freq hasta 65535 Hz
                div_valid  <= '1';
                estado_div <= DIV_WAIT;
            when DIV_WAIT =>
                div_valid <= '0';
                if resultado_valid = '1' then
                    cociente   <= to_integer(unsigned(resultado(31 downto 16)));  -- cociente: bits altos
                    estado_div <= DIV_INI;
                end if;
        end case;
    end if;
end process;

-- Sin divisiones: solo multiplicaciones
-- Multiplicaciones registradas: parte el camino largo en dos ciclos
process(clk, reset)
begin
    if reset = '1' then
        frecuencia_pwm_flancos <= 0;
        pwm_tope               <= 0;
        duty_reg               <= 0;
        cociente_x_duty        <= 0;
    elsif rising_edge(clk) then
        -- etapa 1: registrar el duty y hacer UN producto
        duty_reg               <= duty_cycle_entero;
        cociente_x_duty        <= cociente * duty_reg;
        -- etapa 2: el otro producto
        frecuencia_pwm_flancos <= 2000 * cociente;
        pwm_tope               <= 20 * cociente_x_duty;
    end if;
end process;


-- FSM del PWM
process(clk, reset)
begin
    if reset = '1' then
        estado_pwm <= START;
    elsif rising_edge(clk) then
        case estado_pwm is
            when START =>
                contador_base <= 0;
                if duty_cycle_entero = 0 then
                    estado_pwm <= DUTY_0;
                else
                    estado_pwm <= DUTY_NO_0;
                end if;
            when DUTY_0 =>
                contador_base <= 1;
                estado_pwm <= PWM_0;
            when DUTY_NO_0 =>
                contador_base <= 1;
                estado_pwm <= PWM_1;
            when PWM_0 =>
                contador_base <= contador_base + 1;
                if contador_base < frecuencia_pwm_flancos then
                    estado_pwm <= PWM_0;
                else
                    if duty_cycle_entero = 0 then
                        estado_pwm <= DUTY_0;
                    else
                        estado_pwm <= DUTY_NO_0;
                    end if;
                end if;
            when PWM_1 =>
                contador_base <= contador_base + 1;
                if contador_base >= pwm_tope then   -- antes '=': si el duty baja con el contador ya pasado, nunca coincidia
                    if duty_cycle_entero = 100 then
                        estado_pwm <= DUTY_NO_0;
                    else
                        estado_pwm <= PWM_0;
                    end if;
                else
                    estado_pwm <= PWM_1;
                end if;
            when others =>
                estado_pwm <= START;
                contador_base <= 0;
        end case;
    end if;
end process;

-- Salida del duty cycle (NUEVA)
duty_cycle_out <= duty_cycle;

-- Salida pwm (Moore)
process(estado_pwm)
begin
    case estado_pwm is
        when START     => pwm <= '0';
        when DUTY_0    => pwm <= '0';
        when DUTY_NO_0 => pwm <= '1';
        when PWM_0     => pwm <= '0';
        when PWM_1     => pwm <= '1';
        when others    => pwm <= '0';
    end case;
end process;

end Behavioral;