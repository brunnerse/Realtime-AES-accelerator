#include "AES_inner.h"

#include "AES.h"
#include "AES_hw.h"

// TODO different prefix for these functions?


void AES_StartMode(AES_Channel* InstancePtr, Mode mode) 
{
	uint32_t cr = AES_ReadReg(InstancePtr, AES_CR_OFFSET);

	ChainingMode chMode = (ChainingMode)getBits(cr, CHAIN_MODE_POS, CHAIN_MODE_LEN);

    AssertVoid(chMode != AES_CHAINING_MODE_GCM);

    if (chMode != AES_CHAINING_MODE_ECB) {
        AssertVoid(InstancePtr->IsIVSet);

        if (chMode == AES_CHAINING_MODE_CTR) {
            AES_SetIV_Ctr(InstancePtr, InstancePtr->IV, 0);
        } else {
            AES_SetIV(InstancePtr, InstancePtr->IV);
        }
    }

    setBits(&cr, mode, MODE_POS, MODE_LEN);
    cr |= (1 << EN_POS);

    AES_WriteReg(InstancePtr, AES_CR_OFFSET, cr);
}


void AES_StartGCM(AES_Channel* InstancePtr, Mode mode, GCMPhase phase) 
{
	uint32_t cr = AES_ReadReg(InstancePtr, AES_CR_OFFSET);

	AssertVoid(AES_CHAINING_MODE_GCM == (ChainingMode)getBits(cr, CHAIN_MODE_POS, CHAIN_MODE_LEN));

    AssertVoid(InstancePtr->IsIVSet);
    if (phase == AES_GCM_PHASE_PAYLOAD) {
        AES_SetIV_Ctr(InstancePtr, InstancePtr->IV, MODE_GCM_IV_INIT);
    } else if (phase == AES_GCM_PHASE_FINAL) {
        // Set the IV in the final round:  First 12 bytes are the Nonce, last 4 bytes are 0x000000001
        // No need to write the Nonce again, as it is already there from the payload phase: Only need to write last word
        AES_WriteReg(InstancePtr, AES_IVR_OFFSET+AES_BLOCKSIZE-4, MODE_GCM_IV_FINAL);
 //       AES_SetIV_Ctr(InstancePtr, InstancePtr->IV, MODE_GCM_IV_FINAL);
    }

    setBits(&cr, phase, GCM_PHASE_POS, GCM_PHASE_LEN);
    setBits(&cr, mode, MODE_POS, MODE_LEN);
    cr |= (1 << EN_POS);

    AES_WriteReg(InstancePtr, AES_CR_OFFSET, cr);
}




int AES_IsCCFlagSet(AES_Channel* InstancePtr)
{
	uint32_t CCF = getBits(AES_ReadReg(InstancePtr, AES_SR_OFFSET), SR_CCF_POS, SR_CCF_LEN);
	return CCF != 0; 
}

/**
 * @brief clears the CCF flag, which indicates that the computation has completed.
 *  This should usually not be necessary, as the flag is cleared automatically when a new computation starts
 * @param InstancePtr 
 * @param channel 
 */
void AES_ClearCCFlag(AES_Channel* InstancePtr)
{
    uint32_t cr = AES_ReadReg(InstancePtr, AES_CR_OFFSET);
    setBits(&cr, 1, CCFC_POS, CCFC_LEN);
    AES_WriteReg(InstancePtr, AES_CR_OFFSET, cr);
    setBits(&cr, 0, CCFC_POS, CCFC_LEN);
    AES_WriteReg(InstancePtr, AES_CR_OFFSET, cr);
}


void AES_SetDataParameters(AES_Channel* InstancePtr, const void* source, const void* dest, uint32_t size)
{
    // Ensure that data addresses are valid and aligned
    AssertVoid(source != NULL && source % AES_BLOCKSIZE == 0);
    AssertVoid(dest != NULL && dest % AES_BLOCKSIZE == 0);
    AssertVoid(size != 0); // TODO can accelerator handle size = 0?

	AES_WriteReg(InstancePtr, AES_DINR_ADDR_OFFSET, (uintptr_t)source);
	AES_WriteReg(InstancePtr, AES_DOUTR_ADDR_OFFSET, (uintptr_t)dest);
	AES_WriteReg(InstancePtr, AES_DATASIZE_OFFSET, size);
}



void AES_SetIV(AES_Channel* InstancePtr, const uint8_t IV[AES_BLOCKSIZE])
{
	for (uint32_t i = 0; i < AES_KEYSIZE; i+=4)
		AES_WriteReg(InstancePtr, AES_IVR_OFFSET+i, *(uint32_t*)(IV+i));
}

void AES_SetIV_Ctr(AES_Channel* InstancePtr, const uint8_t IV_Nonce[AES_BLOCKSIZE-4], uint32_t IV_Ctr) 
{
	for (uint32_t i = 0; i < AES_BLOCKSIZE-4; i+=4)
		AES_WriteReg(InstancePtr, AES_IVR_OFFSET+i, *(uint32_t*)(IV_Nonce+i));

	AES_WriteReg(InstancePtr, AES_IVR_OFFSET+AES_BLOCKSIZE-4, IV_Ctr);
}



void AES_SetSusp(AES_Channel* InstancePtr, const uint8_t Susp[AES_BLOCKSIZE])
{
	for (uint32_t i = 0; i < AES_BLOCKSIZE; i+=4)
		AES_WriteReg(InstancePtr, AES_SUSPR_OFFSET+i, *(uint32_t*)(Susp+i));
}

void AES_SetH(AES_Channel* InstancePtr, const uint8_t H[AES_BLOCKSIZE])
{
	for (uint32_t i = 0; i < AES_BLOCKSIZE; i+=4)
		AES_WriteReg(InstancePtr, AES_HR_OFFSET+i, *(uint32_t*)(H+i));
}


#if !AES_REG_KEY_WRITEONLY
/**
 * @brief Get the susp register content, which holds intermediate results for the GCM calculation
 * 
 * @param InstancePtr 
 * @param outSusp 
 */
void AES_GetSusp(AES_Channel* InstancePtr, const uint8_t outSusp[AES_BLOCKSIZE])
{
	for (uint32_t i = 0; i < AES_BLOCKSIZE; i+=4)
		*(uint32_t*)(outSusp+i) = AES_ReadReg(InstancePtr, AES_SUSPR_OFFSET+i);
}

void AES_GetH(AES_Channel* InstancePtr, const uint8_t outH[AES_BLOCKSIZE])
{
	for (uint32_t i = 0; i < AES_BLOCKSIZE; i+=4)
		*(uint32_t*)(outH+i) = AES_ReadReg(InstancePtr, AES_HR_OFFSET+i);
}
#endif