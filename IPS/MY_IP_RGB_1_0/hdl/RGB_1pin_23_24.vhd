library IEEE;
use IEEE.STD_LOGIC_1164.ALL;
use IEEE.NUMERIC_STD.ALL;

entity RGB_1pin_23_24 is
port ( 
clk: in std_logic;
reset: in std_logic;
freq_clock: in std_logic_vector (31 downto 0);
freq_pwm: in std_logic_vector (15 downto 0);
duty_cycle_color: in std_logic_vector (6 downto 0);
pwm_color: out std_logic;
terror: out std_logic
);
end RGB_1pin_23_24;

architecture Behavioral of RGB_1pin_23_24 is

signal freq_clock_entero: integer range 0 to 1000000000; --frecuencia base del clock
signal freq_pwm_entero: integer range 0 to 50000; --frecuencia base del pwm, máximo 50 kHz
signal duty_cycle_color_entero: integer range 0 to 127; -- duty cycle color

signal reloj_1MHz: integer range 0 to 10000; -- contador pulsos por 1 microsegunod reloj máximo de 10 GHz
signal pulsos_1MHz: integer range 0 to 10000; -- tope pulsos para 1 microsegundo
signal cont_micros: integer range 0 to 1000000; --contador de microsegundos para la frecuencia pwm
signal micros_pwm: integer range 0 to 1000000; -- tope microsegundos para freq de pwm, mínimo 1 Hz
signal micros_pwm_color: integer range 0 to 1000000; -- tope microsegundos para el duty cycle R

begin

-- CONVIERTO A ENTERO
freq_clock_entero<=to_integer(unsigned(freq_clock));
freq_pwm_entero<=to_integer(unsigned(freq_pwm));
duty_cycle_color_entero<=to_integer(unsigned(duty_cycle_color));

-- Calculo el número de pulsos por microsegundos para trabajar en microsegundos
pulsos_1MHz<=freq_clock_entero/1000000;
-- Calculo el número de microsegundos para la frecuencia pwm
micros_pwm<=1000000/freq_pwm_entero;
--Calculo el número de microsegundos a ON del pwm
micros_pwm_color<=(micros_pwm*duty_cycle_color_entero)/100;

process(reset, clk)
begin
if reset='1' then
    reloj_1MHz<=0;
elsif rising_edge(clk) then
    if reloj_1MHz=pulsos_1MHz-1 then
        reloj_1MHz<=0;
    else
        reloj_1MHz<=reloj_1MHz+1;    
    end if;
end if;
end process;

process(reset, clk)
begin
if reset='1' then
    cont_micros<=0;
elsif rising_edge(clk) then
    if reloj_1MHz=0 then
        if cont_micros=micros_pwm-1 then
            cont_micros<=0;
        else
            cont_micros<=cont_micros+1;    
        end if;
    end if;
end if;
end process;

process(duty_cycle_color, cont_micros, micros_pwm_color)
begin
if (duty_cycle_color_entero>100) then
    terror<='1';
    pwm_color<='0';
else
    terror<='0';
    if cont_micros<=micros_pwm_color-1 then
        pwm_color<='1';
    else
        pwm_color<='0';
    end if;
end if;
end process;   

end Behavioral;
