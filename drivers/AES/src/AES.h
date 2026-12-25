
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
    uint8_t IV[AES_BLOCKSIZE];
    uint8_t IsIVSet;
} AES_Channel;

typedef struct {
	uintptr_t BaseAddress; /**< Base address of device (IPIF) */
    AES_Channel Channels[AES_NUM_CHANNELS];
    unsigned nextFreeChannel;
} AES;


// TODO shorten 
typedef enum {
    AES_CHAINING_MODE_ECB = 0,
    AES_CHAINING_MODE_CBC = 1,
    AES_CHAINING_MODE_CTR = 2,
	AES_CHAINING_MODE_GCM = 3
} ChainingMode;



/*
typedef enum {
	KEYSIZE_SEL_128 = 0,
	KEYSIZE_SEL_196 = 1,
	KEYSIZE_SEL_256 = 2
} KeySize_Sel;
*/




/************************** Function Prototypes ****************************/

/* Initialization: Either via config lookup or directly*/
AES_Config *AES_LookupConfig(uint16_t DeviceId);
int AES_CfgInitialize(AES *InstancePtr, const AES_Config *ConfigPtr);

int AES_Initialize(AES *InstancePtr, uintptr_t BaseAddress);


AES_Channel* AES_AcquireChannel(AES* InstancePtr, uint32_t priority); 
int32_t AES_ReleaseChannel(AES* InstancePtr, AES_Channel* ChannelPtr); 

void AES_Setup(AES_Channel* InstancePtr, ChainingMode chainMode, const void* key, const void* IV);

void AES_EnableInterrupt(AES_Channel* InstancePtr, AES_CallbackFn callbackFn, void* callbackRef);
void AES_DisableInterrupt(AES_Channel* InstancePtr);

void AES_SetData(AES_Channel* InstancePtr, const void* source, const void* dest, uint32_t size);

// TODO must set IV again each time we run it?
void AES_Encrypt(AES_Channel* InstancePtr, const void* source, const void* dest, uint32_t size);
// TODO something like AES_RepeatEncrypt() if data parameters  do not change 
void AES_Decrypt(AES_Channel* InstancePtr, const void* source, const void* dest, uint32_t size);

// Encrypt the data previously set via AES_SetData() 
void AES_EncryptData(AES_Channel* InstancePtr);

void AES_DecryptData(AES_Channel* InstancePtr);

/* As GCM essentially consists of four phases, it is harder to split into singular functions, 
*  hence there is no non-blocking function equivalent
*/
void AES_EncryptGCM(AES_Channel* InstancePtr, const void* header, uint32_t headerLen,
    const void* payloadSource, void* payloadDest, uint32_t payloadLen, uint8_t outTag[AES_BLOCKSIZE]);

/*
 * @return 1 if the tag for the decrypted data matches the given tag
*/
int AES_DecryptGCM(AES_Channel* InstancePtr, const void* header, uint32_t headerLen,
    const void* payloadSource, void* payloadDest, uint32_t payloadLen, const uint8_t tag[AES_BLOCKSIZE]);

/*
* Non-blocking encryption and decryption.
*/
void AES_StartEncrypt(AES_Channel* InstancePtr, const void* source, const void* dest, uint32_t size);
// TODO something like AES_RepeatEncrypt() if data parameters  do not change 
void AES_StartDecrypt(AES_Channel* InstancePtr, const void* source, const void* dest, uint32_t size);

// Encrypt the data previously set via AES_SetData() 
void AES_StartEncryptData(AES_Channel* InstancePtr);

void AES_StartDecryptData(AES_Channel* InstancePtr);



uint32_t AES_IsBusy(AES_Channel* InstancePtr);

// TODO 
uint32_t AES_GetError(AES_Channel* InstancePtr);


//void AES_Setup(AES_Channel* InstancePtr, ChainingMode chainMode);
//, d, KeySize_Sel keysize, GCMPhase gcmPhase);

void AES_SetPriority(AES_Channel* InstancePtr, uint32_t priority);


ChainingMode AES_GetChainingMode(AES_Channel* InstancePtr);
uint32_t AES_GetPriority(AES_Channel* InstancePtr); 
uint32_t AES_GetInterruptEnabled(AES_Channel* InstancePtr);

#if !AES_REG_KEY_WRITEONLY
void AES_GetKey(AES *InstancePtr, uint8_t outKey[AES_KEYSIZE]);
void AES_GetIV(AES_Channel* InstancePtr, uint8_t outIV[AES_BLOCKSIZE]);
#endif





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
