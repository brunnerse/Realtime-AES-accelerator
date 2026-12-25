#include "xgpiops.h"
#include "xscugic.h"

#include "xparameters.h"

#include <stdio.h>
#include <string.h>


#include "AES.h"

#include "port.h"
#include "test_data.h"




static volatile u32 interruptEvent = 0;

void cbIntrPrint(const void *str) {
	interruptEvent = 1;
	printf("\r\n--> [INTR] '%s'\r\n", (const char*)str);
}

void cbIntrChannel(void *data)
{
	AES_Channel* channel = (AES_Channel*)data;
	(void)channel;
	// TODO get channel idx
	printf("\nInterrupt called (data %p)\n\r", data);
	interruptEvent = 1;
}

void waitForInterrupt()
{
	// Reset interruptCount
	interruptEvent = 0;
	// Wait until callback routine sets it to 1
	while (interruptEvent == 0) {}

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
    Xil_AssertNonvoid(status == XST_SUCCESS);

    Xil_AssertNonvoid( AES_SelfTest(&aes) == XST_SUCCESS );

	// Initialize exceptions and the Interrupt Controller on the ARM processor
    printf("Enabling exceptions..\n\r");

	// TODO externalize this entire part in a port file
    XScuGic IntCtrl;

	Xil_ExceptionInit();
	Xil_ExceptionRegisterHandler(XIL_EXCEPTION_ID_IRQ_INT,
				(Xil_ExceptionHandler)XScuGic_InterruptHandler,
				&IntCtrl);
	Xil_ExceptionEnable();

	XScuGic_Config* IntcConfig = XScuGic_LookupConfig(XPAR_SCUGIC_SINGLE_DEVICE_ID);

	Xil_AssertNonvoid(IntcConfig != NULL);

	status = XScuGic_CfgInitialize(&IntCtrl, IntcConfig, IntcConfig->CpuBaseAddress);
	Xil_AssertNonvoid(status == XST_SUCCESS);

	// TODO INT_ID correct?
	u32 IntrId =  XPS_FPGA0_INT_ID;
	// Trigger Type
	XScuGic_SetPriorityTriggerType(&IntCtrl, IntrId, 0xA0, 0x1);
	status = XScuGic_Connect(&IntCtrl, IntrId, (Xil_InterruptHandler)AES_IntrHandler, &aes);
	Xil_AssertNonvoid(status == XST_SUCCESS);

	XScuGic_Enable(&IntCtrl, IntrId);


	AES_Channel* channel = AES_AcquireChannel(&aes, 0);
	AssertNonvoid(channel != NULL);

	AES_Setup(channel, AES_CHAINING_MODE_ECB, key1, NULL);


    char plaintext[AES_BLOCKSIZE]; memcpy(plaintext, plaintext1, AES_BLOCKSIZE); 
    char key[AES_KEYSIZE]; memcpy(key, key1, AES_KEYSIZE); 

	char buffer[AES_BLOCKSIZE]; // Buffer for ciphertext

    printf("\n====== Testing Interrupt enable/disable =====\r\n");

    printf("Starting Encryption with Interrupt enabled...\r\n");
	AES_EnableInterrupt(channel, cbIntrPrint, "success");
	AES_Encrypt(channel, plaintext1, buffer, AES_BLOCKSIZE);

    printf("Starting Encryption with Interrupt disabled...\r\n");
    AES_DisableInterrupt(channel);
	AES_Encrypt(channel, plaintext1, buffer, AES_BLOCKSIZE);

    printf("Starting Encryption with Interrupt enabled again...\r\n");
	AES_EnableInterrupt(channel, cbIntrPrint, "success");
	AES_StartEncrypt(channel, plaintext1, buffer, AES_BLOCKSIZE);
	while (AES_IsBusy(channel)) 
		printf(".");

	printf("\r\nDone.\r\n\n");
	AES_ReleaseChannel(&aes, channel);



    // Test simple ECB encryption for each channel
    printf("\n====== Testing interrupt for each channel =====\r\n");

	// TODO: Start different-length encryption on each channel simultaneously,
	// so the outputs are ordered according to the finished channel 

    printf("Plaintext:\r\n");
    printHex(plaintext1, AES_BLOCKSIZE);

	AES_Channel* channels[AES_NUM_CHANNELS];

    for (unsigned channelIdx = 0; channelIdx < AES_NUM_CHANNELS; channelIdx++)
    {
        printf("Channel %u:\r\n", channel);

		channels[channelIdx] = AES_AcquireChannel(&aes, AES_MAX_PRIORITY - channelIdx); 
		AssertVoid(channels[channelIdx] != NULL);

        uint8_t key[AES_KEYSIZE];
        memcpy(key, key1, AES_KEYSIZE);
        key[0] = channel;

		AES_Setup(channels[channelIdx], AES_CHAINING_MODE_ECB, key, NULL);

        AES_EnableInterrupt(channels[channelIdx], cbIntrChannel, channels[channelIdx]);
	}

    for (unsigned channelIdx = 0; channelIdx < AES_NUM_CHANNELS; channelIdx++)
    {
		// TODO measure time via interrupt routine, start decryption immediately in interrupt routine
		// TODO longer data block, in order so the channels interrupt each other
	}





        printf("[TEST] Channel %u successful:  %s\n\r", channel, isMemEqualStr(plaintext1, buffer, AES_BLOCKSIZE));





	printf("Processed all AES tests.\n\r");

    return 0;
}
