
library IEEE;
use IEEE.STD_LOGIC_1164.ALL;
use work.common.ALL;
use work.addresses.ALL;

-- Uncomment the following library declaration if using
-- arithmetic functions with Signed or Unsigned values
use IEEE.NUMERIC_STD.ALL;


entity TestAESCoreGCM is
--  Port ( );
end entity;

architecture Behavioral of TestAESCoreGCM is


constant key1 : std_logic_vector(255 downto 0) := 
    x"000102030405060708090a0b0c0d0e0f_00000000000000000000000000000000"; 

constant plaintext1 : block_t := x"00102030011121310212223203132333";
constant plaintext2 : block_t := x"000102030405060708090a0b0c0d0e0f";
constant plaintext3 : block_t := x"affedeadbeefdadcabbeadbeec0cebad";

constant iv1 : block_t := x"f0e0d0c0b0a090807060504030201000";

signal Clock, Resetn : std_logic;

signal coreKey : key_t := key1(255 downto 256-key_t'LENGTH); 
signal coreDIn, coreIV, coreDOut, coreSusp, H : block_t;
signal EnCoreI, EnCoreO : std_logic;

signal WrEn : std_logic;
signal WrData : block_t;
signal WrAddr  : std_logic_vector(ADDR_REGISTER_BITS-1 downto 0);

signal mode, GCMPhase : mode_t := MODE_ENCRYPTION;
constant chaining_mode : mode_t := CHAINING_MODE_GCM;

begin


core: entity work.AES_Core
    generic map(ADDR_IV => ADDR_IVR, ADDR_SUSP => ADDR_SUSPR, ADDR_H => ADDR_HR)
    port map(Key => coreKey, IV => coreIV, H => H, Susp => coreSusp,
             WrEn => WrEn, WrAddr => WrAddr, WrData => WrData,
             dIn => coreDIn, dOut => coreDOut,
             EnI => EnCoreI, EnO => EnCoreO,
             mode => mode, chaining_mode => chaining_mode, GCMPhase => GCMPhase,
             Clock => Clock, Resetn => Resetn);


process begin
Clock <= '1'; wait for 5  ns;
Clock <= '0'; wait for 5  ns;
end process;
process begin
Resetn <= '0'; wait for 20  ns;
Resetn <= '1'; wait;
end process;



-- Set up GCM encryption
process 
    procedure startAndWaitForCompletion is
    begin
        EnCoreI <= '1';
        wait for 0 ns;
        report "Starting AES (phase " & to_string(GCMPhase) & ", mode " & to_string(mode) & ")";
        report "dIn = " & to_hstring(to_bitvector(coreDIn));
        report "IV  = " & to_hstring(to_bitvector(coreIV));
        wait until rising_edge(Clock);
        EnCoreI <= '0';
        wait until EnCoreO = '1' and rising_edge(Clock);
        report "AES finished with dOut = " & to_hstring(to_bitvector(coreDOut));
        wait for 0 ns;
    end procedure;

begin

Resetn <= '0';
EnCoreI <= '0'; 
wait for 40  ns; 

Resetn <= '1';

GCMPhase <= GCM_PHASE_INIT;

startAndWaitForCompletion;

--wait for 20 ns;

-- Enter header phase
GCMPhase <= GCM_PHASE_HEADER;
coreDIn <= plaintext1; 
startAndWaitForCompletion;
-- another header
coreDIn <= plaintext3; 
startAndWaitForCompletion;

-- Enter payload phase
GCMPhase <= GCM_PHASE_PAYLOAD;
coreDIn <= plaintext1; 
startAndWaitForCompletion;
-- second payload block
coreDIn <= plaintext1; 
startAndWaitForCompletion;
-- third payload block
coreDIn <= plaintext2; 
startAndWaitForCompletion;

-- enter final phase
GCMPhase <= GCM_PHASE_FINAL;
wait for 20 ns; -- Wait for IV to change to final IV
-- gLen(header) & gLen(cipher), length in bits
coreDIn <= std_logic_vector(
    to_unsigned(2 * block_t'LENGTH, 64) &
    to_unsigned(3 * block_t'LENGTH, 64) 
);
--coreDIn <= x"0000000000000100" & x"0000000000000180";
startAndWaitForCompletion;
wait;

end process;

-- process to update the IV
process (Resetn, Clock) 
begin
-- initialize IV
if Resetn = '0' then
    coreSusp <= (others => '0');
    coreIV <= iv1; 
    coreIV(31 downto 0) <= x"00_00_00_02";
-- update IV
elsif rising_edge(Clock) then
    if WrEn = '1' then
        if WrAddr = std_logic_vector(to_unsigned(ADDR_IVR, WrAddr'LENGTH)) then
            coreIV <= WrData;
            report "Updating IV to " & to_hstring(WrData);
        elsif WrAddr = std_logic_vector(to_unsigned(ADDR_SUSPR, WrAddr'LENGTH)) then
            coreSusp <= WrData;
            report "Updating Susp to " & to_hstring(WrData);
        elsif WrAddr = std_logic_vector(to_unsigned(ADDR_HR, WrAddr'LENGTH)) then
            H <= WrData;   
            report "Updating H to " & to_hstring(WrData);
        end if;
     end if;
     if GCMPhase = GCM_PHASE_FINAL then
        coreIV(31 downto 0) <= x"00_00_00_01";
     end if;
end if;
end process;

end architecture;
