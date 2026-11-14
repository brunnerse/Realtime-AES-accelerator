----------------------------------------------------------------------------------
-- Company: 
-- Engineer: 
-- 
-- Create Date: 03.08.2022 21:58:39
-- Design Name: 
-- Module Name: TestAESCore - Behavioral
-- Project Name: 
-- Target Devices: 
-- Tool Versions: 
-- Description: 
-- 
-- Dependencies: 
-- 
-- Revision:
-- Revision 0.01 - File Created
-- Additional Comments:
-- 
----------------------------------------------------------------------------------


library IEEE;
use IEEE.STD_LOGIC_1164.ALL;
use work.common.ALL;
use work.addresses.ALL;

-- Uncomment the following library declaration if using
-- arithmetic functions with Signed or Unsigned values
use IEEE.NUMERIC_STD.ALL;


entity TestAESCore is
--  Port ( );
end entity;

architecture Behavioral of TestAESCore is



-- Test mode and chaining_mode for the AES Core
signal mode : mode_t := MODE_ENCRYPTION;
--signal mode : mode_t := MODE_KEYEXPANSION_AND_DECRYPTION;
signal chaining_mode : mode_t := CHAINING_MODE_ECB;

constant key1 : std_logic_vector(255 downto 0) := 
    x"000102030405060708090a0b0c0d0e0f_00000000000000000000000000000000"; 

constant key : key_t := key1(255 downto 256-key_t'LENGTH); 
constant plaintext1 : block_t := x"00102030011121310212223203132333";
constant plaintext2 : block_t := x"00010203101112132021222330313233";
-- x"000102030405060708090a0b0c0d0e0f";
constant plaintext3 : block_t := x"affedeadbeefdadcabbeadbeec0cebad";

constant iv1 : block_t := x"f0e0d0c0b0a090807060504030201000";


signal Clock : std_logic := '1';
signal Resetn : std_logic := '0';

signal coreDIn, coreIV, IV, coreDOut, Susp, H : block_t;
signal coreKey : key_t;
signal EnI, EnO : std_logic;

signal WrEn : std_logic;
signal WrData : block_t;
signal WrAddr  : std_logic_vector(ADDR_REGISTER_BITS-1 downto 0);


begin




-- Set GCM signals H, Susp and GCMPhase to dummy values
core: entity work.AES_Core
    generic map(ADDR_IV => ADDR_IVR, ADDR_SUSP => ADDR_SUSPR, ADDR_H => ADDR_HR)
    port map(Key => coreKey, keysize => KEYSIZE_DEFAULT,
            IV => coreIV, H => H, Susp => Susp,
            WrEn => WrEn, WrAddr => WrAddr, WrData => WrData,
            dIn => coreDIn, dOut => coreDOut,
            EnI => EnI, EnO => EnO,
            mode => mode, chaining_mode => chaining_mode, GCMPhase => "00",
            Clock => Clock, Resetn => Resetn);


-- processes for Clock and reset signal
Clock <= not Clock after 5 ns;


-- Enable encryption three times
process 
    procedure startAndWaitForCompletion is
    begin
        EnI <= '1';
        wait for 0 ns;
        report "Starting AES (chaining " & to_string(chaining_mode) & ", mode " & to_string(mode) & ")";
        report "dIn = " & to_hstring(to_bitvector(coreDIn));
        report "IV  = " & to_hstring(to_bitvector(coreIV));
        wait until rising_edge(Clock);
        EnI <= '0';
        wait until EnO = '1' and rising_edge(Clock);
        report "AES finished with dOut = " & to_hstring(to_bitvector(coreDOut));
        wait for 0 ns;
    end procedure;
begin
   report "Testing Chaining mode " & to_string(chaining_mode) & " for AES" & to_string(AES_MAX_KEYSIZE);

    EnI <= '0'; 
    Resetn <= '0';
    wait for 50 ns; -- Wait until Resetn is over
    Resetn <= '1';

    coreKey <= key;
    coreDIn <= plaintext1;
    coreIV <= IV;

    
    startAndWaitForCompletion;

    wait for 20 ns; -- Wait for IV to update; TODO can I avoid this?


    coreIV <= IV; 
    coreDIn <= plaintext2;
    startAndWaitForCompletion;

    wait for 20 ns; -- Wait for IV to update

    coreIV <= IV; 
    coreDIn <= plaintext3;
    startAndWaitForCompletion;



    -- prepare next iteration
    report "----------------------";

    chaining_mode <= 
        CHAINING_MODE_CBC when chaining_mode = CHAINING_MODE_ECB else 
        CHAINING_MODE_CTR when chaining_mode = CHAINING_MODE_CBC else 
        CHAINING_MODE_ECB;
    
    Resetn <= '1';
    wait for 0 ns;
    Resetn <= '0';

end process;

-- process to update the IV
process (all) 
begin
-- initialize IV
if Resetn = '0' then
    IV <= iv1; 
    if chaining_mode = CHAINING_MODE_CTR then
        IV(31 downto 0) <= x"0000_0000";
    end if;
-- update IV
elsif rising_edge(Clock) then
    if WrEn = '1' and WrAddr = std_logic_vector(to_unsigned(ADDR_IVR, WrAddr'LENGTH)) then
        IV <= WrData;
        report "Updating IV to " & to_hstring(WrData);
     end if;
end if;
end process;

end architecture;
