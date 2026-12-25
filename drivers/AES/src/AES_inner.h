/**
 * @file AES_inner.h
 * Internal register-level functions of the AES driver. Not part of the public API.
 */
#ifndef AES_INNER_H
#define AES_INNER_H

#ifdef __cplusplus
extern "C" {
#endif


/****************** Include Files ********************/
#include <stdint.h>
#include <string.h> // For memcmp

#include "AES.h"


/** Operation started on a channel (MODE field of the CR) */
typedef enum {
    AES_MODE_ENCRYPT = 0,
    AES_MODE_KEYEXPAND = 1,
    AES_MODE_DECRYPT = 2,
    AES_MODE_KEYEXPAND_AND_DECRYPT = 3
} Mode;

/** Phase of a GCM computation (GCM_PHASE field of the CR) */
typedef enum {
	AES_GCM_PHASE_INIT = 0,
	AES_GCM_PHASE_HEADER = 1,
	AES_GCM_PHASE_PAYLOAD = 2,
	AES_GCM_PHASE_FINAL = 3
} GCMPhase;

/************************** Function Prototypes ****************************/

/** Starts an AES run in the given mode (except for GCM). Writes the stored IV before (if needed by the chaining mode). */ 
void AES_StartMode(AES_Channel* InstancePtr, Mode mode);
/** Starts one phase of a GCM computation. In payload phase, it writes the IV before. */
void AES_StartGCM(AES_Channel* InstancePtr, Mode mode, GCMPhase phase);

/** Writes the key to the key register. */
void AES_SetKey(AES_Channel* InstancePtr, const uint8_t key[AES_KEYSIZE]);
/** Writes a full 16-byte IV to the IV register. */
void AES_SetIV(AES_Channel* InstancePtr, const uint8_t IV[AES_BLOCKSIZE]);
/** Writes the 12 byte nonce and the 32 bit initial counter to the IV register (for CTR, GCM modi). */
void AES_SetIV_Ctr(AES_Channel* InstancePtr, const uint8_t IV_Nonce[AES_BLOCKSIZE-4], uint32_t IV_Ctr);

/** Writes the Susp register, which holds the intermediate GCM result. */
void AES_SetSusp(AES_Channel* InstancePtr, const uint8_t Susp[AES_BLOCKSIZE]);
/** Writes the hash subkey H used by GCM. */
void AES_SetH(AES_Channel* InstancePtr, const uint8_t H[AES_BLOCKSIZE]);

/** Returns the GCM phase currently set in the CR. */
GCMPhase AES_GetGCMPhase(AES_Channel* InstancePtr);

#if !AES_REG_KEY_WRITEONLY
/** Reads the Susp register, which holds the intermediate GCM result. */
void AES_GetSusp(AES_Channel* InstancePtr, uint8_t outSusp[AES_BLOCKSIZE]);
/** Reads the hash subkey H used by GCM. */
void AES_GetH(AES_Channel* InstancePtr, uint8_t outH[AES_BLOCKSIZE]);
#endif

/** Returns 1 if the most recent computation has completed (CCF set), otherwise 0. */
int AES_IsCCFlagSet(AES_Channel* InstancePtr);
/** Clears the completion flag. Usually not needed, as starting a computation clears it. */
void AES_ClearCCFlag(AES_Channel* InstancePtr);



/** @} */


#ifdef __cplusplus
}
#endif
#endif // AES_INNER_H
