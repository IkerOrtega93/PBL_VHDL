library IEEE;
use IEEE.std_logic_1164.all;
use IEEE.numeric_std.all;

entity pi_regulator is
    port (
        clk      : in  std_logic;
        reset    : in  std_logic;
        enable   : in  std_logic;

        consigna : in  std_logic_vector(31 downto 0);   -- Q16.16
        rpm      : in  std_logic_vector(31 downto 0);   -- Q16.16
        Kp       : in  std_logic_vector(31 downto 0);   -- Q16.16
        Ki       : in  std_logic_vector(31 downto 0);   -- Q16.16

        duty_out  : out std_logic_vector(31 downto 0);  -- 0..100 unsigned
        error_dbg : out std_logic_vector(31 downto 0)   -- error actual (debug)
    );
end pi_regulator;

architecture Behavioral of pi_regulator is

    -- Reloj sistema a 100 MHz, Ts = 10 ms → 1_000_000 ticks por periodo
    constant CLK_FREQ_HZ : integer := 100_000_000;
    constant TS_MS       : integer := 10;
    constant TICK_COUNT  : integer := CLK_FREQ_HZ / 1000 * TS_MS;

    -- Ts en Q16.16: 0.01 * 65536 = 655.36 → redondeamos a 655
    constant Ts_Q16 : signed(31 downto 0) := to_signed(655, 32);

    -- Saturación del duty en Q16.16
    constant DUTY_MAX_Q16 : signed(63 downto 0) := to_signed(100*65536, 64);
    constant DUTY_MIN_Q16 : signed(63 downto 0) := to_signed(0, 64);

    signal tick_counter : integer range 0 to TICK_COUNT := 0;
    signal pi_tick      : std_logic := '0';

    signal integral     : signed(63 downto 0) := (others => '0');

begin

    -- --- Generador de tick cada Ts ---
    process(clk, reset)
    begin
        if reset = '1' then
            tick_counter <= 0;
            pi_tick <= '0';
        elsif rising_edge(clk) then
            if tick_counter >= TICK_COUNT - 1 then
                tick_counter <= 0;
                pi_tick <= '1';
            else
                tick_counter <= tick_counter + 1;
                pi_tick <= '0';
            end if;
        end if;
    end process;

    -- --- Núcleo del PI con anti wind-up ---
    process(clk, reset)
        variable error_v   : signed(32 downto 0);  -- 33 bits para no overflow
        variable P_term    : signed(64 downto 0);  -- Kp * error
        variable I_delta   : signed(64 downto 0);  -- Ki * error
        variable I_delta_Ts: signed(96 downto 0);  -- Ki * error * Ts
        variable I_tent    : signed(63 downto 0);  -- integral tentativa
        variable u_raw     : signed(65 downto 0);  -- P + I antes de saturar
        variable u_q16     : signed(63 downto 0);  -- en formato Q16.16
        variable duty_int  : integer range 0 to 100;
    begin
        if reset = '1' then
            integral  <= (others => '0');
            duty_out  <= (others => '0');
            error_dbg <= (others => '0');

        elsif rising_edge(clk) then
            if enable = '1' and pi_tick = '1' then

                -- 1) Error
                error_v := resize(signed(consigna), 33) - resize(signed(rpm), 33);
                error_dbg <= std_logic_vector(resize(error_v, 32));

                -- 2) P term: Kp * error  → Q32.32
                P_term := signed(Kp) * error_v;

                -- 3) Delta integral: Ki * error * Ts → en Q(48).48 aprox
                I_delta    := signed(Ki) * error_v;
                I_delta_Ts := I_delta * Ts_Q16;

                -- 4) Nueva integral tentativa (reescalada a 64 bits)
                I_tent := integral + resize(shift_right(I_delta_Ts, 16), 64);

                -- 5) Salida bruta = P + I_tent (todo en Q32.32)
                u_raw := resize(P_term, 66) + resize(I_tent, 66);

                -- 6) Pasar a Q16.16 (shift 16)
                u_q16 := resize(shift_right(u_raw, 16), 64);

                -- 7) Saturación + anti wind-up
                if u_q16 > DUTY_MAX_Q16 then
                    duty_int := 100;
                    -- no actualizar integral → anti wind-up
                elsif u_q16 < DUTY_MIN_Q16 then
                    duty_int := 0;
                    -- no actualizar integral → anti wind-up
                else
                    duty_int := to_integer(shift_right(u_q16, 16));
                    integral <= I_tent;  -- actualizar normal
                end if;

                duty_out <= std_logic_vector(to_unsigned(duty_int, 32));

            end if;
        end if;
    end process;

end Behavioral;


