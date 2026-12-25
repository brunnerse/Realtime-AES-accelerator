/**
 * @file AES.h
 * Public API of the AES accelerator driver.
 */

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

/**
 * Callback invoked from AES_IntrHandler() when a channel with enabled interrupt completes a computation.
 * Runs in interrupt context.
 *
 * @param CallbackRef  Reference given to AES_EnableInterrupt()
 */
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

/** @name Initialization
 * Initialize the driver either via a config lookup (AES_LookupConfig() + AES_CfgInitialize())
 * or directly with a base address (AES_Initialize()).
 * @{
 */

/**
 * Looks up the configuration of a device.
 *
 * @param DeviceId  Unique ID of the device
 *
 * @return Pointer to the configuration entry, or NULL if no device with this ID exists
 */
AES_Config *AES_LookupConfig(uint16_t DeviceId);

/**
 * Initializes a driver instance from a configuration entry.
 *
 * @param InstancePtr  Driver instance to initialize
 * @param ConfigPtr    Configuration, usually from AES_LookupConfig()
 *
 * @return XST_SUCCESS on success, XST_FAILURE if ConfigPtr is NULL
 */
int AES_CfgInitialize(AES *InstancePtr, const AES_Config *ConfigPtr);

/**
 * Initializes a driver instance and all of its channels, which are marked as free afterwards.
 * Does not access the hardware.
 *
 * @param InstancePtr  Driver instance to initialize
 * @param BaseAddress  Base address of the AES unit
 *
 * @return XST_SUCCESS on success, XST_FAILURE if InstancePtr is NULL
 */
int AES_Initialize(AES *InstancePtr, uintptr_t BaseAddress);

/** @} */


/** @name Channel management
 * Each computation runs on a channel. A channel must be acquired before it is used
 * and released once it is no longer needed.
 * @{
 */

/**
 * Reserves a free channel and sets its priority.
 *
 * @param InstancePtr  Driver instance
 * @param priority     Arbitration priority, 0 to AES_MAX_PRIORITY; higher values are served first
 *                     when several channels are active
 *
 * @return Pointer to the acquired channel, or NULL if all channels are occupied
 *
 * @note Not thread-safe: protect calls with a critical section when several tasks acquire channels.
 */
AES_Channel* AES_AcquireChannel(AES* InstancePtr, uint32_t priority);

/**
 * Marks a channel as free, so AES_AcquireChannel() can hand it out again.
 * Does not stop a running computation.
 *
 * @param InstancePtr  Driver instance
 * @param ChannelPtr   Channel returned by AES_AcquireChannel()
 *
 * @return XST_SUCCESS on success, XST_FAILURE if the channel does not belong to InstancePtr
 */
int32_t AES_ReleaseChannel(AES* InstancePtr, AES_Channel* ChannelPtr);

/** @} */


/** @name Configuration
 * @{
 */

/**
 * Configures the chaining mode, key and IV of a channel.
 *
 * The key is written to the hardware immediately. The IV is stored in the channel instance and
 * written to the hardware at the start of every computation, so each computation starts a new chain.
 *
 * @param InstancePtr  Channel to configure
 * @param chainMode    Chaining mode (ECB, CBC, CTR or GCM)
 * @param key          Key of AES_KEYSIZE bytes, or NULL to keep the current key
 * @param IV           Initialization vector, or NULL if not used (for mode ECB). Must be AES_BLOCKSIZE bytes
 *                     for CBC and the AES_BLOCKSIZE-4 byte nonce for CTR and GCM; ignored by ECB
 */
void AES_Setup(AES_Channel* InstancePtr, ChainingMode chainMode, const void* key, const void* IV);

/**
 * Sets the arbitration priority of a channel.
 *
 * @param InstancePtr  Channel
 * @param priority     0 to AES_MAX_PRIORITY; higher values are served first
 */
void AES_SetPriority(AES_Channel* InstancePtr, uint32_t priority);

/**
 * @param InstancePtr  Channel
 * @return Arbitration priority of the channel
 */
uint32_t AES_GetPriority(AES_Channel* InstancePtr);

/**
 * @param InstancePtr  Channel
 * @return Chaining mode currently configured for the channel
 */
ChainingMode AES_GetChainingMode(AES_Channel* InstancePtr);

#if !AES_REG_KEY_WRITEONLY
/**
 * Reads back the key register. Only available if AES_REG_KEY_WRITEONLY is 0.
 *
 * @param InstancePtr  Driver instance
 * @param outKey       Receives AES_KEYSIZE bytes
 */
void AES_GetKey(AES *InstancePtr, uint8_t outKey[AES_KEYSIZE]);

#endif

/** @} */


/** @name Interrupts
 * @{
 */

/**
 * Enables the completion interrupt of a channel and registers its callback.
 *
 * AES_IntrHandler() must be connected to the interrupt controller for the callback to be called.
 *
 * @param InstancePtr  Channel
 * @param callbackFn   Called in interrupt context when a computation of this channel completes; may be NULL
 * @param callbackRef  Passed to callbackFn
 */
void AES_EnableInterrupt(AES_Channel* InstancePtr, AES_CallbackFn callbackFn, void* callbackRef);

/**
 * Disables the completion interrupt of a channel.
 *
 * @param InstancePtr  Channel
 */
void AES_DisableInterrupt(AES_Channel* InstancePtr);

/**
 * @param InstancePtr  Channel
 * @return 1 if the completion interrupt of the channel is enabled, otherwise 0
 */
int AES_GetInterruptEnabled(AES_Channel* InstancePtr);

/**
 * Interrupt handler of the driver. Clears the pending interrupts and calls the callback of
 * each channel whose computation has completed.
 *
 * Connect it to the interrupt controller with the driver instance as reference.
 *
 * @param HandlerRef  Pointer to the AES driver instance
 */
void AES_IntrHandler(void *HandlerRef);

/** @} */


/** @name Encryption and decryption (ECB, CBC, CTR)
 * The blocking functions return when the computation has completed; the AES_Start* functions
 * return immediately. Completion of a non-blocking computation is signalled by the interrupt
 * callback or can be polled with AES_IsBusy().
 *
 * Each call starts a new chain with the IV set by AES_Setup().
 *
 * The accelerator accesses memory directly: with data cache enabled, flush the source and
 * invalidate the destination range around each computation.
 * @{
 */

/**
 * Sets the source, destination and size of the data for the next computations of a channel,
 * which are then started with AES_EncryptData(), AES_DecryptData() or their non-blocking variants.
 * The parameters stay valid until they are set again.
 *
 * @param InstancePtr  Channel
 * @param source       Input data, aligned to AES_BLOCKSIZE
 * @param dest         Output buffer of size bytes, aligned to AES_BLOCKSIZE; may equal source
 * @param size         Number of bytes, a non-zero multiple of AES_BLOCKSIZE
 */
void AES_SetData(AES_Channel* InstancePtr, const void* source, const void* dest, uint32_t size);

/**
 * Encrypts a data block and waits until the computation has completed.
 *
 * @param InstancePtr  Channel configured with AES_Setup()
 * @param source       Plaintext, aligned to AES_BLOCKSIZE
 * @param dest         Receives the ciphertext, aligned to AES_BLOCKSIZE; may equal source
 * @param size         Number of bytes, a non-zero multiple of AES_BLOCKSIZE
 */
void AES_Encrypt(AES_Channel* InstancePtr, const void* source, const void* dest, uint32_t size);

/**
 * Decrypts a data block and waits until the computation has completed.
 *
 * @param InstancePtr  Channel configured with AES_Setup()
 * @param source       Ciphertext, aligned to AES_BLOCKSIZE
 * @param dest         Receives the plaintext, aligned to AES_BLOCKSIZE; may equal source
 * @param size         Number of bytes, a non-zero multiple of AES_BLOCKSIZE
 */
void AES_Decrypt(AES_Channel* InstancePtr, const void* source, const void* dest, uint32_t size);

/**
 * Starts encrypting a data block and returns immediately.
 *
 * @param InstancePtr  Channel configured with AES_Setup()
 * @param source       Plaintext, aligned to AES_BLOCKSIZE
 * @param dest         Receives the ciphertext, aligned to AES_BLOCKSIZE; may equal source
 * @param size         Number of bytes, a non-zero multiple of AES_BLOCKSIZE
 */
void AES_StartEncrypt(AES_Channel* InstancePtr, const void* source, const void* dest, uint32_t size);

/**
 * Starts decrypting a data block and returns immediately.
 *
 * @param InstancePtr  Channel configured with AES_Setup()
 * @param source       Ciphertext, aligned to AES_BLOCKSIZE
 * @param dest         Receives the plaintext, aligned to AES_BLOCKSIZE; may equal source
 * @param size         Number of bytes, a non-zero multiple of AES_BLOCKSIZE
 */
void AES_StartDecrypt(AES_Channel* InstancePtr, const void* source, const void* dest, uint32_t size);

/**
 * Encrypts the data set by AES_SetData() and waits until the computation has completed.
 *
 * @param InstancePtr  Channel configured with AES_Setup() and AES_SetData()
 */
void AES_EncryptData(AES_Channel* InstancePtr);

/**
 * Decrypts the data set by AES_SetData() and waits until the computation has completed.
 *
 * @param InstancePtr  Channel configured with AES_Setup() and AES_SetData()
 */
void AES_DecryptData(AES_Channel* InstancePtr);

/**
 * Starts encrypting the data set by AES_SetData() and returns immediately.
 *
 * @param InstancePtr  Channel configured with AES_Setup() and AES_SetData()
 */
void AES_StartEncryptData(AES_Channel* InstancePtr);

/**
 * Starts decrypting the data set by AES_SetData() and returns immediately.
 *
 * @param InstancePtr  Channel configured with AES_Setup() and AES_SetData()
 */
void AES_StartDecryptData(AES_Channel* InstancePtr);

/** @} */


/** @name GCM
 * GCM runs in four phases (init, header, payload, final), so it only has blocking functions.
 * The interrupt callback, if enabled, is only called for the final phase.
 * @{
 */

/**
 * Encrypts and authenticates data in GCM mode and waits until the tag has been computed.
 *
 * @param InstancePtr    Channel configured with AES_Setup() in GCM mode, including the nonce as IV
 * @param header         Additional authenticated data, aligned to AES_BLOCKSIZE; not encrypted
 * @param headerLen      Header length in bytes; 0 for no header
 * @param payloadSource  Plaintext, aligned to AES_BLOCKSIZE
 * @param payloadDest    Receives the ciphertext, aligned to AES_BLOCKSIZE
 * @param payloadLen     Payload length in bytes; 0 for no payload
 * @param outTag         Receives the AES_BLOCKSIZE byte authentication tag
 */
void AES_EncryptGCM(AES_Channel* InstancePtr, const void* header, uint32_t headerLen,
    const void* payloadSource, void* payloadDest, uint32_t payloadLen, uint8_t outTag[AES_BLOCKSIZE]);

/**
 * Decrypts data in GCM mode and verifies its authentication tag.
 *
 * @param InstancePtr    Channel configured with AES_Setup() in GCM mode, including the nonce as IV
 * @param header         Additional authenticated data, aligned to AES_BLOCKSIZE
 * @param headerLen      Header length in bytes; 0 for no header
 * @param payloadSource  Ciphertext, aligned to AES_BLOCKSIZE
 * @param payloadDest    Receives the plaintext, aligned to AES_BLOCKSIZE
 * @param payloadLen     Payload length in bytes; 0 for no payload
 * @param tag            Expected AES_BLOCKSIZE byte authentication tag
 *
 * @return 1 if the computed tag matches tag, otherwise 0.
 */
int AES_DecryptGCM(AES_Channel* InstancePtr, const void* header, uint32_t headerLen,
    const void* payloadSource, void* payloadDest, uint32_t payloadLen, const uint8_t tag[AES_BLOCKSIZE]);

/** @} */


/** @name Status
 * @{
 */

/**
 * @param InstancePtr  Channel
 * @return 1 while the channel has a pending or running computation, otherwise 0
 */
int AES_IsBusy(AES_Channel* InstancePtr);

/**
 * Reads the bus error flags of a channel.
 *
 * @param InstancePtr  Channel
 * @return AES_ERROR_NONE, or a combination of AES_ERROR_READ (error reading the source)
 *         and AES_ERROR_WRITE (error writing the destination)
 */
uint32_t AES_GetError(AES_Channel* InstancePtr);

/** @} */


/**
 * Runs a self-test of the device: writes and reads back the registers of all channels,
 * then checks that the completion flag is set after an encryption.
 *
 * Clears the registers of all channels, so call it before configuring any channel.
 * If the hardware is not built correctly, this function may never return.
 *
 * @param InstancePtr  Initialized driver instance
 *
 * @return
 *    - 0   if all self-test code passed
 *    - 1   if any self-test code failed
 * 
 * @note Data cache must be disabled for the memory test to work.
 * @note May fail if data memory and device are not on the same bus.
 */
int AES_SelfTest(AES* InstancePtr);


#ifdef __cplusplus
}
#endif
#endif // AES_UNIT_H
