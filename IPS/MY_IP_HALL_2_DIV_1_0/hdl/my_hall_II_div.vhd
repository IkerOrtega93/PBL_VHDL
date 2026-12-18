----------------------------------------------------------------------------------
-- my_hall_II_div.vhd
-- Medida de velocidad del motor DC con sensor Hall - TECNICA II (duracion de pulso)
-- con divisor secuencial propio (32 ciclos, sin IP de Xilinx -> sin .xci que empaquetar)
-- y salida en formato 16.16 (16 enteros, 16 decimales)
--
--   rpm = 60 * 1.000.000 / (120 * 8 * dur_us) = 62.500 / dur_us
--   rpm(16.16) = rpm * 65536 = (62.500 * 65536) / dur_us = 4.096.000.000 / dur_us
--   4.096.000.000 = x"F4240000" -> cabe en 32 bits sin signo, asi que el cociente
--   del divisor YA es la velocidad con 16 bits decimales (sin desplazar nada).
----------------------------------------------------------------------------------
library IEEE;
use IEEE.std_logic_1164.all;
use IEEE.numeric_std.all;

entity my_hall_II_div is
  port(
    clk               : in  std_logic;                       -- S_AXI_ACLK (100 MHz)
    inicio            : in  std_logic;                       -- reset activo a '1' (slv_reg0(0))
    hall_verde_filtro : in  std_logic;                       -- salida del filtro 0 (mide velocidad)
    hall_azul_filtro  : in  std_logic;                       -- salida del filtro 1 (solo sentido)
    rpm_medio         : out std_logic_vector(31 downto 0);   -- 16.16, media de las 8 ultimas
    rpm_instant       : out std_logic_vector(31 downto 0);   -- 16.16, ultima medida
    sentido_sal       : out std_logic;
    duracion_us       : out std_logic_vector(31 downto 0)    -- duracion del ultimo pulso (0 = parado)
  );
end my_hall_II_div;

architecture Behavioral of my_hall_II_div is

  -- 62.500 * 65.536
  constant K_RPM_16_16 : std_logic_vector(31 downto 0) := x"F4240000";
  -- Mas de 100 ms sin pulso -> < 0,625 rpm -> lo consideramos parado
  constant T_MAX_US    : natural := 100_000;
  -- Menos de 100 us -> > 625 rpm -> imposible en este motor (max ~200 rpm = 312 us): ruido
  constant T_MIN_US    : natural := 100;

  -- divisor de frecuencia a 1 us
  signal reloj_1MHz : integer range 0 to 99 := 0;
  signal tick_us    : std_logic := '0';

  -- sincronizacion y deteccion de flanco
  signal hv_s0, hv_s1, hv_ant : std_logic := '0';
  signal ha_s0, ha_s1         : std_logic := '0';

  -- medida de duracion
  signal cont_us    : unsigned(16 downto 0) := (others => '0');   -- hasta 131.071 us
  signal dur_latch  : unsigned(16 downto 0) := (others => '0');
  signal valida     : std_logic := '0';   -- '1' si cont_us arranco en un flanco real
  signal nuevo_dato : std_logic := '0';   -- pulso de 1 ciclo: hay duracion nueva
  signal nuevo_cero : std_logic := '0';   -- pulso de 1 ciclo: timeout, motor parado

  -- FSM de calculo
  type t_estado is (REPOSO, DIV_ESPERA, DESPLAZA);
  signal estado : t_estado := REPOSO;

  -- divisor secuencial (restoring, 1 bit por ciclo): K_RPM_16_16 / dur
  signal div_q   : unsigned(31 downto 0) := (others => '0');  -- dividendo -> cociente
  signal div_r   : unsigned(31 downto 0) := (others => '0');  -- resto parcial
  signal div_d   : unsigned(31 downto 0) := (others => '0');  -- divisor (duracion en us)
  signal div_cnt : integer range 0 to 32 := 0;

  -- velocidades
  type t_hist is array (0 to 7) of unsigned(31 downto 0);
  signal hist          : t_hist := (others => (others => '0'));
  signal suma          : unsigned(34 downto 0) := (others => '0');  -- 8 * 32 bits
  signal rpm_inst_reg  : unsigned(31 downto 0) := (others => '0');

  -- sentido
  type estado_nombre_sent is (START_SENT, SENT_0, SENT_1);
  signal estado_sent : estado_nombre_sent := START_SENT;

begin

  rpm_instant <= std_logic_vector(rpm_inst_reg);
  rpm_medio   <= std_logic_vector(suma(34 downto 3));   -- /8
  duracion_us <= std_logic_vector(resize(dur_latch, 32));

  ------------------------------------------------------------------
  -- Base de tiempos de 1 us
  ------------------------------------------------------------------
  process(clk)
  begin
    if rising_edge(clk) then
      if inicio = '1' then
        reloj_1MHz <= 0;
        tick_us    <= '0';
      elsif reloj_1MHz = 99 then
        reloj_1MHz <= 0;
        tick_us    <= '1';
      else
        reloj_1MHz <= reloj_1MHz + 1;
        tick_us    <= '0';
      end if;
    end if;
  end process;

  ------------------------------------------------------------------
  -- Medida de la duracion de un pulso completo (flanco de bajada a
  -- flanco de bajada del Hall verde) + deteccion de motor parado
  ------------------------------------------------------------------
  process(clk)
  begin
    if rising_edge(clk) then
      -- sincronizadores (2 FF)
      hv_s0 <= hall_verde_filtro;  hv_s1 <= hv_s0;  hv_ant <= hv_s1;
      ha_s0 <= hall_azul_filtro;   ha_s1 <= ha_s0;

      nuevo_dato <= '0';
      nuevo_cero <= '0';

      if inicio = '1' then
        cont_us   <= (others => '0');
        dur_latch <= (others => '0');
        valida    <= '0';

      elsif hv_ant = '1' and hv_s1 = '0' then          -- flanco de bajada
        if valida = '0' then
          -- primer flanco tras reset o tras parada: solo sincroniza
          valida  <= '1';
          cont_us <= (others => '0');
        elsif cont_us >= T_MIN_US then
          -- medida buena: cerramos el pulso y empezamos el siguiente
          dur_latch  <= cont_us;
          nuevo_dato <= '1';
          cont_us    <= (others => '0');
        else
          -- pulso demasiado corto = ruido: lo ignoramos y seguimos contando
          if tick_us = '1' then
            cont_us <= cont_us + 1;
          end if;
        end if;

      elsif tick_us = '1' then
        if cont_us >= T_MAX_US then
          -- motor parado (o casi): 0 rpm y a resincronizar
          cont_us    <= (others => '0');
          dur_latch  <= (others => '0');
          valida     <= '0';
          nuevo_cero <= '1';
        else
          cont_us <= cont_us + 1;
        end if;
      end if;
    end if;
  end process;

  ------------------------------------------------------------------
  -- Calculo de rpm con el divisor y media de las 8 ultimas medidas
  ------------------------------------------------------------------
  process(clk)
    variable tmp : unsigned(32 downto 0);
  begin
    if rising_edge(clk) then
      if inicio = '1' then
        estado       <= REPOSO;
        div_q        <= (others => '0');
        div_r        <= (others => '0');
        div_d        <= (others => '0');
        div_cnt      <= 0;
        rpm_inst_reg <= (others => '0');
        hist         <= (others => (others => '0'));
        suma         <= (others => '0');
      else
        case estado is

          when REPOSO =>
            if nuevo_cero = '1' then
              -- parado: todo a 0 de golpe (tambien la media)
              rpm_inst_reg <= (others => '0');
              hist         <= (others => (others => '0'));
              suma         <= (others => '0');
            elsif nuevo_dato = '1' then
              -- arranca la division K_RPM_16_16 / dur_latch (dur_latch >= 100, nunca 0)
              div_q   <= unsigned(K_RPM_16_16);
              div_r   <= (others => '0');
              div_d   <= resize(dur_latch, 32);
              div_cnt <= 32;
              estado  <= DIV_ESPERA;
            end if;

          when DIV_ESPERA =>
            if div_cnt = 0 then
              rpm_inst_reg <= div_q;             -- cociente = rpm en 16.16
              estado       <= DESPLAZA;
            else
              -- un paso de division restoring: desplaza resto y mete el siguiente bit
              tmp := div_r & div_q(31);
              if tmp >= ('0' & div_d) then
                tmp   := tmp - ('0' & div_d);
                div_q <= div_q(30 downto 0) & '1';
              else
                div_q <= div_q(30 downto 0) & '0';
              end if;
              div_r   <= tmp(31 downto 0);
              div_cnt <= div_cnt - 1;
            end if;

          when DESPLAZA =>
            -- suma acumulada: entra la nueva, sale la mas antigua
            suma <= suma + resize(rpm_inst_reg, 35) - resize(hist(0), 35);
            for k in 0 to 6 loop
              hist(k) <= hist(k + 1);
            end loop;
            hist(7) <= rpm_inst_reg;
            estado  <= REPOSO;

          when others =>
            estado <= REPOSO;
        end case;
      end if;
    end if;
  end process;

  ------------------------------------------------------------------
  -- Sentido de giro (igual que en la guia, con las senales sincronizadas)
  ------------------------------------------------------------------
  process(clk)
  begin
    if rising_edge(clk) then
      if inicio = '1' then
        estado_sent <= START_SENT;
        sentido_sal <= '0';
      else
        case estado_sent is
          when START_SENT =>
            if hv_s1 = '0' and ha_s1 = '1' then
              estado_sent <= SENT_0;
            elsif hv_s1 = '1' and ha_s1 = '0' then
              estado_sent <= SENT_1;
            end if;
          when SENT_0 =>
            sentido_sal <= '1';
            if hv_s1 = '0' and ha_s1 = '0' then
              estado_sent <= START_SENT;
            end if;
          when SENT_1 =>
            sentido_sal <= '0';
            if hv_s1 = '0' and ha_s1 = '0' then
              estado_sent <= START_SENT;
            end if;
          when others =>
            sentido_sal <= '0';
            estado_sent <= START_SENT;
        end case;
      end if;
    end if;
  end process;

end Behavioral;