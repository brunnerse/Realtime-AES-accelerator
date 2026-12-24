
#ifndef AES_INNER_H
#define AES_INNER_H

#ifdef __cplusplus
extern "C" {
#endif


/****************** Include Files ********************/
#include <stdint.h>
#include <string.h> // For memcmp

#include "AES.h"


typedef enum {
    AES_MODE_ENCRYPT = 0,
    AES_MODE_KEYEXPAND = 1,
    AES_MODE_DECRYPT = 2,
    AES_MODE_KEYEXPAND_AND_DECRYPT = 3
} Mode;

typedef enum {
	AES_GCM_PHASE_INIT = 0,
	AES_GCM_PHASE_HEADER = 1,
	AES_GCM_PHASE_PAYLOAD = 2,
	AES_GCM_PHASE_FINAL = 3
} GCMPhase;

/************************** Function Prototypes ****************************/



void AES_StartMode(AES_Channel* InstancePtr, Mode mode);
void AES_StartGCM(AES_Channel* InstancePtr, Mode mode, GCMPhase phase);

void AES_SetDataParameters(AES_Channel* InstancePtr, const void* source, const void* dest, uint32_t size);

void AES_SetMode(AES *InstancePtr, Mode mode);
void AES_SetGCMPhase(AES_Channel* InstancePtr, GCMPhase gcmPhase);


void AES_SetKey(AES_Channel* InstancePtr, const uint8_t key[AES_KEYSIZE]);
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
void AES_GetIV(AES_Channel* InstancePtr, uint8_t outIV[AES_BLOCKSIZE]);
void AES_GetSusp(AES_Channel* InstancePtr, uint8_t outSusp[AES_BLOCKSIZE]);
void AES_GetH(AES_Channel* InstancePtr, uint8_t outH[AES_BLOCKSIZE]);
#endif



// returns 1 if most recent computation has completed, otherwise 0
int AES_IsCCFlagSet(AES_Channel* InstancePtr);
void AES_ClearCCFlag(AES_Channel* InstancePtr);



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



#ifdef __cplusplus
}
#endif
#endif // AES_INNER_H
