
library IEEE;
use IEEE.std_logic_1164.ALL;
use IEEE.NUMERIC_STD.ALL;

use work.common.ALL;
use work.addresses.ALL;



entity AES_Core is
    Generic (
        -- Allowed Keysizes are 128, 192 or 256 
        AES_KEYSIZE : natural := 128;
        -- If the keysize is dynamic, the user can configure the keysize at runtime up to AES_KEYSIZE 
        AES_KEYSIZE_DYNAMIC : boolean := false;

    --
        ADDR_IV : integer := ADDR_IVR;
        ADDR_SUSP : integer := ADDR_SUSPR;
        ADDR_H  : integer := ADDR_HR
        );
    Port ( Key : in std_logic_vector(AES_KEYSIZE-1 downto 0);
           IV : in block_t;
           H  : in block_t;
           Susp : in block_t;
           WrEn   : out STD_LOGIC;
           WrAddr : out STD_LOGIC_VECTOR(ADDR_REGISTER_BITS-1 downto 0);
           WrData : out block_t;
           dIn : in block_t;
           dOut : out block_t;
           EnI : in std_logic;
           EnO : out std_logic;
           keysize : in mode_t := keysize_to_mode(AES_KEYSIZE); 
           mode : in mode_t;
           chaining_mode : in mode_t; 
           GCMPhase : in mode_t; 
           Clock : in std_logic;
           Resetn : in std_logic
           );
end entity;

architecture Structural of AES_Core is

-- Give the interface ports attributes so Vivado recognizes them as interface
ATTRIBUTE X_INTERFACE_INFO : STRING;
ATTRIBUTE X_INTERFACE_INFO of WrEn: SIGNAL is
    "xilinx.com:user:ReadWritePort:1.0 M_WritePort_127 WrEn";
ATTRIBUTE X_INTERFACE_INFO of WrData: SIGNAL is
"xilinx.com:user:ReadWritePort:1.0 M_WritePort_127 WrData";
ATTRIBUTE X_INTERFACE_INFO of WrAddr: SIGNAL is
"xilinx.com:user:ReadWritePort:1.0 M_WritePort_127 WrAddr";


-- signal definitions
signal dInAEA, dOutAEA : block_t;
signal encrypt_GCM, encrypt_CBC, noSusp_GCM, encryptAEA, EnIAEA, EnOAEA, keyExpandAEA : std_logic;

signal phase_GCM : mode_t; 

-- signal to mode components
signal EnI_CBC, EnI_GCM, EnO_CBC, EnO_GCM, EnIAEA_CBC, EnIAEA_GCM, EnOAEA_CBC, EnOAEA_GCM, WrEn_CBC, WrEn_GCM : std_logic;
signal dOut_CBC, dOut_GCM, dInAEA_CBC, dInAEA_GCM, WrData_CBC, WrData_GCM : block_t;
signal WrAddr_CBC, WrAddr_GCM : std_logic_vector(ADDR_REGISTER_BITS-1 downto 0);

begin

algorithm : entity work.AEA
            generic map (
                    AES_KEYSIZE => AES_KEYSIZE,
                    AES_KEYSIZE_DYNAMIC => AES_KEYSIZE_DYNAMIC
            )
            port map(dIn => dInAEA, dOut => dOutAEA, 
                     key => Key, keysize => keysize,
                     encrypt => encryptAEA, keyExpand => keyExpandAEA,
                     EnI => EnIAEA, EnO => EnOAEA,
                     Clock => Clock, Resetn => Resetn);

modeCBC : entity work.AES_Mode_CBC
            generic map(ADDR_IV => ADDR_IV)
            port map(IV => IV, dIn => dIn, dOut => dOut_CBC, EnI => EnI_CBC, EnO => EnO_CBC,
                     EnIAEA => EnIAEA_CBC, EnOAEA => EnOAEA_CBC, dInAEA => dInAEA_CBC, dOutAEA => dOutAEA,
                     WrEn => WrEn_CBC, WrAddr => WrAddr_CBC, WrData => WrData_CBC,
                     encrypt => encrypt_CBC, 
                     Clock => Clock, Resetn => Resetn);
modeGCM  : entity work.AES_Mode_GCM
            generic map (ADDR_IV => ADDR_IV,
                        ADDR_SUSP => ADDR_SUSP, 
                        ADDR_H => ADDR_H)
            port map(IV => IV, H => H, Susp => Susp,
                     dIn => dIn, dOut => dOut_GCM, EnI => EnI_GCM, EnO => EnO_GCM, 
                     encrypt => encrypt_GCM, GCMPhase => phase_GCM, noSusp => noSusp_GCM, 
                     EnIAEA => EnIAEA_GCM, EnOAEA => EnOAEA_GCM, dInAEA => dInAEA_GCM, dOutAEA => dOutAEA, 
                     WrEn => WrEn_GCM, WrAddr => WrAddr_GCM, WrData => WrData_GCM,
                     Clock => Clock, Resetn => Resetn); 


-- Control AEA component
process (all)
begin
    -- Mode bits give en-/decryption and en-/disabled keyexpansion
    encryptAEA <= not mode(1);
    keyExpandAEA <= mode(0);

    case chaining_mode is
        when CHAINING_MODE_ECB =>
            EnIAEA <= EnI;
            dInAEA <= dIn;

        when CHAINING_MODE_CBC =>
            EnIAEA <= EnIAEA_CBC;
            dInAEA <= dInAEA_CBC;

        when others => -- CTR, GCM
            -- CTR modes always run AEA in encrypt mode
            encryptAEA <= '1'; 
            keyExpandAEA <= '0';

            --  forward the data from the Mode Unit to the AEA      
            EnIAEA <= EnIAEA_GCM;
            dInAEA <= dInAEA_GCM;
    end case;

end process;


-- Control CBC unit
process (all)
begin
    encrypt_CBC <= not mode(1);

    if chaining_mode = CHAINING_MODE_CBC then
        EnI_CBC <= EnI;
        EnOAEA_CBC <= EnOAEA;
    else 
        -- disable input signals 
        EnI_CBC <= '0';
        EnOAEA_CBC <= '0';
    end if;
end process;


-- Control GCM unit for both CTR and GCM mode
process (all)
begin
    -- signal GCM unit whether to apply encryption or decryption
    encrypt_GCM <= not mode(1);

    phase_GCM <= GCMPhase;
    noSusp_GCM <= '0';

    EnI_GCM <= EnI;
    EnOAEA_GCM <= EnOAEA; 

    case chaining_mode is
        when CHAINING_MODE_CTR =>
            noSusp_GCM <= '1';
            phase_GCM <= GCM_PHASE_PAYLOAD;
            encrypt_GCM <= '-';

        when CHAINING_MODE_GCM =>
            -- default values apply

        when others => -- non-counter modi; GCM unit not used 
            -- disable input signals 
            EnI_GCM <= '0';
            EnOAEA_GCM <= '0';

    end case;
end process;


-- Control output signals 
process (all)
begin
    case chaining_mode is
        when CHAINING_MODE_ECB =>
            EnO <= EnOAEA; 
            dOut <= dOutAEA;

        when CHAINING_MODE_CBC =>
            EnO <= EnO_CBC; 
            dOut <= dOut_CBC;

        when others => -- CTR, GCM
            EnO <= EnO_GCM; 
            dOut <= dOut_GCM;
    end case;
end process;



-- forward the final data from the Mode Unit to the outputs
process (all)
begin
    case chaining_mode is
        when CHAINING_MODE_CBC =>
            WrEn <= WrEn_CBC;
            WrData <= WrData_CBC;
            WrAddr <= WrAddr_CBC;

        when others =>
            WrEn <= WrEn_GCM;
            WrData <= WrData_GCM;
            WrAddr <= WrAddr_GCM;
    end case;
end process;


end architecture;
