/***************************** Include Files *******************************/
#include "AES.h"
#include "AES_inner.h"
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






/**
 * @brief Set multiple configuration parameters at once
 * 
 * @param InstancePtr 
 * @param chainMode 
 */

void AES_Setup(AES_Channel* InstancePtr, ChainingMode chainMode, const void* key, const void* IV)
{  
	// Need to read old cr to not overwrite other configuration data like the priority
    uint32_t cr = AES_ReadReg(InstancePtr, AES_CR_OFFSET);

    // Set chaining mode: Set bit 5 and 6
    setBits(&cr, (uint32_t)chainMode & 0x3, CHAIN_MODE_POS, CHAIN_MODE_LEN);

    AES_WriteReg(InstancePtr, AES_CR_OFFSET, cr);

	if (key != NULL)
		AES_SetKey(InstancePtr, key);

	if (IV != NULL) {
		memcpy(InstancePtr->IV, IV, chainMode == AES_CHAINING_MODE_CBC ? AES_BLOCKSIZE : AES_BLOCKSIZE-4); 
		InstancePtr->IsIVSet = 1;
	}
}




void AES_SetPriority(AES_Channel* InstancePtr, uint32_t priority)
{
	AssertVoid(priority <= AES_MAX_PRIORITY);
	uint32_t cr = AES_ReadReg(InstancePtr, AES_CR_OFFSET);
    setBits(&cr, priority, PRIORITY_POS, PRIORITY_LEN);
    AES_WriteReg(InstancePtr, AES_CR_OFFSET, cr);
}

uint32_t AES_GetPriority(AES_Channel* InstancePtr)
{
    uint32_t cr = AES_ReadReg(InstancePtr, AES_CR_OFFSET);
    return getBits(cr, PRIORITY_POS, PRIORITY_LEN);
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

uint32_t AES_GetInterruptEnabled(AES_Channel* InstancePtr)
{
	uint32_t cr = AES_ReadReg(InstancePtr, AES_CR_OFFSET);
    return getBits(cr, CCFIE_POS, CCFIE_LEN);
}



#if !AES_REG_KEY_WRITEONLY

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


void AES_SetData(AES_Channel* InstancePtr, const void* source, const void* dest, uint32_t size)
{
    // Ensure that data addresses are valid and aligned
    AssertVoid(source != NULL && (uintptr_t)source % AES_BLOCKSIZE == 0);
    AssertVoid(dest != NULL && (uintptr_t)dest % AES_BLOCKSIZE == 0);
    AssertVoid(size != 0); // TODO can accelerator handle size = 0?

	AES_WriteReg(InstancePtr, AES_DINR_ADDR_OFFSET, (uintptr_t)source);
	AES_WriteReg(InstancePtr, AES_DOUTR_ADDR_OFFSET, (uintptr_t)dest);
	AES_WriteReg(InstancePtr, AES_DATASIZE_OFFSET, size);
}


/**
 * @brief Whether the AES unit has a pending computation job for this channel
 * 
 * @param InstancePtr 
 * @return uint32_t 1 when active, 0 when inactive
 */
uint32_t AES_IsBusy(AES_Channel* InstancePtr)
{
	return getBits(AES_ReadReg(InstancePtr, AES_CR_OFFSET), EN_POS, EN_LEN);
}





void AES_StartEncrypt(AES_Channel* InstancePtr, const void* source, const void* dest, uint32_t size)
{
	AES_SetData(InstancePtr, source, dest, size);
	AES_StartMode(InstancePtr, AES_MODE_ENCRYPT);
}

void AES_StartDecrypt(AES_Channel* InstancePtr, const void* source, const void* dest, uint32_t size)
{
	AES_SetData(InstancePtr, source, dest, size);
	AES_StartMode(InstancePtr, AES_MODE_DECRYPT);
}

void AES_Encrypt(AES_Channel* InstancePtr, const void* source, const void* dest, uint32_t size)
{
	AES_StartEncrypt(InstancePtr, source, dest, size);
	while (AES_IsBusy(InstancePtr)) {}
}

void AES_Decrypt(AES_Channel* InstancePtr, const void* source, const void* dest, uint32_t size)
{
	AES_StartDecrypt(InstancePtr, source, dest, size);
	while (AES_IsBusy(InstancePtr)) {}
}


void AES_EncryptData(AES_Channel* InstancePtr) 
{
	AES_StartEncryptData(InstancePtr);
	while (AES_IsBusy(InstancePtr)) {}
}

void AES_DecryptData(AES_Channel* InstancePtr) 
{
	AES_StartDecryptData(InstancePtr);
	while (AES_IsBusy(InstancePtr)) {}
}

void AES_StartEncryptData(AES_Channel* InstancePtr)
{
	// Verify that data parameters are set correctly
	AssertVoid((void*)AES_ReadReg(InstancePtr, AES_DINR_ADDR_OFFSET) != NULL &&
		(void*)AES_ReadReg(InstancePtr, AES_DOUTR_ADDR_OFFSET) != NULL);
	AES_StartMode(InstancePtr, AES_MODE_ENCRYPT);
}

void AES_StartDecryptData(AES_Channel* InstancePtr)
{
	// Verify that data parameters are set correctly
	AssertVoid(AES_ReadReg(InstancePtr, AES_DINR_ADDR_OFFSET) != 0 &&
		AES_ReadReg(InstancePtr, AES_DOUTR_ADDR_OFFSET) != 0);
	AES_StartMode(InstancePtr, AES_MODE_DECRYPT);
}



/*
 * Necessary for Tag calculation 
 * TODO put in helper file
*/
uint32_t prvEndianSwap32(uint32_t i) {
	uint32_t x = (i & 0xff) << 24;
	x |= (i & 0xff00) << 8;
	x |= (i & 0xff0000) >> 8;
	x |= (i & 0xff000000) >> 24;
	return x;
}



void AES_RunGCM(AES_Channel* InstancePtr, const void* header, uint32_t headerLen,
    const void* payloadSource, void* payloadDest, uint32_t payloadLen, uint8_t outTag[AES_BLOCKSIZE], Mode mode)
{
	// TODO problem with interrupt: Fired after every phase -> set callbackfn to NULL until the final step 
	AES_CallbackFn cbFn = InstancePtr->CallbackFn;
	InstancePtr->CallbackFn = NULL; 

	// 1. Init phase TODO do in setup? Only must do once to calculate H, then it is sufficient to remove Susp
	// Mode only matters for payload phase -> simply use encryption mode for all other phases
	AES_StartGCM(InstancePtr, AES_MODE_ENCRYPT, AES_GCM_PHASE_INIT);
	while (AES_IsBusy(InstancePtr)) {}

	// 2. Header phase
	if (headerLen > 0) {
		AES_SetData(InstancePtr, header, NULL, headerLen);
		AES_StartGCM(InstancePtr, AES_MODE_ENCRYPT, AES_GCM_PHASE_HEADER);
		while (AES_IsBusy(InstancePtr)) {}
	}
	// 3. Payload phase
	if (payloadLen > 0) { // TODO what if I start the core with len == 0 ?
		AES_SetData(InstancePtr, payloadSource, payloadDest, payloadLen);
		AES_StartGCM(InstancePtr, mode, AES_GCM_PHASE_PAYLOAD);
		while (AES_IsBusy(InstancePtr)) {}
	}

	// Set callback so it is actually called once the interrupt fires for the final phase
	InstancePtr->CallbackFn = cbFn; 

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
	AES_SetData(InstancePtr, finalData, outTag, AES_BLOCKSIZE);
	AES_StartGCM(InstancePtr, AES_MODE_ENCRYPT, AES_GCM_PHASE_FINAL);
	while (AES_IsBusy(InstancePtr)) {}

}

void AES_EncryptGCM(AES_Channel* InstancePtr, const void* header, uint32_t headerLen,
    const void* payloadSource, void* payloadDest, uint32_t payloadLen, uint8_t outTag[AES_BLOCKSIZE])
{
	AES_RunGCM(InstancePtr, header, headerLen, payloadSource, payloadDest, payloadLen, outTag, AES_MODE_ENCRYPT);
}

/*
 * @return 1 if the tag for the decrypted data matches the given tag
*/
int AES_DecryptGCM(AES_Channel* InstancePtr, const void* header, uint32_t headerLen,
    const void* payloadSource, void* payloadDest, uint32_t payloadLen, const uint8_t tag[AES_BLOCKSIZE])
{
	uint8_t decryptedTag[AES_BLOCKSIZE];

	AES_RunGCM(InstancePtr, header, headerLen, payloadSource, payloadDest, payloadLen, decryptedTag, AES_MODE_DECRYPT);

	return 0 == memcmp(decryptedTag, tag, AES_BLOCKSIZE); 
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
	// TODO improve
	return getBits(sr, SR_RDERR_POS, 1) * AES_ERROR_READ  |  getBits(sr, SR_WRERR_POS, 1) * AES_ERROR_WRITE;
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
		uint32_t sr = AES_ReadReg(InstancePtr->Channels[channelIdx / 8], AES_SR_OFFSET); 
		uint32_t IRQ_Bits = getBits(sr, SR_IRQ_POS, 8);

		if (IRQ_Bits != 0) 
		{
			// Write SR back to clear the IRQ signals
			AES_WriteReg(InstancePtr->Channels[channelIdx / 8], AES_SR_OFFSET, sr);

			// Call Callback function for each interrupt
			for (int i = 0; i < 8 && i + channelIdx < AES_NUM_CHANNELS; i++)
			{
				AES_Channel* channel = &InstancePtr->Channels[channelIdx+i];
				if ((IRQ_Bits & (1 << i)) && channel->CallbackFn != NULL)
				{
					(channel->CallbackFn)(channel->CallbackRef);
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
