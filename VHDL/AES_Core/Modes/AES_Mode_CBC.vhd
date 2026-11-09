----------------------------------------------------------------------------------
-- Company: 
-- Engineer: 
-- 
-- Create Date: 28.07.2022 01:09:13
-- Design Name: 
-- Module Name: AES_Core - Behavioral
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
use IEEE.std_logic_1164.ALL;
use work.common.ALL;

-- Uncomment the following library declaration if using
-- arithmetic functions with Signed or Unsigned values
use IEEE.NUMERIC_STD.ALL;


entity AES_Mode_CBC is
    generic (
        ADDR_IV : integer
        );
    Port (
           IV : in block_t;
           dIn : in block_t;
           dOut : out block_t;
           EnI : in std_logic;
           EnO : out std_logic;
            -- signals to control the AEA unit
           EnIAEA : out std_logic;
           EnOAEA : in std_logic;
           dInAEA : out block_t; 
           dOutAEA : in block_t;
           -- signals to write to register set
           WrEn   : out STD_LOGIC;
           WrAddr : out STD_LOGIC_VECTOR(ADDR_REGISTER_BITS-1 downto 0);
           WrData : out block_t;
           encrypt : in std_logic;
           Clock : in std_logic;
           Resetn : in std_logic
           );
end entity;

architecture RTL of AES_Mode_CBC is

-- signal definitions
signal dIn1XOR, dIn2XOR, dOutXOR: block_t;
signal EnIXOR, EnOXOR, WrEnSignal : std_logic;

begin


-- Use an AddRoundKey unit as XOR
xorUnit : entity work.AddRoundKey
            port map(dIn => dIn1XOR, dOut => dOutXOR, roundKey => dIn2XOR,
                     EnI => EnIXOR, EnO => EnOXOR, Clock => Clock, Resetn => Resetn);


process (all)
begin

    dIn1XOR <= IV; 

    if encrypt = '1' then
        EnIXOR <= EnI;
        dIn2XOR <= dIn;

        EnIAEA <= EnOXOR;
        dInAEA <= dOutXOR;

        EnO <= EnOAEA;
        dOut <= dOutAEA;
    else 
        EnIAEA <= EnI;
        dInAEA <= dIn;

        EnIXOR <= EnOAEA;
        dIn2XOR <= dOutAEA;

        EnO <= EnOXOR;
        dOut <= dOutXOR;
    end if;
end process;


-- update IV
WrAddr <= std_logic_vector(to_unsigned(ADDR_IV, WrAddr'LENGTH));
WrEn <= WrEnSignal;

process(Clock)
begin
if rising_edge(Clock) then 
    -- When encrypting, wait until the AEA has finished
    if encrypt = '1' then 
        WrEnSignal <= EnOAEA;
        WrData <= dOutAEA;

    -- For decrypting, we can write back the new IV immediately as it is the input (ciphertext)
    else
        WrEnSignal <= EnI;
        WrData <= dIn;
    end if;
end if;
end process;


end architecture;
