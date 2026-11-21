library IEEE;
use IEEE.STD_LOGIC_1164.ALL;
use IEEE.NUMERIC_STD.ALL;
 
use work.common.ALL;
use work.aes_sbox.ALL;

use IEEE.NUMERIC_STD.ALL;


entity KeyExpansion is
    Generic (
        AES_KEYSIZE : natural := 128;
        AES_KEYSIZE_DYNAMIC : boolean := false;

        CYCLES_PER_KEY : natural range 1 to 4 := 2

    );
    Port (  
            userKey : in std_logic_vector(AES_KEYSIZE-1 downto 0);
            keysize : in mode_t := keysize_to_mode(AES_KEYSIZE); 
            init : in STD_LOGIC;
            reverse : in STD_LOGIC;

            calcNextRoundKey : in STD_LOGIC;
--
            roundKey : out block_t; 
            Clock : in STD_LOGIC;
            Resetn : in STD_LOGIC
    );
end entity;


architecture RTL of KeyExpansion is

constant AES_MAX_NK : natural := AES_KEYSIZE / 32;
    
subtype nk_t is unsigned(3 downto 0); -- Values 4, 6, 8
subtype wordidx_t is unsigned(2 downto 0);  -- Range 0 to 7 (since max mod NK = 8) 

subtype rcon_t is STD_LOGIC_VECTOR(7 downto 0);
subtype word_t is STD_LOGIC_VECTOR(31 downto 0);
type words_t is array(0 to AES_MAX_NK-1) of word_t; 

type nk_array_t is array(0 to 2) of nk_t;
constant AES_NK_SEL : nk_array_t := (     
    to_integer(unsigned(KEYSIZE_128)) => to_unsigned(128/32, nk_t'LENGTH),
    to_integer(unsigned(KEYSIZE_192)) => to_unsigned(192/32, nk_t'LENGTH),
    to_integer(unsigned(KEYSIZE_256)) => to_unsigned(256/32, nk_t'LENGTH)
);


signal aes_nk : nk_t := AES_NK_SEL( to_integer(unsigned( keysize_to_mode(AES_KEYSIZE) )) );



-- wordIdx is the idx of the word being calculated 
function nextWord(W : words_t; RCon : rcon_t; 
    reverse_dir : std_logic ; wordIdxRemNK : wordidx_t; Nk : nk_t) 
return word_t is
    variable v_prevW : word_t;
    variable v_temp : STD_LOGIC_VECTOR(31 downto 0);          
begin  
    -- We essentially calculate W(i) from W(i+1) to W(i+AES_NK) 
    -- wordIdx equals i

    if reverse_dir /= '1' then
        v_temp := W(to_integer(Nk)-1);  
        v_prevW := W(0);
    else
        v_temp := W(to_integer(Nk)-2);  
        v_prevW := W(to_integer(Nk)-1);
    end if;

    if wordIdxRemNK = 0 then 
        v_temp := v_temp(23 downto 0) & v_temp(31 downto 24); -- Rotate word: rol 8
    end if;
    if wordIdxRemNK = 0 or (Nk = 8 and wordIdxRemNK = 4) then
        v_temp := SubBytesInVec(v_temp);  -- perform substitution for each byte 
    end if;
    if wordIdxRemNK = 0 then
        -- xor with Rcon constant
        v_temp(31 downto 24) := v_temp(31 downto 24) xor Rcon; -- Only highest byte, since Rcon is extended to  [Rcon 00 00 00]
    end if;

    return v_prevW xor v_temp; 

    return v_prevW;
end function;



----------
-- Procedures to update Words by shifting in the next/previous word on the left/right 
procedure shift_in_word(variable W : inout words_t; 
    shift_right : in boolean; newWord : in word_t) is
begin
    if shift_right  then
        -- Shift all words to the right, then insert new word on the left end
        for i in AES_MAX_NK-1 downto 1 loop
            W(i) := W(i-1);   
        end loop;

        W(0) := newWord;  
    else
        -- Shift all words to left, then insert new word on the right end
        for i in 0 to AES_MAX_NK-2 loop
            W(i) := W(i+1);   
        end loop;

        W(to_integer(aes_nk)-1) := newWord;  
    end if;
end procedure;



function nextRcon(RCon : rcon_t) return rcon_t is 
begin
    -- Multiple Rcon by x (i.e. 02) in GF(2^8) modulo m(x ) = x^8 + x^4 + x^3 + x + 1 
    if RCon(7) = '0' then -- RCon < 0x80
        return RCon(6 downto 0) & '0';   -- Multiply by x equals left shift by 1
    else -- Result would not be representable by 8 bits; reduce by subtracting m(x) 
        return (RCon(6 downto 0) & '0') xor x"1b"; 
    end if;
end function;


function prevRcon(RCon : rcon_t) return rcon_t is 
begin
    -- Reverse multiplication of Rcon by x (i.e. 02) in GF(2^8)

    -- Check if a reduction of a simple left shift happened by bit 0:
    -- Bit 0 can only by '1' if a reduction happened, since a mere left shift always set bit 0 to '0' 
    if RCon(0) = '0' then  
        -- Step was a mere left shift -> reverse via right shift
        -- Since no reduction happened, MSB must have been a '0'
        return '0' & Rcon(7 downto 1);
    else 
        -- Step was left shift + reduction; reverse by adding m(x), then doing a right shift 
        -- Since reduction happened, MSB must have been a '1'
        return '1' & std_logic_vector(resize(shift_right(unsigned(RCon xor x"1b"), 1), rcon_t'length-1));
    end if;
end function;



signal finalRcon : rcon_t;
signal finalWords : words_t;

signal update_ctr : unsigned(log2(CYCLES_PER_KEY)-1 downto 0);


begin

assert CYCLES_PER_KEY /= 3 severity failure;


-- aes_nk is never changed if this process is not generated
-- -> allows synthesis optimization due to constant NK 
gen_fixed: if AES_KEYSIZE_DYNAMIC generate 
    process (Clock)
    begin
    if rising_edge(Clock) then
        if init = '1' then
            aes_nk <= AES_NK_SEL(to_integer(unsigned(keysize))); 
        end if;
    end if;
    end process;
end generate;



process (Clock)

    variable v_W : words_t;

    -- v_wordIdxRemNK equals index of next word to calculate modulo Nk.
    variable v_wordIdxRemNK : wordidx_t; -- Range is 0 to 7 as max NK is 8 -> 3 bits
    variable v_Rcon : rcon_t;

begin
if rising_edge(Clock) then
    if Resetn = '0' then
        v_W := (others => (others => '-'));
        finalWords <= (others => (others => '-'));
        finalRCon <= (others => '-');

        update_ctr <= to_unsigned(0, update_ctr'LENGTH);

    else
        -- TODO test different init scheme 
        if init = '1' then

            update_ctr <= to_unsigned(0, update_ctr'LENGTH);
            v_wordIdxRemNK := to_unsigned(0, wordidx_t'LENGTH);

            if reverse /= '1' then
                for i in 0 to AES_MAX_NK-1 loop
                    v_W(i) := userKey(userKey'HIGH-32*i downto userKey'HIGH-31-32*i); 
                end loop;

                v_RCon := x"01"; 

                -- Set finalWords and finalRcon to don't care to show that they are not valid anymore
                finalWords <= (others => (others => '-'));
                finalRCon <= (others => '-');

            else
                -- This assumes that before, a non-reversed keyexpansion ran until its last round 
                v_W := finalWords;
                v_RCon := finalRcon; 

            end if;


        elsif calcNextRoundKey = '1' or (update_ctr'LENGTH > 0 and update_ctr /= 0) then
            -- Calculate words for next round key until another full key has been calculated

            update_ctr <= update_ctr + 1;

            -- Do up to NB updates since next round key is always NB words
            for i in 0 to AES_NB/CYCLES_PER_KEY-1 loop

                if reverse = '1' then
                    v_wordIdxRemNK := v_wordIdxRemNK - 1 when v_wordIdxRemNK /= 0 
                        else resize(aes_nk-1, wordidx_t'LENGTH); 

                    -- Check if we use the RCon constant in this iteration
                    -- and update it before calculating the previous word 
                    if v_wordIdxRemNK = 0 then
                        v_RCon := prevRCon(v_RCon);
                    end if;
                end if;

                -- Calculate one word, then shift the words left/right (depending on forward/reverse) and insert word in free spot 
                if reverse /= '1' then
                    shift_in_word(v_W, false, 
                        nextWord(v_W, v_RCon, '0', v_wordIdxRemNK, aes_nk));
                else
                    shift_in_word(v_W, true, 
                        nextWord(v_W, v_RCon, '1', v_wordIdxRemNK, aes_nk));
                end if;


                if reverse /= '1' then
                    -- For forward mode: Check if we used the RCon constant 
                    if v_wordIdxRemNK = 0 then
                        v_RCon := nextRcon(v_RCon); -- Calculate the next RCon
                    end if;

                    v_wordIdxRemNK := v_wordIdxRemNK + 1 when v_wordIdxRemNK /= aes_nk-1 
                        else to_unsigned(0, wordidx_t'LENGTH); 
                end if;
            end loop;

            if reverse /= '1' then 
                -- Store the most recently calculated W as finalW 
                finalRcon <= v_RCon; -- Store the lastest used RCon in finalRCon
                finalWords <= v_W;
            end if;
        end if;

    end if;

    -- Round key always equals the four lowest words 
    for i in 0 to AES_NB-1 loop
        roundKey(roundKey'HIGH-32*i downto roundKey'HIGH-31-32*i) <= v_W(i);
    end loop;
    
end if;
end process;



end architecture;
