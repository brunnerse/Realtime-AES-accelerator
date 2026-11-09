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


entity AES_Mode_GCM is
    generic (
        ADDR_IV : integer;
        ADDR_SUSP : integer;
        ADDR_H  : integer;

        -- Control how many cycles a Galois Field multiplication requires 
        -- Must be less cycles then the AEA, otherwise the logic breaks 
        CYCLES_PER_MULTIPLICATION : natural range 1 to 16 := 2
    );
    Port (
           IV : in block_t;
           -- specific signals for GCM mode
           H  : in block_t;
           Susp : in block_t; -- for the first block, this signals MUST be 0
           
           dIn : in block_t;
           dOut : out block_t;
           EnI : in std_logic;
           EnO : out std_logic;
           encrypt : in std_logic;
           GCMPhase : in mode_t; 
           noSusp : in std_logic; -- in Payload phase, this suppresses the Susp calculation so only CTR mode is executed
           -- signals to control the AEA unit
           EnIAEA : out std_logic;
           EnOAEA : in std_logic;
           dInAEA : out block_t; 
           dOutAEA : in block_t; 
           -- signals to write to register set
           WrEn   : out STD_LOGIC;
           WrAddr : out STD_LOGIC_VECTOR(ADDR_REGISTER_BITS-1 downto 0);
           WrData : out block_t;
           Clock : in std_logic;
           Resetn : in std_logic
    );
end entity;



architecture RTL of AES_Mode_GCM is



function incrementIV(IV_val : block_t) return std_logic_vector is
begin
    return IV_val(AES_BLOCKSIZE-1 downto 32) & std_logic_vector(unsigned(IV_val(31 downto 0)) + to_unsigned(1,32));
end function;


constant ZERO : std_logic_vector(AES_BLOCKSIZE-2 downto 0) := (others => '0');
-- we don't need the x^128 in the polynomial
constant POLYGF : block_t := x"e1000000000000000000000000000000";

-- TODO use this function inside GF multiplication process
function mulGF(val : block_t; prod : block_t) return std_logic_vector is
    variable c, v : block_t;
begin
    v := val;
    c := (others => '0');
    -- Polynomial Multiplication; Little-Endian, i.e. x^0 is bit 127, x^127 is bit 0 ! 
    for i in AES_BLOCKSIZE-1 downto 0 loop
        if prod(i) = '1' then
            c := c xor v; -- Shift the value by attaching the right amount of zeros
        end if;
        if v(0) = '0' then
            v := '0' & v(AES_BLOCKSIZE-1 downto 1); -- multiply by x (i.e. right shift by 1)
        else
            v := ('0' & v(AES_BLOCKSIZE-1 downto 1)) xor POLYGF; -- result was larger or equal to x^128:  subtract polynom
        end if;
    end loop;
    return c;
end function;

-- signal definitions
signal  dIn1XOR1, dIn2XOR1, dIn1XOR2,dIn2XOR2, dOutXOR1, dOutXOR2, dInMul, dOutMul: block_t;
signal  EnIXOR1, EnIXOR2, EnOXOR1, EnOXOR2, EnIMul, EnOMul, WrEnSignal : std_logic;
signal prevEnI : std_logic;

signal lastIdx : integer; -- used for the multiplication process

begin

assert not (noSusp = '1' and GCMPhase = GCM_PHASE_HEADER) 
    report "noSusp MAY ONLY BE SET IN PAYLOAD PHASE!" severity failure;

-- Use an AddRoundKey unit as XOR;  First XOR unit is for CTR mode, second is for GF2mul
xorUnit1 : entity work.AddRoundKey
            port map(dIn => dIn1XOR1, dOut => dOutXOR1, roundKey => dIn2XOR1,
                     EnI => EnIXOR1, EnO => EnOXOR1, Clock => Clock, Resetn => Resetn);
xorUnit2 : entity work.AddRoundKey
            port map(dIn => dIn1XOR2, dOut => dOutXOR2, roundKey => dIn2XOR2,
                     EnI => EnIXOR2, EnO => EnOXOR2, Clock => Clock, Resetn => Resetn);


prevEnI <= EnI when rising_edge(Clock);        


process (all)
begin
    -- In most cases, the last thing done is updating Susp (or H) via a Write
    EnO <= WrEnSignal; 

    -- Ignore the first write one cycle after start (e.g. Susp init in Init phase, IV update in Payload phase)
    if prevEnI = '1' then
        EnO <= '0';
    end if;

    -- For decryption, the last thing we do is the Xor between the AEA output and DIN
    -- Same for the final phase, or when we don't calculate the new Susp
    if (GCMPhase = GCM_PHASE_PAYLOAD and encrypt = '0') 
        or (GCMPhase = GCM_PHASE_FINAL) 
        or (noSusp = '1') then

        EnO <= EnOXOR1;
    end if;
end process;

-- Our output data is always the XOR1 output
dOut <= dOutXOR1; 

-- Control xorUnit1: Always processes output of AEA as first input, Output is DOUT
process (all)
begin
    EnIXOR1 <= EnOAEA;

    dIn1XOR1 <= dOutAEA; 
    dIn2XOR1 <= dIn;   

    -- Exception: In final phase, the second input is not DIn but the Mul result
    if GCMPhase = GCM_PHASE_FINAL then
        dIn2XOR1 <= dOutMul; 
    end if;
end process;


-- Control xorUnit2: Output of xorUnit 2 is input to mul, First input is always the old Susp 
process (all)
begin
    EnIXOR2 <= EnI;

    dIn1XOR2 <= Susp; 
    dIn2XOR2 <= dIn;   

    -- Exception: During payload encryption, the second input is not DIn but the xorUnit1 output 
    if GCMPhase = GCM_PHASE_PAYLOAD and encrypt = '1' then
        EnIXOR2 <= EnOXOR1;
        dIn2XOR2 <= dOutXOR1; 
    end if;

    if GCMPhase = GCM_PHASE_INIT then 
        ENIXOR2 <= '-'; -- XOR2 not required during init phase
    end if;

    -- Disable xorUnit2 in noSusp mode -> Also deactivates the following Mul and Susp Write
    if noSusp = '1' then
        EnIXOR2 <= '0';
    end if;
end process;

-- Control MUL: Always processes the output of XOR2            
EnIMul <= EnOXOR2;
dInMul <= dOutXOR2;

-- Control AEA: Runs in all phases (except Header phase) with IV as its input
process (all)
begin

    ENIAEA <= EnI;
    dInAEA <= IV;

    if GCMPhase = GCM_PHASE_INIT then
        dInAEA <= (others => '0'); -- In Init Phase, the input is a 0-vector                
    end if;

    -- AEA is not used in Header phase
    if GCMPhase = GCM_PHASE_HEADER then
        EnIAEA <= '0';
    end if;
end process;


 


WrEn <= WrEnSignal;
               
-- process to write the new IV, Susp and H to the register set
process(Clock)
begin
if rising_edge(Clock) then
    WrEnSignal <= '0';
    WrAddr <= (others => '-');
    WrData <= (others => '-');

    case GCMPhase is 
        when GCM_PHASE_INIT =>
            if EnI = '1' then
                -- Initialize SUSP with 0
                WrAddr <= std_logic_vector(to_unsigned(ADDR_SUSP, WrAddr'LENGTH));
                WrData <= (others => '0');
                WrEnSignal <= '1';
            else
                -- Write encryption result to H 
                WrAddr <= std_logic_vector(to_unsigned(ADDR_H, WrAddr'LENGTH));
                WrData <= dOutAEA; 
                WrEnSignal <= EnOAEA;
            end if;
        when GCM_PHASE_FINAL =>
            -- Do nothing

        when others =>  -- Header, Payload phase
            -- Update Susp once the Multiplication has finished
            WrAddr <= std_logic_vector(to_unsigned(ADDR_SUSP, WrAddr'LENGTH));
            WrData <= dOutMul;
            WrEnSignal <= EnOMul;

            -- First cycle: Update IV when AEA uses it (i.e. in payload phase)
            if EnIAEA = '1' then
                WrAddr <= std_logic_vector(to_unsigned(ADDR_IV, WrAddr'LENGTH));
                WrData <= incrementIV(IV);
                WrEnSignal <= '1';
            end if;
    end case;
end if;
end process;



-- process performing the GF2 multiplication on each rising clock edge when EnIMul is asserted
process (Clock)

    -- Constant how many bits are processed per cycle (must process AES_BLOCKSIZE bits in total)
    -- TODO test different CYCLES_PER_MULTIPLICATION
    constant BITS_PER_CYCLE : natural := AES_BLOCKSIZE / CYCLES_PER_MULTIPLICATION; -- TODO handle case when not divisible

    variable calculationInProgress : boolean;
    variable c, v : block_t;
begin
if rising_edge(Clock) then
    if Resetn = '0' then
        EnOMul <= '0';
        calculationInProgress := false;
        lastIdx <= AES_BLOCKSIZE;
    else
        EnOMul <= '0';
        -- Set up a new mulGF operation
        if EnIMul = '1' then
            -- start a new multiplication
            calculationInProgress := true;
            v := dInMul; -- v is the input
            c := (others => '0'); -- c is the result
        end if;
        if calculationInProgress then
            -- Polynomial Multiplication; Little-Endian, i.e. x^0 is bit 127, x^127 is bit 0 ! 
            for i in 1 to BITS_PER_CYCLE loop 

                -- if the second factor (H) is 1 at the current position, add the (shifted) first factor to the result
                if H(lastIdx - i) = '1' then
                    c := c xor v; -- add the (shifted) first factor to the result
                end if;
                -- shift the first factor one bit to the right (corresponds to multiplying the polynomial by x)
                -- if the result would be divisible by x^128, subtract the GF polynomial
                if v(0) = '0' then
                    v := '0' & v(AES_BLOCKSIZE-1 downto 1); -- multiply the by x (i.e. right shift by 1)
                else
                    v := ('0' & v(AES_BLOCKSIZE-1 downto 1)) xor POLYGF; -- result was larger or equal to x^128:  subtract polynom after multiplication
                end if;
            end loop;
            
            -- lastIdx goes down from AES_BLOCKSIZE to 0, decrementing by BITS_PER_CYCLE each cycle
            lastIdx <= lastIdx - BITS_PER_CYCLE; 

            -- Once we are in the last cycle of the multiplication: Set EnO, reset lastIdx 
            if lastIdx = BITS_PER_CYCLE then
                calculationInProgress := false;
                EnOMul <= '1';
                dOutMul <= c;
                lastIdx <= AES_BLOCKSIZE;
            end if;
            
        end if;
    end if;
end if;

end process;

end architecture;
