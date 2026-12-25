
#include <stdio.h>
#include <string.h>

#include "AES.h"

#include "port.h"
#include "test_data.h"





// TODO performance counter to determine response time

// Configure which tests to run
#define TEST_CHANNELS   1 
#define TEST_SIZE       1
#define TEST_MODI       1
#define TEST_GCM        1

#define TEST_SIZE_MAX_MiB 16 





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
    // TODO invalidate instead of disabling the data cache 
	DisableDCache();

    printf("Running AES_Unit test file %s\n\r", __FILE__);

    s32 status;
    AES aes;

    // Set up the AES unit
    AES_Config *aesConfigPtr = AES_LookupConfig(0);
    status = AES_CfgInitialize(&aes, aesConfigPtr);
    Xil_AssertNonvoid(status == XST_SUCCESS);

    status = AES_SelfTest(&aes);
    Xil_AssertNonvoid(status == XST_SUCCESS);

/*
    AES_SetKey(&aes, channel, key);
#if !AES_REG_KEY_WRITEONLY
    char readKey[BLOCK_SIZE];
    AES_GetKey(&aes, channel, readKey);
#endif
*/

#if TEST_CHANNELS

    // Test simple ECB encryption for each channel
    printf("\n====== Testing simple ECB encryption for each channel =====\r\n");

    printf("Plaintext:\r\n");
    printHex(plaintext1, AES_BLOCKSIZE);

    for (unsigned channelIdx = 0; channelIdx < AES_NUM_CHANNELS; channelIdx++)
    {
        AES_Channel* channel = AES_AcquireChannel(&aes, AES_MAX_PRIORITY); 
        AssertNonvoid(channel != NULL);

        uint8_t key[AES_KEYSIZE];
        memcpy(key, key1, AES_KEYSIZE);
        key[0] = channelIdx;

        printf("-- Channel %2u: Using key ", channelIdx);
        printHex(key, AES_KEYSIZE);

        AES_Setup(channel, AES_CHAINING_MODE_ECB, key, NULL);


        InvalidateDCacheRange(buffer, AES_BLOCKSIZE);
        AES_Encrypt(channel, plaintext1, buffer, AES_BLOCKSIZE); 
        printHex_block(buffer);

        // Use a different key for testing the KeyExpand functionality during decryption
        uint8_t altBuffer[AES_BLOCKSIZE];

        printf("\tEncrypting with different key:\r\n\t");
        AES_Setup(channel, AES_CHAINING_MODE_ECB, key2, NULL);
        AES_Encrypt(channel, plaintext1, altBuffer, AES_BLOCKSIZE); 
        printHex_block(altBuffer);

        printf("\tDecrypting with original key:\r\n");
        AES_Setup(channel, AES_CHAINING_MODE_ECB, key, NULL);

        InvalidateDCacheRange(buffer, AES_BLOCKSIZE);
        AES_Decrypt(channel, buffer, buffer, AES_BLOCKSIZE); 
        printHex_block(buffer);

        printf("[TEST] Channel %u successful:  %s\n\r", channel, isMemEqualStr(plaintext1, buffer, AES_BLOCKSIZE));
    }

    // Reset by initializing again
    AssertNonvoid( 0 == AES_InitializeCfg(&aes, aesConfigPtr) );

#endif
#if TEST_SIZE
    printf("\n====== Testing different data sizes =====\r\n");

    AES_Channel* channel = AES_AcquireChannel(&aes, 0); 
    AssertNonvoid(channel != NULL);

    AES_Setup(channel, AES_CHAINING_MODE_CBC, key1, iv1);

    ChainingMode chmode = AES_CHAINING_MODE_CBC;

    for (u32 size = AES_BLOCKSIZE * 8; size < (TEST_SIZE_MAX_MiB << 20); size <<= 1)
    {
        //static uint8_t* plaintext_customXX[TEST_SIZE_MAX_MiB];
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
        printf("- plaintext:\t"); printHex(plaintext_custom, AES_BLOCKSIZE*2);

        AES_Encrypt(channel, plaintext_custom, ciphertext_custom, size);
        printf("- ciphertext:\t"); printHex(ciphertext_custom, AES_BLOCKSIZE*2);

        // Decrypt ciphertext inplace
        printf("Starting decryption...\r\n");

        AES_Decrypt(channel, ciphertext_custom, ciphertext_custom, size);
        printf("- dec. ctext:\t"); printHex(ciphertext_custom, AES_BLOCKSIZE*2);

        printf("[TEST] Size %lu (addresses 0x%p -> 0x%p) successful:  %s\n\r", size, plaintext_custom, ciphertext_custom,
                isMemEqualStr(plaintext_custom, ciphertext_custom, size));
    }

    AES_ReleaseChannel(&aes, channel);
#endif

#if TEST_MODI

{   // Encapsulate in block for variable scope
    // We start the channels simultaneously with different encryption modi and keys each 
    
    printf("======================= Testing the different modi ====================\n\r");

    printf("\n====== Configuring channels for different modi tests  =====\r\n");

    // Generate test data for each channel

    uint8_t testData[AES_BLOCKSIZE*3];
    memcpy(testData, plaintext1, sizeof(testData));


    // TODO have these point to valid arrays instead
    const uint8_t testSize = AES_BLOCKSIZE * 32;
    uint8_t* plaintextAddr = (uint8_t*)0x1000000;
    uint8_t* ciphertextAddr = plaintextAddr + testSize * AES_NUM_CHANNELS;

    // Init ciphertext with 0
    memset(ciphertextAddr,  0, AES_NUM_CHANNELS * testSize);

	AES_Channel* channels[AES_NUM_CHANNELS];

    // Set sizes and calculate ciphertext base address
    for (unsigned channelIdx = 0; channelIdx < AES_NUM_CHANNELS; channelIdx++)
    {
        // Priorities in increasing order
        channels[channelIdx] = AES_AcquireChannel(&aes, channelIdx);
        AssertVoid(channels[channelIdx] != NULL);

        ChainingMode chMode = (channelIdx % 3 == 0 ? AES_CHAINING_MODE_ECB : 
            channelIdx % 3 == 1 ? AES_CHAINING_MODE_CBC : AES_CHAINING_MODE_CTR);

        // Create key and IV for channel
        uint8_t key[AES_KEYSIZE], iv[AES_BLOCKSIZE];
        memcpy(key, key1,AES_KEYSIZE);
        key[0] = channel;

        memcpy(iv, iv1, AES_BLOCKSIZE);
        iv[0] = channel;

        AES_Setup(channels[channelIdx], chMode, key, iv);

        // Initialize plaintext data
        for (u32 i = 0; i < testSize; i += AES_BLOCKSIZE * 3)
            memcpy(plaintextAddr + channelIdx * testSize + i, testData, AES_BLOCKSIZE*3);

        *((char*)(plaintextAddr + channelIdx * testSize)) = channel;

        AES_SetData(channels[channelIdx], plaintextAddr + channelIdx * testSize, ciphertextAddr + channelIdx * testSize, testSize);
    }


    InvalidateDCacheRange(plaintextAddr, testSize * AES_NUM_CHANNELS);
    InvalidateDCacheRange(ciphertextAddr, testSize * AES_NUM_CHANNELS); 


    // Start all channels
    for (unsigned channelIdx = 0; channelIdx < AES_NUM_CHANNELS; channelIdx++)
        AES_StartEncryptData(channels[channelIdx]);

    for (unsigned channelIdx = 0; channelIdx < AES_NUM_CHANNELS; channelIdx++)
    {
        while (AES_IsBusy(channels[channelIdx])) {}

        printf("Channel %d finished encryption:\n\r", channel);

        // Print (up to) the first three blocks of the ciphertext
        printHex(ciphertextAddr + channelIdx * testSize, AES_BLOCKSIZE*3);

        // Start in-place decryption
        InvalidateDCacheRange(ciphertextAddr + testSize * channelIdx, testSize);
        AES_StartDecrypt(channel, ciphertextAddr + testSize * channelIdx, 
            ciphertextAddr + testSize * channelIdx, testSize);
    }


    for (unsigned channelIdx = 0; channelIdx < AES_NUM_CHANNELS; channelIdx++)
    {
        while (AES_IsBusy(channels[channelIdx])) {}
        printf("Channel %d finished decryption.\n\r", channel);
    }

    for (unsigned channelIdx = 0; channelIdx < AES_NUM_CHANNELS; channelIdx++)
    {
        printf("[TEST] Channel %d successful:  %s\n\r", channelIdx,
            isMemEqualStr(plaintextAddr + testSize * channelIdx, ciphertextAddr + testSize * channelIdx, testSize));
        AES_ReleaseChannel(&aes, channels[channelIdx]);
    }

    printf("\r\nCompleted Modi tests.\r\n");
}
#endif


#if TEST_GCM
    printf("\n================== GCM =====================\n\r");

    const uint32_t headerLen = AES_BLOCKSIZE*2;
    const uint32_t payloadLen = AES_BLOCKSIZE*3;


    uint8_t testData[AES_BLOCKSIZE*3], testHeader[AES_BLOCKSIZE*2];
    // setup header =  plaintext1 | plaintext3
    memcpy(testHeader, plaintext1, AES_BLOCKSIZE);
    memcpy(testHeader+AES_BLOCKSIZE, plaintext3, AES_BLOCKSIZE);
    // setup data  = plaintext1 | plaintext1 | plaintext2
    memcpy(testData, plaintext1, AES_BLOCKSIZE);
    memcpy(testData+AES_BLOCKSIZE, plaintext1, AES_BLOCKSIZE);
    memcpy(testData+2*AES_BLOCKSIZE, plaintext2, AES_BLOCKSIZE);

    // TODO have these point to valid arrays instead
    uint8_t *plaintextAddr = (uint8_t*)0x1100000;
    uint8_t * ciphertextAddr = (uint8_t*)0x1500000;
     
    for (unsigned channelIdx = 0; channelIdx < 2; channelIdx++)
    {
        printf("\r\nCHANNEL %u\r\n", channelIdx);

        uint8_t IV[AES_BLOCKSIZE], key[AES_KEYSIZE];
        memcpy(IV, iv1, AES_BLOCKSIZE);
        memcpy(key, key1, AES_KEYSIZE);

        // Change data slightly for each channel
        IV[0] = channelIdx;
        testHeader[0] = channelIdx;
        testData[0] = channelIdx;
        key[0] = channelIdx;

        AES_SetKey(&aes, channelIdx, key);

        AES_Channel* channel = AES_AcquireChannel(&aes, 0);
        AssertVoid(channel != NULL);

        AES_Setup(channel, AES_CHAINING_MODE_GCM, key, IV);

        printf("Key:\r\n"); printHex(key, AES_KEYSIZE);
        printf("IV:\r\n"); printHex_block(IV);

        printf("Header:\r\n");
        printHex(testHeader, AES_BLOCKSIZE*2);
        printf("Payload:\r\n");
        printHex(testData, AES_BLOCKSIZE*3);

        // Setup data
        uint8_t ciphertext[AES_BLOCKSIZE * 3];
        uint8_t tag[AES_BLOCKSIZE];

        InvalidateDCacheRange(testHeader, headerLen);
        InvalidateDCacheRange(testData, payloadLen);
        InvalidateDCacheRange(ciphertext, payloadLen);
        AES_EncryptGCM(channel, testHeader, headerLen, testData, ciphertext, payloadLen, tag);

        printf("Ciphertext:\r\n"); printHex(ciphertext, AES_BLOCKSIZE*3);
        printf("Tag:\n\r"); printHex_block(tag);

        // In-place decryption afterwards

        InvalidateDCacheRange(testHeader, headerLen);
        InvalidateDCacheRange(ciphertext, payloadLen);
        int doesTagMatch = AES_DecryptGCM(channel, testHeader, headerLen, ciphertext, ciphertext, payloadLen, tag);
        printf("Deciphered Ciphertext:\n\r");
        printHex(ciphertextAddr, AES_BLOCKSIZE*3);
        printf("[TEST] Deciphered tag matches: %s\n\r",
            doesTagMatch ? "Success" : "Failure");

        passedAllTests = passedAllTests && doesTagMatch;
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
