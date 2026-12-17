#include "xscugic.h"
#include "xil_cache.h"
#include "xil_assert.h"

#include <stdio.h>
#include <string.h>

#include "AES_Unit_hw.h"
#include "AES_Unit.h"

#include "test_data.h"


#define SETUP_INTERRUPT_SYSTEM

#define TEST_ECB
#define TEST_SIZE
#define TEST_MODI
#define TEST_GCM

#define MIN(x, y) (((x) < (y)) ? (x) : (y))

volatile u32 interruptEvent = 0;



void onInterrupt(void* number)
{
    printf("=> Interrupt called for channel %u!\n\r", (UINTPTR)number);
    interruptEvent += 1;
}

void waitForInterrupt()
{
    while (interruptEvent == 0)
        ;
    // Reset interruptCount
    interruptEvent = 0;
    printf("=>      Returning after interrupt...");
}





int passedAllTests = 1;
const char* isMemEqualStr(const uint8_t* block1, const uint8_t* block2, const u32 size)
{
    if (memcmp(block1, block2, size) == 0) {
        return "Yes";
    } else {
        passedAllTests = 0;
        return "No";
    }
}


/* Source and Destination buffer
 */
#define BUFFER_BYTESIZE (AES_BLOCKSIZE * 3) 

static uint8_t buffer[BUFFER_BYTESIZE] __attribute__ ((aligned (64)));


/*
uint8_t block1[AES_BLOCKSIZE] __attribute__ ((aligned (64))) = {0x00, 0x10, 0x20, 0x30, 0x01, 0x11, 0x21, 0x31, 0x02, 0x12, 0x22, 0x32, 0x03, 0x13, 0x23, 0x33};
uint8_t block2[AES_BLOCKSIZE] = {0x00, 0x01, 0x02, 0x03, 0x04, 0x05, 0x06, 0x07, 0x08, 0x09, 0x0a, 0x0b, 0x0c, 0x0d, 0x0e, 0x0f};
uint8_t block3[AES_BLOCKSIZE] = {0xaf, 0xfe, 0xde, 0xad, 0xbe, 0xef, 0xda, 0xdc, 0xab, 0xbe, 0xad, 0xbe, 0xec, 0x0c, 0xab, 0xad};

uint8_t IV[AES_BLOCKSIZE] = {0xf0, 0xe0, 0xd0, 0xc0, 0xb0, 0xa0, 0x90, 0x80, 0x70, 0x60, 0x50, 0x40, 0x30, 0x20, 0x10, 0x00};
*/



int main()
{

    // Disable data cache so TODO
    Xil_DCacheDisable();

    printf("Running AES_Unit test file %s\n\r", __FILE__);

    s32 status;
    AES aes;

#ifdef SETUP_INTERRUPT_SYSTEM
    // Initialize exceptions and the Interrupt Controller on the ARM processor
    printf("Enabling exceptions..\n\r");
    XScuGic IntCtrl;

    Xil_ExceptionInit();
    Xil_ExceptionRegisterHandler(XIL_EXCEPTION_ID_IRQ_INT,
                (Xil_ExceptionHandler)XScuGic_InterruptHandler,
                &IntCtrl);
    Xil_ExceptionEnable();


    XScuGic_Config* IntcConfig = XScuGic_LookupConfig(XPAR_SCUGIC_SINGLE_DEVICE_ID);
    if (NULL == IntcConfig) {
        return XST_FAILURE;
    }

    status = XScuGic_CfgInitialize(&IntCtrl, IntcConfig,
                    IntcConfig->CpuBaseAddress);
    if (status != XST_SUCCESS) {
        return XST_FAILURE;
    }

    u32 IntrId =  XPS_FPGA0_INT_ID;
    XScuGic_SetPriorityTriggerType(&IntCtrl, IntrId, 0xA0, 0x1);
    status = XScuGic_Connect(&IntCtrl, IntrId, (Xil_InterruptHandler)AES_IntrHandler,
                    &aes);
    if (status != XST_SUCCESS) {
        return status;
    }
    XScuGic_Enable(&IntCtrl, IntrId);

#endif


    // Set up the AES unit

    AES_Config *aesConfigPtr = AES_LookupConfig(0);
    status = AES_CfgInitialize(&aes, aesConfigPtr);
    Xil_AssertNonvoid(status == XST_SUCCESS);
    status = AES_Mem_SelfTest((void*)(aes.BaseAddress));
    Xil_AssertNonvoid(status == XST_SUCCESS);

#ifdef SETUP_INTERRUPT_SYSTEM
    printf("\n====== Testing Interrupt enable/disable =====\r\n");
    printf("Starting Encryption with Interrupt enabled...\r\n");
    AES_SetInterruptEnabled(&aes, 0, 1);
    AES_startComputationECB(&aes, 0, 1, plaintext1, buffer, AES_BLOCKSIZE, onInterrupt, (void*)0);
    AES_waitUntilCompleted(&aes, 0);
    printf("Starting KeyExpansion with Interrupt disabled...\r\n");
    AES_SetInterruptEnabled(&aes, 0, 0);
    AES_PerformKeyExpansion(&aes, 0);
    AES_waitUntilCompleted(&aes, 0);
    printf("Starting KeyExpansion with Interrupt enabled...\r\n");
    AES_SetInterruptEnabled(&aes, 0, 1);
    aes.CallbackFn[0] = onInterrupt;
    aes.CallbackRef[0] = (void*)1337;
    AES_PerformKeyExpansion(&aes, 0);
    AES_waitUntilCompleted(&aes, 0);
#endif


#ifdef TEST_ECB
    // Test simple ECB encryption for each channel
    printf("\n====== Testing simple ECB encryption for each channel =====\r\n");
    printf("Plaintext:\r\n");
    printHex(plaintext1, AES_BLOCKSIZE);

    for (unsigned channel = 0; channel < AES_NUM_CHANNELS; channel++)
    {
        printf("Channel %u:\r\n", channel);

        uint8_t keyC[AES_KEYSIZE];
        memcpy(keyC, key1, AES_KEYSIZE);
        keyC[0] = channel;

        AES_SetKey(&aes, channel, keyC);

        AES_SetInterruptEnabled(&aes, channel, 1);

        AES_startComputationECB(&aes, channel, 1, plaintext1, buffer, AES_BLOCKSIZE, onInterrupt, (void*)(UINTPTR)channel);
        AES_waitUntilCompleted(&aes, channel);
        //Xil_DCacheInvalidateRange((UINTPTR)buffer, sizeof(buffer));
        printHex_block(buffer);
        // Use a different key for testing the KeyExpand functionality during decryption
        printf("\tEncrypt with different key:\r\n\t");

        AES_SetKey(&aes, channel, key1);

        uint8_t altBuffer[AES_BLOCKSIZE];
        memcpy(altBuffer, plaintext1, AES_BLOCKSIZE);

        AES_processDataECB(&aes, channel, 1, altBuffer, altBuffer, AES_BLOCKSIZE);
        printHex_block(altBuffer);

        printf("\tDecrypt with same key:\r\n");
        AES_SetKey(&aes, channel, keyC);
        AES_startComputationECB(&aes, channel, 0, buffer, buffer, AES_BLOCKSIZE, onInterrupt, (void*)(UINTPTR)channel);
        AES_waitUntilCompleted(&aes, channel);
        //Xil_DCacheFlushRange((UINTPTR)buffer, 16);
        printHex_block(buffer);

        printf("[TEST] Channel %u successful:  %s\n\r", channel, isMemEqualStr(plaintext1, buffer, AES_BLOCKSIZE));
    }
#endif
#ifdef TEST_SIZE
    // Test with different sizes
    unsigned channel = AES_NUM_CHANNELS - 1; // use last channel
    ChainingMode chmode = CHAINING_MODE_CBC;
    printf("\n====== Testing different data sizes =====\r\n");

    for (u32 size = AES_BLOCKSIZE * 8; size < (32 << 20); size <<= 1)
    {
        // TODO better solution for stuff like this
        //u32 size = AES_BLOCKSIZE * 100; //(u32)(1 << 10) * 1; // 1 MiB
        uint8_t* plaintext_custom = (uint8_t*)0x1000000;
        uint8_t* ciphertext_custom = plaintext_custom + size;

        // init plaintext
        for (uint8_t* addr = plaintext_custom; addr < plaintext_custom + size; addr += AES_BLOCKSIZE)
        {
            memcpy(addr, plaintext, AES_BLOCKSIZE);
            // Change plaintext slightly
            *(u32*)plaintext += 1;
        }
        printf("Starting encryption...\r\n");
        AES_startComputationMode(&aes, channel, chmode, 1, plaintext_custom, ciphertext_custom, size, iv1, onInterrupt, (void*)(UINTPTR)channel);
        AES_waitUntilCompleted(&aes, channel);

        printHex(plaintext_custom, AES_BLOCKSIZE*2);
        printHex(ciphertext_custom, AES_BLOCKSIZE*2);

        // Decrypt ciphertext inplace
        printf("Starting decryption...\r\n");
        AES_startComputationMode(&aes, channel, chmode, 0, ciphertext_custom, ciphertext_custom, size, iv1, onInterrupt, (void*)(UINTPTR)channel);
        AES_waitUntilCompleted(&aes, channel);

        printHex(ciphertext_custom, AES_BLOCKSIZE*2);

        printf("[TEST] Size %lu (addresses 0x%p -> 0x%p) successful:  %s\n\r", size, plaintext_custom, ciphertext_custom,
                isMemEqualStr(plaintext_custom, ciphertext_custom, size));
    }
#endif

#ifdef TEST_MODI

{ // Encapsulate in block for variable scope
    printf("\n====== Configuring channels for different modi tests  =====\r\n");

    // Generate test data for each channel

    uint8_t* plaintextAddr[AES_NUM_CHANNELS];
    uint8_t* ciphertextAddr[AES_NUM_CHANNELS];
    u32 size[AES_NUM_CHANNELS];
    ChainingMode chMode[AES_NUM_CHANNELS];

    uint8_t testData[AES_BLOCKSIZE*3];
    memcpy(testData, plaintext, sizeof(testData));

    uint8_t* baseAddr = (uint8_t*)0x1000000;
    uint8_t * baseAddrCiphertext = baseAddr;

    // set sizes and calculate ciphertext base address
    for (unsigned channel = 0; channel < AES_NUM_CHANNELS; channel++)
    {
        size[channel] = 100 * AES_BLOCKSIZE * (AES_NUM_CHANNELS - channel+1);
        baseAddrCiphertext += size[channel];
    }

    // Configure channels
    for (unsigned channel = 0; channel < AES_NUM_CHANNELS; channel++)
    {
        // Set data addresses for channel
        if (channel == 0) {
            plaintextAddr[channel] = baseAddr;
            ciphertextAddr[channel] = baseAddrCiphertext;
        } else {
            plaintextAddr[channel] = plaintextAddr[channel-1] + size[channel-1];
            ciphertextAddr[channel] = ciphertextAddr[channel-1] + size[channel-1];
        }

        // initialize data for channel
        testData[0] = channel;
        // Small overflow here possible if size[channel] isn't divisible by AES_BLOCKSIZE*3, but that is not a real issue
        for (u32 i = 0; i < size[channel]; i += AES_BLOCKSIZE * 3)
        {
            memcpy(plaintextAddr[channel] + i, testData, AES_BLOCKSIZE*3);
        }
        // Init ciphertext with 0
        memset(ciphertextAddr[channel], 0, size[channel]);


        // Configure channel
        // Initialize priorities in decreasing order
        AES_SetPriority(&aes, channel, AES_MAX_PRIORITY - channel );

        // Create key and IV for channel
        uint8_t keyC[AES_KEYSIZE], ivC[AES_BLOCKSIZE];
        memcpy(keyC, key1,AES_KEYSIZE);
        keyC[0] = channel;

        memcpy(ivC, iv1, AES_BLOCKSIZE);
        ivC[0] = channel;


        AES_SetKey(&aes, channel, keyC);
        AES_SetMode(&aes, channel, MODE_ENCRYPTION);

        chMode[channel] = (channel % 3 == 0 ? CHAINING_MODE_ECB : channel % 3 == 1 ? CHAINING_MODE_CBC : CHAINING_MODE_CTR);
        AES_SetChainingMode(&aes, channel,  chMode[channel]);

        // for CTR Mode, set the last word of the IV to zero (as it is the index of the block)
        // Set IV
        if (chMode[channel] == CHAINING_MODE_CTR)
            AES_SetIV_Ctr(&aes, channel, ivC, 0);
        else
            AES_SetIV(&aes, channel, ivC);

        AES_SetDataParameters(&aes, channel, plaintextAddr[channel], ciphertextAddr[channel], size[channel]);

        // setup interrupt
        AES_SetInterruptEnabled(&aes, channel, 1);
        AES_SetInterruptCallback(&aes, channel, onInterrupt, (void*)(UINTPTR)channel);

        printf("\t Channel %u:\tpriority %2ld,\t%6ld = 0x%04lx bytes\n\r", channel, AES_GetPriority(&aes, channel), size[channel], size[channel]);
    }

    // Test the different modi while starting multiple channels immediately after each other
    printf("======================= Testing the different modi ====================\n\r");

    // Start all channels
    for (int channel = 0; channel < AES_NUM_CHANNELS; channel++)
        AES_startComputation(&aes, channel);


    for (int channel = 0; channel < AES_NUM_CHANNELS; channel++)
    {
        AES_waitUntilCompleted(&aes, channel);
        printf("Channel %d finished encryption:\n\r", channel);
        printHex(ciphertextAddr[channel], MIN(size[channel], AES_BLOCKSIZE*3));

        // Setup in-place decryption
        AES_SetDataParameters(&aes, channel, ciphertextAddr[channel], ciphertextAddr[channel], size[channel]);
        AES_SetMode(&aes, channel, MODE_DECRYPTION);

        // Set the IV 
        uint8_t IV[AES_BLOCKSIZE];
        memcpy(IV, iv1, AES_BLOCKSIZE);

        // Change data slightly for each channel
        IV[0] = channel;
        if (chMode[channel] == CHAINING_MODE_CTR)
            AES_SetIV_Ctr(&aes, channel, IV, 0);
        else if (chMode[channel] == CHAINING_MODE_CBC)
            AES_SetIV(&aes, channel, IV);

        // setup interrupt
        AES_SetInterruptEnabled(&aes, channel, 1);
        AES_SetInterruptCallback(&aes, channel, onInterrupt, (void*)(UINTPTR)channel);
    }

    for (int channel = 0; channel < AES_NUM_CHANNELS; channel++)
    {
        AES_startComputation(&aes, channel);
    }
    for (int channel = 0; channel < AES_NUM_CHANNELS; channel++)
    {
        AES_waitUntilCompleted(&aes, channel);
        printf("Channel %d finished decryption.\n\r", channel);
    }

    for (int channel = 0; channel < AES_NUM_CHANNELS; channel++)
    {
        printf("[TEST] Channel %d successful:  %s\n\r", channel,
            isMemEqualStr(plaintextAddr[channel], ciphertextAddr[channel], size[channel]));
    }

    printf("\r\nCompleted Modi tests.\r\n");
}
#endif


#ifdef TEST_GCM
    printf("\n================== GCM =====================\n\r");

    const u32 headerLen = AES_BLOCKSIZE*2;
    const u32 payloadLen = AES_BLOCKSIZE*3;


    uint8_t testData[AES_BLOCKSIZE*3], testHeader[AES_BLOCKSIZE*2];
    // setup header =  plaintext1 | plaintext3
    memcpy(testHeader, plaintext1, AES_BLOCKSIZE);
    memcpy(testHeader+AES_BLOCKSIZE, plaintext3, AES_BLOCKSIZE);
    // setup data  = plaintext1 | plaintext1 | plaintext2
    memcpy(testData, plaintext1, AES_BLOCKSIZE);
    memcpy(testData+AES_BLOCKSIZE, plaintext1, AES_BLOCKSIZE);
    memcpy(testData+2*AES_BLOCKSIZE, plaintext2, AES_BLOCKSIZE);

    // TODO have these point to valid arrays instead
    uint8_t *baseAddr = (uint8_t*)0x1100000;
    uint8_t * baseAddrCiphertext = (uint8_t*)0x1500000;
     
    for (unsigned channel = 0; channel < 2; channel++)
    {
        printf("\r\nCHANNEL %u\r\n", channel);

        uint8_t IV[AES_BLOCKSIZE], key[AES_KEYSIZE];
        memcpy(IV, iv1, AES_BLOCKSIZE);
        memcpy(key, key1, AES_KEYSIZE);

        // Change data slightly for each channel
        IV[0] = channel;
        testHeader[0] = channel;
        testData[0] = channel;
        key[0] = channel;

        AES_SetKey(&aes, channel, key);

        printf("IV:\r\n");
        printHex_block(IV);
        printf("Key:\r\n");
        printHex(key, AES_KEYSIZE);
        printf("Header:\r\n");
        printHex(testHeader, AES_BLOCKSIZE*2);
        printf("Payload:\r\n");
        printHex(testData, AES_BLOCKSIZE*3);

        // Setup data
        AES_SetKey(&aes, channel, key);
        uint8_t* headerAddr = baseAddr + AES_BLOCKSIZE * 6 * channel;
        uint8_t* plaintextAddr = baseAddr + AES_BLOCKSIZE * 6 * channel + AES_BLOCKSIZE*2;
        uint8_t* ciphertextAddr = baseAddrCiphertext + AES_BLOCKSIZE * 6 * channel;
        uint8_t* tagAddr = baseAddrCiphertext + AES_BLOCKSIZE * 6 * channel + AES_BLOCKSIZE*5;

        memcpy(headerAddr, testHeader, AES_BLOCKSIZE*2);
        memcpy(plaintextAddr, testData, AES_BLOCKSIZE*3);


        AES_startComputationGCM(&aes, channel, 1, headerAddr, headerLen, NULL, NULL, 0, IV, NULL, NULL);
        AES_waitUntilCompleted(&aes, channel);

#if !AES_REG_KEY_WRITEONLY
        uint8_t Susp[AES_BLOCKSIZE*2];
        AES_GetSusp(&aes, channel, Susp);
        printf("Susp after header phase: \r\n");
        printHex(Susp, AES_BLOCKSIZE*2);
#endif
        AES_startComputationGCM(&aes, channel, 1, headerAddr, headerLen, plaintextAddr, ciphertextAddr, payloadLen, IV, NULL, NULL);
        AES_waitUntilCompleted(&aes, channel);
#if !AES_REG_KEY_WRITEONLY
        AES_GetSusp(&aes, channel, Susp);
        printf("Susp after payload phase: \r\n");
        printHex(Susp, AES_BLOCKSIZE*2);
#endif
        // Make test with in-place decryption afterwards
        AES_processDataGCM(&aes, channel, 1, headerAddr, headerLen, plaintextAddr, ciphertextAddr, payloadLen, IV, tagAddr);
        printf("Ciphertext:\r\n");
        printHex(ciphertextAddr, AES_BLOCKSIZE*3);
        printf("Tag after encryption:\n\r");
        printHex_block(tagAddr);

        // Decryption
        uint8_t decryptTag[AES_BLOCKSIZE];
        AES_processDataGCM(&aes, channel, 0, headerAddr, headerLen, ciphertextAddr, ciphertextAddr, payloadLen, IV, decryptTag);
        printf("Deciphered Ciphertext:\n\r");
        printHex(ciphertextAddr, AES_BLOCKSIZE*3);
        printf("Tag after decryption:\n\r");
        printHex_block(decryptTag);

        if (AES_isTagEqual(tagAddr, decryptTag) == 0) {
            printf("[TEST] Passed: Tags are equal\r\n");
        } else {
            printf("[TEST] Failed: Tags are not equal\r\n");
            passedAllTests = 0;
        }
    }
#endif
    if (passedAllTests) {
        printf("\n\r[PASSED] ");
    } else {
        printf("\n\r[FAILED] ");
    }
    printf("Processed all AES tests.\n\r");


    return 0;
}
