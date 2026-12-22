/***************************** Include Files *******************************/
#include "AES.h"
#include "AES_hw.h"

// TODO xilinx imports in separate file?

// Xilinx file for return codes
#include "xstatus.h" // Comment out if file does not exist 
#ifndef XST_SUCCESS
#define XST_SUCCESS                     0L
#endif
#ifndef XST_FAILURE
#define XST_FAILURE                     1L
#endif

#ifndef NULL
#define NULL ((void*)0)
#endif

// Xilinx file for making assertions
//TODO non-xil assert macros must call some assert() function before returning
#include "xil_assert.h" // Comment out if file does not exist
#ifdef Xil_AssertVoid
#define AssertVoid(cond) Xil_AssertVoid(cond)
#else
#define AssertVoid(cond) {if (!(cond))return;}
#endif
#ifdef Xil_AssertNonvoid
#define AssertNonvoid(cond) Xil_AssertVoid(cond)
#else
#define AssertNonvoid(cond) {if (!(cond))return XST_FAILURE;}
#endif




/**************************   Private variables **********************/
// Parameter file that should contain the constants in the config;
// Comment it out if it does not exist
#include "xparameters.h"

static AES_Config AES_ConfigTable[] = {
	{
		.DeviceId = 0, // if this constant is not automatically generated, set it manually (e.g. to 0)
		.BaseAddress = XPAR_AES_UNIT_0_BASEADDR, // base address from xparameters.h; set manually if xparameters.h does not exist
	}
};



/*************************** Private Function declarations **********************/
uint32_t getBits(uint32_t val, uint32_t lowestBitIndex, uint32_t bitLen);
void setBits(uint32_t* ptr, uint32_t bits, uint32_t lowestBitIndex, uint32_t bitLen);

/*************************** Function definitions **********************/

AES_Config *AES_LookupConfig(uint16_t DeviceId)
{
	for (unsigned i = 0; i < sizeof(AES_ConfigTable) / sizeof(AES_Config); i++)
		if (DeviceId == AES_ConfigTable[i].DeviceId)
			return &AES_ConfigTable[i];

	return NULL;
}

int AES_CfgInitialize(AES *InstancePtr, const AES_Config *ConfigPtr)
{
	AssertNonvoid(ConfigPtr != NULL);
	return AES_Initialize(InstancePtr, ConfigPtr->BaseAddress); 

    return 0;
}

int AES_Initialize(AES *InstancePtr, uintptr_t BaseAddress) 
{
	AssertNonvoid(InstancePtr != NULL);
    InstancePtr->BaseAddress = BaseAddress;
	InstancePtr->nextFreeChannel = 0;

	for (uint32_t i = 0; i < AES_NUM_CHANNELS; i++)
	{
		InstancePtr->Channels[i] = (AES_Channel){
			.BaseAddress = BaseAddress +  (i << AES_ADDR_REGISTER_BITS),
			.IsOccupied = 0,
			.CallbackFn = NULL,
			.CallbackRef = NULL
		};
	}

}

// TODO critical region
AES_Channel* AES_AcquireChannel(AES* InstancePtr, uint32_t priority)
{
	unsigned i = InstancePtr->nextFreeChannel; 
	do {
		AES_Channel* channel = &InstancePtr->Channels[i];
		if  (0 == channel->IsOccupied) {
			channel->IsOccupied = 1;

			InstancePtr->nextFreeChannel++;

			AES_SetPriority(channel, priority);

			return channel; 
		}
		i = (i + 1) % AES_NUM_CHANNELS;
	} while (i != InstancePtr->nextFreeChannel);
	
	return NULL;
}

int32_t AES_ReleaseChannel(AES* InstancePtr, AES_Channel* ChannelPtr) {

	for (unsigned i = 0; i < AES_NUM_CHANNELS; i++) {
		if (ChannelPtr == &InstancePtr->Channels[i]) {
			ChannelPtr->IsOccupied = 0;
			if (i < InstancePtr->nextFreeChannel)
				InstancePtr->nextFreeChannel = i;
			return XST_SUCCESS; 
	 	}
	}

	// ChannelPtr not found
	return XST_FAILURE; 
}




void AES_SetKey(AES_Channel* InstancePtr, const uint8_t key[AES_KEYSIZE])
{
   for (uint32_t i = 0; i < AES_KEYSIZE; i+=4)
        AES_WriteReg(InstancePtr, AES_KEYR_OFFSET+i, *(uint32_t*)(key+i));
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

/**
 * @brief Set multiple configuration parameters at once
 * 
 * @param InstancePtr 
 * @param mode 
 * @param chainMode 
 * @param enabled 
 * @param gcmPhase 
 */
void AES_Setup(AES_Channel* InstancePtr, Mode mode, ChainingMode chainMode, uint32_t enabled, KeySize_Sel keysize, GCMPhase gcmPhase)
{  
	// Need to read old cr to not overwrite other configuration data like the priority
    uint32_t cr = AES_ReadReg(InstancePtr, AES_CR_OFFSET);

    // Set mode
    setBits(&cr, (uint32_t)mode, MODE_POS, MODE_LEN);
    // Set chaining mode: Set bit 5 and 6
    setBits(&cr, (uint32_t)chainMode & 0x3, CHAIN_MODE_POS, CHAIN_MODE_LEN);
    // Set chaining mode: Set bit 16
    //setBits(&cr, (uint32_t)chainMode >> 2, CHAIN_MODE_POS2, CHAIN_MODE_LEN2);
    // Set GCMPhase
    setBits(&cr, (uint32_t)gcmPhase, GCM_PHASE_POS, GCM_PHASE_LEN);

	// Set Keysize 
	setBits(&cr, (uint32_t)keysize, KEYSIZE_SEL_POS, KEYSIZE_SEL_LEN);

    // Set enabled
    setBits(&cr, enabled, EN_POS, EN_LEN);

    AES_WriteReg(InstancePtr, AES_CR_OFFSET, cr);
}


void AES_SetMode(AES *InstancePtr, Mode mode)
{
    uint32_t cr = AES_ReadReg(InstancePtr, AES_CR_OFFSET);
    setBits(&cr, (uint32_t)mode, MODE_POS, MODE_LEN);
    AES_WriteReg(InstancePtr, AES_CR_OFFSET, cr);
}


void AES_SetChainingMode(AES_Channel* InstancePtr, ChainingMode chainMode)
{
    uint32_t cr = AES_ReadReg(InstancePtr, AES_CR_OFFSET);
    // Set bit 5 and 6
    setBits(&cr, (uint32_t)chainMode & 0x3, CHAIN_MODE_POS, CHAIN_MODE_LEN);
    // Set bit 16; would only be necessary if chainMode could be >= 4
    //setBits(&cr, (uint32_t)chainMode >> 2, CHAIN_MODE_POS2, CHAIN_MODE_LEN2);
    AES_WriteReg(InstancePtr, AES_CR_OFFSET, cr);
}

void AES_SetGCMPhase(AES_Channel* InstancePtr, GCMPhase gcmPhase)
{
    uint32_t cr = AES_ReadReg(InstancePtr, AES_CR_OFFSET);
    setBits(&cr, (uint32_t)gcmPhase, GCM_PHASE_POS, GCM_PHASE_LEN);

    AES_WriteReg(InstancePtr, AES_CR_OFFSET, cr);
}

void AES_SetPriority(AES_Channel* InstancePtr, uint32_t priority)
{
	AssertVoid(priority <= AES_MAX_PRIORITY);
	uint32_t cr = AES_ReadReg(InstancePtr, AES_CR_OFFSET);
    setBits(&cr, priority, PRIORITY_POS, PRIORITY_LEN);
    AES_WriteReg(InstancePtr, AES_CR_OFFSET, cr);
}


/** * @brief Enable interrupts and set callbacks
 * 
 * @param InstancePtr 
 * @param TODO 
 */
void AES_EnableInterrupt(AES_Channel* InstancePtr, AES_CallbackFn callbackFn, void* callbackRef)
{
	InstancePtr->CallbackFn = callbackFn;
	InstancePtr->CallbackRef = callbackRef;

	uint32_t cr = AES_ReadReg(InstancePtr, AES_CR_OFFSET);
    setBits(&cr, 1, CCFIE_POS, CCFIE_LEN);
    AES_WriteReg(InstancePtr, AES_CR_OFFSET, cr);
}

void AES_DisableInterrupt(AES_Channel* InstancePtr)
{
	uint32_t cr = AES_ReadReg(InstancePtr, AES_CR_OFFSET);
    setBits(&cr, 0, CCFIE_POS, CCFIE_LEN);
    AES_WriteReg(InstancePtr, AES_CR_OFFSET, cr);
}


/**
 * @brief Enables the AES Unit so it starts its calculation according to the configuration
 * 
 * @param InstancePtr 
 */
void AES_startComputation(AES_Channel* InstancePtr)
{
    uint32_t cr = AES_ReadReg(InstancePtr, AES_CR_OFFSET);
    setBits(&cr, 1, EN_POS, EN_LEN);
    AES_WriteReg(InstancePtr, AES_CR_OFFSET, cr);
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


void AES_GetIV(AES_Channel* InstancePtr, uint8_t outIV[AES_BLOCKSIZE])
{
	for (uint32_t i = 0; i < AES_BLOCKSIZE; i+=4)
		*(uint32_t*)(outIV+i) = AES_ReadReg(InstancePtr, AES_IVR_OFFSET+i);
}

void AES_GetKey(AES *InstancePtr, uint8_t outKey[AES_KEYSIZE])
{
   for (int i = 0; i < AES_KEYSIZE; i+=4)
        *(uint32_t*)(outKey+i) = AES_ReadReg(InstancePtr, AES_KEYR_OFFSET+i);
}
#endif

Mode AES_GetMode(AES *InstancePtr)
{
    return (Mode)getBits(AES_ReadReg(InstancePtr, AES_CR_OFFSET), MODE_POS, MODE_LEN);
}

ChainingMode AES_GetChainingMode(AES_Channel* InstancePtr)
{
    uint32_t cr = AES_ReadReg(InstancePtr, AES_CR_OFFSET);
	// read bit 5 and 6
	uint32_t chMode = getBits(cr, CHAIN_MODE_POS, CHAIN_MODE_LEN);
	// read bit 16
	//chMode |= getBits(cr, CHAIN_MODE_POS2, CHAIN_MODE_LEN2) << CHAIN_MODE_LEN;
    return (ChainingMode)chMode;
}

GCMPhase AES_GetGCMPhase(AES_Channel* InstancePtr)
{
    uint32_t cr = AES_ReadReg(InstancePtr, AES_CR_OFFSET);
    return (GCMPhase)getBits(cr, GCM_PHASE_POS, GCM_PHASE_LEN);
}

uint32_t AES_GetPriority(AES_Channel* InstancePtr)
{
    uint32_t cr = AES_ReadReg(InstancePtr, AES_CR_OFFSET);
    return getBits(cr, PRIORITY_POS, PRIORITY_LEN);
}

uint32_t AES_GetInterruptEnabled(AES_Channel* InstancePtr)
{
	uint32_t cr = AES_ReadReg(InstancePtr, AES_CR_OFFSET);
    return getBits(cr, CCFIE_POS, CCFIE_LEN);
}

/**
 * @brief Whether the AES unit has a pending computation job for this channel
 * 
 * @param InstancePtr 
 * @return uint32_t 1 when active, 0 when inactive
 */
uint32_t AES_isActive(AES_Channel* InstancePtr)
{
	return getBits(AES_ReadReg(InstancePtr, AES_CR_OFFSET), EN_POS, EN_LEN);
}


void AES_PerformKeyExpansion(AES_Channel* InstancePtr)
{
	Mode prevMode = AES_GetMode(InstancePtr);
	AES_SetMode(InstancePtr, MODE_KEYEXPANSION);
	AES_startComputation(InstancePtr);
	AES_waitUntilCompleted(InstancePtr);
	AES_SetMode(InstancePtr, prevMode);
}

/*
 * Start the Computation in Chaining mode chmode. 
 * @param chmode   The chaining mode. Only ECB, CBC and CTR are supported
 * @param IV       The initialization vector. In ECB, it is ignored, in CTR mode, the last 4 bytes are ignored
*/
void AES_startComputationMode(AES_Channel* InstancePtr, ChainingMode chmode, int encrypt, const void* data, void* outData, uint32_t size,
	const uint8_t IV[AES_BLOCKSIZE])
{
	AssertVoid(chmode != CHAINING_MODE_GCM);

	if (chmode == CHAINING_MODE_CBC)
	{
		AES_SetIV(InstancePtr, IV);
	}
	else if (chmode == CHAINING_MODE_CTR)
	{
		AES_SetIV_Ctr(InstancePtr, IV, MODE_CTR_IV_INIT);
	}
	
	AES_SetDataParameters(InstancePtr, data, outData, size);
	AES_Setup(InstancePtr, encrypt == 1 ? MODE_ENCRYPTION : MODE_DECRYPTION, chmode, 1, KEYSIZE_SEL_128, GCM_PHASE_INIT);
}


void AES_startComputationECB(AES_Channel* InstancePtr, int encrypt, const void* data, void* outData, uint32_t size,
 	AES_CallbackFn callbackFn, void* callbackRef)
{	
	InstancePtr->CallbackFn[channel] = callbackFn;
	InstancePtr->CallbackRef[channel] = callbackRef;
	
	AES_SetDataParameters(InstancePtr, channel, data, outData, size);
	// Setup Data and set Enable = 1 to start the encryption/decryption
	AES_Setup(InstancePtr, channel, encrypt == 1 ? MODE_ENCRYPTION : MODE_DECRYPTION, CHAINING_MODE_ECB, 1, KEYSIZE_SEL_128, GCM_PHASE_INIT);
}

void AES_startComputationCBC(AES_Channel* InstancePtr, int encrypt, const void* data, void* outData, uint32_t size,
	const uint8_t IV[AES_BLOCKSIZE], AES_CallbackFn callbackFn, void* callbackRef)
{
	InstancePtr->CallbackFn[channel] = callbackFn;
	InstancePtr->CallbackRef[channel] = callbackRef;
	
	AES_SetIV(InstancePtr, channel, IV);
	AES_SetDataParameters(InstancePtr, channel, data, outData, size);
	// Setup Control and set Enable = 1 to start the encryption/decryption
	AES_Setup(InstancePtr, channel, encrypt == 1 ? MODE_ENCRYPTION : MODE_DECRYPTION, CHAINING_MODE_CBC, 1, KEYSIZE_SEL_128, GCM_PHASE_INIT);
}

/*
 * Chaining mode CTR.  As encryption and decryption are the same operation, this function doesnt have an encrypt parameter
*/
void AES_startComputationCTR(AES_Channel* InstancePtr, const void* data, void* outData, uint32_t size,
	const uint8_t IV[AES_BLOCKSIZE-4], AES_CallbackFn callbackFn, void* callbackRef)
{
	InstancePtr->CallbackFn[channel] = callbackFn;
	InstancePtr->CallbackRef[channel] = callbackRef;

	AES_SetIV_Ctr(InstancePtr, channel, IV, MODE_CTR_IV_INIT);
	AES_SetDataParameters(InstancePtr, channel, data, outData, size);
	// Setup Control and set Enable = 1 to start the encryption/decryption
	AES_Setup(InstancePtr, channel, MODE_ENCRYPTION, CHAINING_MODE_CTR, 1, KEYSIZE_SEL_128, GCM_PHASE_INIT);
}

void AES_startComputationGCM(AES_Channel* InstancePtr, int encrypt, const void* header, uint32_t headerLen,
	const void* payload, void* outProcessedPayload, uint32_t payloadLen, const uint8_t IV[12], AES_CallbackFn callbackFn, void* callbackRef)
{
	AES_SetIV_Ctr(InstancePtr, channel, IV, MODE_GCM_IV_INIT);

	// Start Init phase
	AES_Setup(InstancePtr, channel, MODE_ENCRYPTION, CHAINING_MODE_GCM, 1, KEYSIZE_SEL_128, GCM_PHASE_INIT);

	// Process Header
	if (headerLen > 0)
	{
		// wait until Init Phase is complete
		AES_waitUntilCompleted(InstancePtr, channel);
		// If there's no payload phase, register callbacks now so they're called after the header phase
		if (payloadLen == 0) {
			InstancePtr->CallbackFn[channel] = callbackFn;
			InstancePtr->CallbackRef[channel] = callbackRef;
		}
		AES_SetDataParameters(InstancePtr, channel, header, NULL, headerLen);
		// enable with Phase Header
		AES_Setup(InstancePtr, channel, MODE_ENCRYPTION, CHAINING_MODE_GCM, 1, KEYSIZE_SEL_128, GCM_PHASE_HEADER);
	}
	// Process Payload
	if (payloadLen > 0)
	{
		// wait until Init / Header Phase is complete
		AES_waitUntilCompleted(InstancePtr, channel);
		// Register callbacks
		InstancePtr->CallbackFn[channel] = callbackFn;
		InstancePtr->CallbackRef[channel] = callbackRef;

		AES_SetDataParameters(InstancePtr, channel, payload, outProcessedPayload, payloadLen);
		// enable with Phase Payload
		AES_Setup(InstancePtr, channel, encrypt == 1 ? MODE_ENCRYPTION : MODE_DECRYPTION, CHAINING_MODE_GCM, 1, KEYSIZE_SEL_128, GCM_PHASE_PAYLOAD);
	}
}

uint32_t prvEndianSwap32(uint32_t i) {
	uint32_t x = (i & 0xff) << 24;
	x |= (i & 0xff00) << 8;
	x |= (i & 0xff0000) >> 8;
	x |= (i & 0xff000000) >> 24;
	return x;
}

void AES_calculateTagGCM(AES_Channel* InstancePtr, uint32_t headerLen, uint32_t payloadLen, uint8_t outTag[AES_BLOCKSIZE])
{
	AES_SetGCMPhase(InstancePtr, GCM_PHASE_FINAL);
	// Set the IV in the final round:  First 12 bytes are the Nonce, last 4 bytes are 0x000000001
	// No need to write the Nonce again, as it is already there from the payload phase: Only need to write last word
	AES_WriteReg(InstancePtr, AES_IVR_OFFSET+AES_BLOCKSIZE-4, MODE_GCM_IV_FINAL);

	// Use headerLen (64 bit) ||  payloadLen(64 bit) as data block in final round
	uint8_t finalData[AES_BLOCKSIZE];
	*(uint32_t*)finalData = 0;
	*(uint32_t*)(finalData+8) = 0;
#if AES_BYTE_ORDER == LITTLE_ENDIAN
	*(uint32_t*)(finalData+4) = prvEndianSwap32(headerLen*8);
	*(uint32_t*)(finalData+12) = prvEndianSwap32(payloadLen*8);
#else
	*(uint32_t*)(finalData+4) = headerLen*8;
	*(uint32_t*)(finalData+12) = payloadLen*8;
#endif
	AES_SetDataParameters(InstancePtr, finalData, outTag, AES_BLOCKSIZE);
	AES_startComputation(InstancePtr);
	AES_waitUntilCompleted(InstancePtr);
}


void AES_SetDataParameters(AES_Channel* InstancePtr, const void* source, const void* dest, uint32_t size)
{
	AES_WriteReg(InstancePtr, AES_DINR_ADDR_OFFSET, (uintptr_t)source);
	AES_WriteReg(InstancePtr, AES_DOUTR_ADDR_OFFSET, (uintptr_t)dest);
	AES_WriteReg(InstancePtr, AES_DATASIZE_OFFSET, size);
}

void AES_processDataECB(AES_Channel* InstancePtr, int encrypt, const void* data, void* outData, uint32_t size)
{
	AES_startComputationECB(InstancePtr, encrypt, data, outData, size, NULL, NULL);
	AES_waitUntilCompleted(InstancePtr);
}

void AES_processDataCBC(AES_Channel* InstancePtr, int encrypt, const void* data, void* outData, uint32_t size, const uint8_t IV[AES_BLOCKSIZE])
{
	AES_startComputationCBC(InstancePtr encrypt, data, outData, size, IV, NULL, NULL);
	AES_waitUntilCompleted(InstancePtr);
}

void AES_processDataCTR(AES_Channel* InstancePtr, const void* data, void* outData, uint32_t size, const uint8_t IV[AES_BLOCKSIZE-4])
{
	AES_startComputationCTR(InstancePtr, data, outData, size, IV, NULL, NULL);
	AES_waitUntilCompleted(InstancePtr); 
}

void AES_processDataGCM(AES_Channel* InstancePtr, int encrypt, const void* header, uint32_t headerLen, 
	void* payload, void* outProcessedPayload, uint32_t payloadLen, const uint8_t IV[12], uint8_t outTag[AES_BLOCKSIZE])
{
	AES_startComputationGCM(InstancePtr, encrypt, header, headerLen, payload, outProcessedPayload, payloadLen, IV, NULL, NULL);
	AES_waitUntilCompleted(InstancePtr);
	AES_calculateTagGCM(InstancePtr, headerLen, payloadLen, outTag);
}


/**
 * @brief clears the CCF flag, which indicates that the computation has completed.
 *  This should usually not be necessary, as the flag is cleared automatically when a new computation starts
 * @param InstancePtr 
 * @param channel 
 */
void AES_clearCompletedStatus(AES_Channel* InstancePtr)
{
    uint32_t cr = AES_ReadReg(InstancePtr, AES_CR_OFFSET);
    setBits(&cr, 1, CCFC_POS, CCFC_LEN);
    AES_WriteReg(InstancePtr, AES_CR_OFFSET, cr);
    setBits(&cr, 0, CCFC_POS, CCFC_LEN);
    AES_WriteReg(InstancePtr, AES_CR_OFFSET, cr);
}

void AES_waitUntilCompleted(AES_Channel* InstancePtr)
{
	while (AES_isComputationCompleted(InstancePtr) == 0)
		;
}

int AES_isComputationCompleted(AES_Channel* InstancePtr)
{
	uint32_t CCF = getBits(AES_ReadReg(InstancePtr, AES_SR_OFFSET), SR_CCF_POS, SR_CCF_LEN);
	return  (CCF & (1 << (channel%8))) != 0;
}

/*****************************************************************************/
/**
 * This function gets the error bits in the status.
 *
 * @param	InstancePtr is the driver instance we are working on
 *
 * @return	The error bits of the channel in the status register. 
 * 			The ERROR_WRITE bit indicates a write error, the ERROR_READ bit indicates a read error
 *
 *****************************************************************************/
uint32_t AES_GetError(AES_Channel* InstancePtr)
{
	uint32_t sr = AES_ReadReg(InstancePtr, AES_SR_OFFSET);
	return getBits(sr, SR_RDERR_POS+(channel%8), 1) * AES_ERROR_READ  |  getBits(sr, SR_WRERR_POS+(channel%8), 1) * AES_ERROR_WRITE;
}


/**
 * This function is the interrupt handler for the driver, it handles all the
 * interrupts. For the completion of a computation that has a callback function,
 * the callback function is called.
 *
 * @param	HandlerRef is a reference pointer passed to the interrupt
 *			registration function. It will be a pointer to the driver
 *			instance we are working on
 *
 * @return	None
 * */
void AES_IntrHandler(void *HandlerRef)
{
    AES* InstancePtr = (AES*)HandlerRef;

	/* Check which interrupts have fired by reading SR;
	 * each SR contains the IRQ bits of up to 8 channels
	 */
    for (int channelIdx = 0; channelIdx < AES_NUM_CHANNELS; channelIdx += 8) {
		uint32_t SR = AES_ReadReg(InstancePtr, AES_SR_OFFSET);
		uint32_t IRQ_Bits = getBits(SR, SR_IRQ_POS, 8);

		if (IRQ_Bits != 0) 
		{
			// Write SR back to clear the IRQ signals
			AES_WriteReg(InstancePtr, SR);

			// Call Callback function for each interrupt
			for (int i = 0; i < 8 && i + channelIdx < AES_NUM_CHANNELS; i++)
			{
				if ((Irq & (1 << i)) && InstancePtr->CallbackFn[i+channelIdx])
				{
					(InstancePtr->CallbackFn[i+channelIdx])(InstancePtr->CallbackRef[i+channelIdx]);
					// Set CallbackFn to NULL so it isn't called later unintentionally
					InstancePtr->CallbackFn[i+channelIdx] = NULL;
				}
			}
		}
    }
}






// -------------
// private functions
// --------------
inline uint32_t getBits(uint32_t val, uint32_t lowestBitIndex, uint32_t bitLen)
{
	uint32_t highBits = (1 << bitLen) - 1; // has bitLen ones, e.g. 0b00000111 for bitLen=3
	return (val >> lowestBitIndex) & highBits;
}

// Sets the bits at lowestBitIndex to lowestBitIndex+bitLen-1 to bits.
inline void setBits(uint32_t* ptr, uint32_t bits, uint32_t lowestBitIndex, uint32_t bitLen)
{
	uint32_t highBits = (1 << bitLen) - 1; // has bitLen ones, e.g. 0b00000111 for bitLen=3
	// Clear bits
	uint32_t clearMask = ~(highBits << lowestBitIndex);
	*ptr &= clearMask;
	// Set the bits
	*ptr |= (bits & highBits) << lowestBitIndex;
}
