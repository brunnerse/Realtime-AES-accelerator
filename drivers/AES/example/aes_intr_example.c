#include "xgpiops.h"
#include "xscugic.h"
#include "xil_assert.h"

#include "xparameters.h"

#include <stdio.h>
#include <string.h>


#include "AES.h"
#include "test_data.h"

#define DisableDataCache() Xil_DCacheDisable()
#define InvalidateDCacheRange(base_addr, length) \
    Xil_DCacheFlushRange(base_addr, length)



volatile u32 interruptEvent = 0;


void onInterrupt(void *data)
{
	// TODO solve data better
	printf("\nInterrupt called (data %p)\n\r", data);
	interruptEvent += 1;
}

void waitForInterrupt()
{
	// TODO what is up with this counter??
	while (interruptEvent == 0)
		;
	// Reset interruptCount
	interruptEvent = 0;
	printf("\n=>       Returning after interrupt...\n");
}

int main(int argc, char *argv[])
{

    // For simplicity, we disable data cache so TODO
	DisableDataCache();

    s32 status;
    printf("Running AES_Unit test file %s\n\r", __FILE__);

	// Set up the AES unit
	AES aes;
	status = AES_Initialize(&aes, XPAR_AES_UNIT_0_BASEADDR);

    Xil_AssertNonvoid( XST_SUCCESS == AES_SelfTest(&aes) );
    Xil_AssertNonvoid(status == XST_SUCCESS);

	// Initialize exceptions and the Interrupt Controller on the ARM processor
    printf("Enabling exceptions..\n\r");
    XScuGic IntCtrl;

	Xil_ExceptionInit();
	Xil_ExceptionRegisterHandler(XIL_EXCEPTION_ID_IRQ_INT,
				(Xil_ExceptionHandler)XScuGic_InterruptHandler,
				&IntCtrl);
	Xil_ExceptionEnable();

	XScuGic_Config* IntcConfig = XScuGic_LookupConfig(XPAR_SCUGIC_0_DEVICE_ID);
	if (NULL == IntcConfig) {
		return XST_FAILURE;
	}
	status = XScuGic_CfgInitialize(&IntCtrl, IntcConfig, IntcConfig->CpuBaseAddress);
	if (status != XST_SUCCESS) {
		return XST_FAILURE;
	}

	u32 IntrId =  XPS_FPGA0_INT_ID;
	XScuGic_SetPriorityTriggerType(&IntCtrl, IntrId, 0xA0, 0x1);
	status = XScuGic_Connect(&IntCtrl, IntrId, (Xil_InterruptHandler)AES_IntrHandler, &aes);
	if (status != XST_SUCCESS) {
		return status;
	}
	XScuGic_Enable(&IntCtrl, IntrId);

    u32 channel = 0;

    status = AES_SelfTest((void*)(aes.BaseAddress));

    AES_SetInterruptEnabled(&aes, channel, 1);
	AES_SetInterruptCallback(&aes, channel, onInterrupt, (void*)(UINTPTR)channel);



    char plaintext[AES_BLOCKSIZE]; memcpy(plaintext, plaintext1, AES_BLOCKSIZE); 
    char key[AES_KEYSIZE]; memcpy(key, key1, AES_KEYSIZE); 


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

	printf("\n\n");


    AES_SetKey(&aes, channel, key);
#if !AES_REG_KEY_WRITEONLY
    char readKey[BLOCK_SIZE];
    AES_GetKey(&aes, channel, readKey);
#endif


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

		// TODO measure time, longer data block 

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







	printf("Processed all AES tests.\n\r");

    return 0;
}
