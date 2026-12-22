
#ifndef AES_H
#define AES_H

#ifdef __cplusplus
extern "C" {
#endif

/****************** Include Files ********************/
#include <stdint.h>
#include <string.h> // For memcmp

/**************************** Type Definitions *****************************/

//TODO comment about changing settings
#define AES_KEYSIZE_BITS 256 
#define AES_NUM_CHANNELS 8
#define AES_BYTE_ORDER LITTLE_ENDIAN
#define AES_REG_KEY_WRITEONLY 1


#define AES_BLOCKSIZE 16
#define AES_KEYSIZE  (AES_KEYSIZE_BITS/8) 

#define AES_MAX_PRIORITY (AES_NUM_CHANNELS-1)




#define AES_ERROR_NONE 0
#define AES_ERROR_READ 1
#define AES_ERROR_WRITE 2

typedef void (*AES_CallbackFn)(void* CallbackRef);

typedef struct {
	const uint16_t DeviceId;	 /**< Unique ID  of device */
	const uintptr_t BaseAddress; /**< Base address of device (IPIF) */
} AES_Config;

typedef struct {
    uintptr_t BaseAddress; /**< Device base address */ 
    uint8_t IsOccupied;
    AES_CallbackFn CallbackFn;
    void *CallbackRef;
} AES_Channel;

typedef struct {
	uintptr_t BaseAddress; /**< Base address of device (IPIF) */
    AES_Channel Channels[AES_NUM_CHANNELS];
    unsigned nextFreeChannel;
} AES;





typedef enum {
    MODE_ENCRYPTION = 0,
    MODE_KEYEXPANSION = 1,
    MODE_DECRYPTION = 2,
    MODE_KEYEXPANSION_AND_DECRYPTION = 3
} Mode;

typedef enum {
    CHAINING_MODE_ECB = 0,
    CHAINING_MODE_CBC = 1,
    CHAINING_MODE_CTR = 2,
	CHAINING_MODE_GCM = 3
} ChainingMode;

typedef enum {
	GCM_PHASE_INIT = 0,
	GCM_PHASE_HEADER = 1,
	GCM_PHASE_PAYLOAD = 2,
	GCM_PHASE_FINAL = 3
} GCMPhase;

typedef enum {
	KEYSIZE_SEL_128 = 0,
	KEYSIZE_SEL_196 = 1,
	KEYSIZE_SEL_256 = 2
} KeySize_Sel;




/************************** Function Prototypes ****************************/

/* Initialization: Either via config lookup or directly*/
AES_Config *AES_LookupConfig(uint16_t DeviceId);
int AES_CfgInitialize(AES *InstancePtr, const AES_Config *ConfigPtr);

int AES_Initialize(AES *InstancePtr, uintptr_t BaseAddress);


AES_Channel* AES_AcquireChannel(AES* InstancePtr, uint32_t priority); 
int32_t AES_ReleaseChannel(AES* InstancePtr, AES_Channel* ChannelPtr); 

void AES_EnableInterrupt(AES_Channel* InstancePtr, AES_CallbackFn callbackFn, void* callbackRef);
void AES_DisableInterrupt(AES_Channel* InstancePtr);

// TODO must set IV again each time we run it?
void AES_Encrypt(AES_Channel* InstancePtr, const void* source, const void* dest, uint32_t size);
void AES_Decrypt(AES_Channel* InstancePtr, const void* source, const void* dest, uint32_t size);

void AES_Run(AES_Channel* InstancePtr);

uint32_t AES_IsBusy(AES_Channel* InstancePtr);


void AES_SetKey(AES_Channel* InstancePtr, const uint8_t key[AES_KEYSIZE]);
void AES_SetDataParameters(AES_Channel* InstancePtr, const void* source, const void* dest, uint32_t size);
void AES_Setup(AES_Channel* InstancePtr, Mode mode, ChainingMode chainMode, uint32_t enabled, KeySize_Sel keysize, GCMPhase gcmPhase);
void AES_SetMode(AES *InstancePtr, Mode mode);
void AES_SetChainingMode(AES_Channel* InstancePtr, ChainingMode chainMode);
void AES_SetGCMPhase(AES_Channel* InstancePtr, GCMPhase gcmPhase);
void AES_SetPriority(AES_Channel* InstancePtr, uint32_t priority);
void AES_SetInterruptEnabled(AES_Channel* InstancePtr, uint32_t en);

void AES_SetInterruptCallback(AES_Channel* InstancePtr, AES_CallbackFn callbackFn, void* callbackRef);


void AES_SetIV(AES_Channel* InstancePtr, const uint8_t IV[AES_BLOCKSIZE]);
void AES_SetIV_Ctr(AES_Channel* InstancePtr, const uint8_t IV_Nonce[AES_BLOCKSIZE-4], uint32_t IV_Ctr);
void AES_SetSusp(AES_Channel* InstancePtr, const uint8_t Susp[AES_BLOCKSIZE]);
void AES_SetH(AES_Channel* InstancePtr, const uint8_t H[AES_BLOCKSIZE]);

Mode AES_GetMode(AES *InstancePtr);
ChainingMode AES_GetChainingMode(AES_Channel* InstancePtr);
GCMPhase AES_GetGCMPhase(AES_Channel* InstancePtr);
uint32_t AES_GetPriority(AES_Channel* InstancePtr); 
uint32_t AES_GetInterruptEnabled(AES_Channel* InstancePtr);

#if !AES_REG_KEY_WRITEONLY
void AES_GetKey(AES *InstancePtr, uint8_t outKey[AES_KEYSIZE]);
void AES_GetIV(AES_Channel* InstancePtr, uint8_t outIV[AES_BLOCKSIZE]);
void AES_GetSusp(AES_Channel* InstancePtr, uint8_t outSusp[AES_BLOCKSIZE]);
void AES_GetH(AES_Channel* InstancePtr, uint8_t outH[AES_BLOCKSIZE]);
#endif


// Perform Key Expansion in advance. Can be advantageous if performing a decryption later.
void AES_PerformKeyExpansion(AES_Channel* InstancePtr);

// Process an entire data chunk at once instead of processing Blocks one by one
void AES_startComputationMode(AES_Channel* InstancePtr, ChainingMode chmode, int encrypt, const void* data, void* outData, uint32_t size,
     const uint8_t IV[AES_BLOCKSIZE]);

void AES_startComputationECB(AES_Channel* InstancePtr, int encrypt, const void* data, void* outData, uint32_t size,
     AES_CallbackFn callbackFn, void* callbackRef);

void AES_startComputationCBC(AES_Channel* InstancePtr, int encrypt, const void* data, void* outData, uint32_t size, 
    const uint8_t IV[AES_BLOCKSIZE], AES_CallbackFn callbackFn, void* callbackRef);

// encrypt is indifferent, as decryption and encryption is the same process
void AES_startComputationCTR(AES_Channel* InstancePtr, const void* data, void* outData, uint32_t size, 
    const uint8_t IV[AES_BLOCKSIZE-4], AES_CallbackFn callbackFn, void* callbackRef);

void AES_startComputationGCM(AES_Channel* InstancePtr, int encrypt, const void* header, uint32_t headerLen,
     const void* payload, void* outProcessedPayload, uint32_t payloadLen, const uint8_t IV[AES_BLOCKSIZE-4], AES_CallbackFn callbackFn, void* callbackRef);

void AES_calculateTagGCM(AES_Channel* InstancePtr, uint32_t headerLen, uint32_t payloadLen, uint8_t outTag[AES_BLOCKSIZE]);

// Functions block until computation has completed
void AES_processDataECB(AES_Channel* InstancePtr, int encrypt, const void* data, void* outData, uint32_t size);
void AES_processDataCBC(AES_Channel* InstancePtr, int encrypt, const void* data, void* outData, uint32_t size, const uint8_t IV[AES_BLOCKSIZE]);
// encrypt is indifferent, as decryption and encryption is the same process
void AES_processDataCTR(AES_Channel* InstancePtr, const void* data, void* outData, uint32_t size, const uint8_t IV[AES_BLOCKSIZE-4]);
void AES_processDataGCM(AES_Channel* InstancePtr, int encrypt, const void* header, uint32_t headerLen,
     void* payload, void* outProcessedPayload, uint32_t payloadLen, const uint8_t IV[AES_BLOCKSIZE-4], uint8_t outTag[AES_BLOCKSIZE]);

// Compares two tags generated by GCM. Returns 1 if identical, 0 otherwise. 
// TODO as macro instead?
int __attribute__((weak)) AES_isTagEqual(const uint8_t tag1[AES_BLOCKSIZE], const uint8_t tag2[AES_BLOCKSIZE]) {
    return memcmp(tag1, tag2, AES_BLOCKSIZE) == 0;
}


// returns 1 if most recent computation has completed, otherwise 0
int AES_isComputationCompleted(AES_Channel* InstancePtr);
// blocks until computation is completed
void AES_waitUntilCompleted(AES_Channel* InstancePtr);
uint32_t AES_GetError(AES_Channel* InstancePtr);

void AES_clearCompletedStatus(AES_Channel* InstancePtr);

void AES_IntrHandler(void *HandlerRef);





/************************** Function Prototypes ****************************/
/**
 *
 * Run a self-test on the driver/device. Note this may be a destructive test if
 * resets of the device are performed.
 *
 * If the hardware system is not built correctly, this function may never
 * return to the caller.
 *
 * @return
 *
 *    - 0   if all self-test code passed
 *    - 1   if any self-test code failed
 *
 * @note    Caching must be turned off for this function to work.
 * @note    Self test may fail if data memory and device are not on the same bus.
 *
 */
int AES_SelfTest(AES* InstancePtr);


#ifdef __cplusplus
}
#endif
#endif // AES_UNIT_H
