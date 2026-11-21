---------------------------------------------------------------------------------
-- Company: 
-- Engineer: 
-- 
-- Create Date: 03.08.2022 21:58:39
-- Design Name: 
-- Module Name: TestAEA - Behavioral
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


package test_cases is
    subtype case_t is bit_vector(0 to 6);
    constant ALL_CASES      : case_t := "1111111";
    constant CASE_NOT_SET   : case_t := "0000000"; 

    constant ENCRYPT_x      : case_t := "1000000";
    constant ENCRYPT_y      : case_t := "0100000";
    constant DECRYPT_y_1    : case_t := "0010000"; 
    constant DECRYPT_y_2    : case_t := "0001000";

    constant KEYEXP_x       : case_t := "0000100"; -- Only Keyexpansion

    constant DEC_KEYEXP_x   : case_t := "0000010"; --  KeyExpansion solo, then decrypt 
    constant DEC_KEYEXP_y   : case_t := "0000001"; --  Decrypt with Keyexpansion
end package;


library IEEE;

use std.env.ALL;
use IEEE.STD_LOGIC_1164.ALL;
use IEEE.NUMERIC_STD.ALL;
use work.common.ALL;
use work.test_cases.ALL;

entity TestAEA is
    Generic (
        AES_KEYSIZE : natural := 256;
        AES_KEYSIZE_DYNAMIC : boolean := true;
--        g_TEST_CASES: case_t := ENCRYPT_y or DECRYPT_y_1 or KEYEXP_x or DEC_KEYEXP_x
--        g_TEST_CASES: case_t := ENCRYPT_Y or DEC_KEYEXP_Y
        g_TEST_CASES: case_t := ALL_CASES
    );

end entity;

architecture Behavioral of TestAEA is


function isTestCaseEnabled(case_val : case_t) return boolean is
begin
    if (case_val and g_TEST_CASES) /= CASE_NOT_SET then
        return true;
    end if;
    return false;
end function;



package TestData is new work.TestData_generic_pkg 
    generic map( AES_KEYSIZE => AES_KEYSIZE );

use TestData.ALL;


signal Clock, Resetn : std_logic := '1';

signal dIn, dOut: block_t;
signal EnI, EnO : std_logic := '0';

signal key : std_logic_vector(AES_KEYSIZE-1 downto 0) := key1;
signal keysize : mode_t := keysize_to_mode(AES_KEYSIZE);

signal encrypt : std_logic := '1';
signal keyExpand : std_logic := '0';


begin


aeaEnc : entity work.AEA 
    generic map (
        AES_KEYSIZE => AES_KEYSIZE,
        AES_KEYSIZE_DYNAMIC => AES_KEYSIZE_DYNAMIC
    )
    port map (dIn => dIn, dOut => dOut, 
        key => key, 
        encrypt => encrypt, 
        keyExpand => keyExpand, 
        keysize => keysize,
        EnI => EnI, EnO => EnO, 
        Clock => Clock, Resetn => Resetn);

Clock <= not Clock after 5 ns;

process 
    procedure startAndWaitForCompletion is
    begin
        EnI <= '1';
        wait for 0 ns;
        report_key(key, keysize);
        report "Starting AEA (mode " & to_string(not encrypt) & " " & to_string(keyExpand) & ") with dIn = " & to_hstring(to_bitvector(dIn));
        wait until rising_edge(Clock);
        EnI <= '0';
        wait until EnO = '1' and rising_edge(Clock);
        report "AEA finished with dOut = " & to_hstring(to_bitvector(dOut));
    end procedure;

    variable ciphertext_x, ciphertext_y : block_t := (others => '0');

    variable test_waittime : time := 0 ns;

begin
    if now < 50 ns then 
        Resetn <= '0';
        wait for 30 ns; wait until rising_edge(Clock);
        Resetn <= '1';
    end if;


    EnI <= '0'; 

    if isTestCaseEnabled(ENCRYPT_x)
    then 
        key <= key3;
        encrypt <= '1'; keyExpand <= '0';
        dIn <= plaintext2; 
        startAndWaitForCompletion;

        ciphertext_x := dOut; 

    end if;

    if isTestCaseEnabled(ENCRYPT_y)
    then 
        wait for test_waittime; 
        key <= key2;
        encrypt <= '1'; keyExpand <= '0';
        dIn <= plaintext1;
        startAndWaitForCompletion;

        ciphertext_y := dOut; 
    end if;



    if isTestCaseEnabled(DECRYPT_y_1)  -- Decrypt with same key with no break in between
    then 
        wait for test_waittime; 
        encrypt <= '0'; keyExpand <= '0';
        dIn <= ciphertext_y;
        startAndWaitForCompletion;
    end if;

    if isTestCaseEnabled(DECRYPT_y_2)  -- Decrypt with same key
    then 
        dIn <= (others => '0');
        wait for test_waittime; 
        encrypt <= '0'; keyExpand <= '0';
        dIn <= ciphertext_y;
        startAndWaitForCompletion;
    end if;

    report "Resetting...";
    Resetn <= '0'; -- Reset round keys
    wait for 50 ns; 
    Resetn <= '1'; 

    if isTestCaseEnabled(KEYEXP_x)  -- Run key expansion 
    then
        key <= key2; 
        encrypt <= '1'; keyExpand <= '1';
        dIn <= (others => '-'); 
        startAndWaitForCompletion;
    end if;

    wait for test_waittime;

    if isTestCaseEnabled(DEC_KEYEXP_x)  -- Decrypt after keyexpansion 
    then
        key <= key2;
        encrypt <= '0'; keyExpand <= '0';
        dIn <= ciphertext_y; 
        startAndWaitForCompletion;
    end if;


    if isTestCaseEnabled(DEC_KEYEXP_y)  -- Decrypt with key expansion 
    then
        wait for test_waittime; 
        report "Resetting...";
        Resetn <= '0'; -- Reset round keys
        wait until rising_edge(Clock);
        Resetn <= '1'; 

        key <= key2;
        dIn <= ciphertext_y;
        encrypt <= '0'; keyExpand <= '1'; -- Must set keyexpand=1 
        report "Decrypting with keyexpansion..."; 
        startAndWaitForCompletion;
    end if;


    -- Prepare next iteration
    report "----------------------";

    test_waittime := 50 ns when test_waittime = 0 ns else 0 ns;
    

    if AES_KEYSIZE_DYNAMIC then
        -- repeat with different key size
        keysize <= std_logic_vector((unsigned(keysize) + 1) rem 3);
        wait for 0 ns;
        report "New KEYSIZE: " & to_string(keysize); 
    end if;
end process;


end architecture;
