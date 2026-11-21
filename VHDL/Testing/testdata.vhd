library IEEE;

use IEEE.std_logic_1164.ALL;

--use work.common.block_t;
use work.common.ALL;



package TestData_generic_pkg is
    Generic (
        AES_KEYSIZE : natural := 128
    );



subtype key_t is std_logic_vector(AES_KEYSIZE-1 downto 0);
subtype key_max_t is std_logic_vector(256-1 downto 0);


function truncate_key(k : key_max_t) return key_t;

procedure report_key(k : key_t; keysize : mode_t);


-- Constants with test data for key and plaintexts
constant key1, key2, key3 : key_t;
constant plaintext1, plaintext2, plaintext3, plaintext4, plaintext5 : block_t;
constant iv1 : block_t;

end package;


package body TestData_generic_pkg is 


procedure report_key(k : key_t; keysize : mode_t) is
begin
    if keysize = KEYSIZE_128 then
        report "Key (128): " & to_hstring(k(k'HIGH downto k'HIGH+1-128));
    elsif keysize = KEYSIZE_192 then
        report "Key (192): " & to_hstring(k(k'HIGH downto k'HIGH+1-192));
    else
        report "Key (" & to_string(k'LENGTH) & "): " &  to_hstring(k);
    end if;
end procedure;


function truncate_key(k : key_max_t) return key_t is
begin
    return k(k'HIGH downto k'HIGH+1-AES_KEYSIZE); 
end function;


constant key1 : key_t := truncate_key (
    x"000102030405060708090a0b0c0d0e0f_101112131415161718191a1b1c1d1e1f");
constant key2 : key_t := truncate_key ( 
    x"000102030405060708090a0b0c0d0e0f_00000000000000000000000000000000"); 
constant key3 : key_t := 
    (others => '0'); 


constant plaintext1 : block_t := x"00102030_01112131_02122232_03132333";
constant plaintext2 : block_t := x"00010203_10111213_20212223_30313233";
constant plaintext3 : block_t := x"affedeadbeefdadcabbeadbeec0cebad";
constant plaintext4 : block_t := x"000102030405060708090a0b0c0d0e0f";
constant plaintext5 : block_t := (others => '0');

constant iv1 : block_t := x"f0e0d0c0b0a090807060504030201000";

end package body;
