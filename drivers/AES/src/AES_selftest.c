
/***************************** Include Files *******************************/
#include "AES.h"
#include "AES_hw.h"

#include "stdio.h"

/************************** Constant Definitions ***************************/
#if AES_REG_KEY_WRITEONLY
// Can only read registers below KEY
#define AES_SELFTEST_REGSET_LENGTH AES_KEYR_OFFSET
#else
#define AES_SELFTEST_REGSET_LENGTH AES_SR_OFFSET
#endif

// Memory test write value. We make sure no to enable the unit if writing to a CR
#define MEM_TEST_VAL(channel, offset) ( (0xAE000050 | (channel << 24) | (offset << 16)) & ~(1 << EN_POS))
// TODO short encryption test; perhaps just enable, then check CCF

/************************** Function Definitions ***************************/
/**
 *
 * Run a self-test on the driver/device. Note this may be a destructive test if
 * resets of the device are performed.
 *
 * If the hardware system is not built correctly, this function may never
 * return to the caller.
 *
 * @return
 *    - 0   if all self-test code passed
 *    - 1   if any self-test code failed
 *
 * @note    Caching must be turned off for this function so the memory tests work. 
 * @note    Self test may fail if data memory and device are not on the same bus.
 *
 */
int32_t AES_Mem_SelfTest(AES* InstancePtr)
{
	printf("******************************\n\r");
	printf("* User Peripheral Self Test Of AES Unit\n\r");
	printf("******************************\n\n\r");

	/*
	 * Write data to user logic BRAMs and read back
	 */
	printf("AES memory test...\n\r");
	printf("   - local memory address is 0x%08lx\n\r", (uint32_t)InstancePtr->BaseAddress);
	printf("   - write pattern to local BRAM and read back\n\r");
	
	for (uint32_t chIdx = 0; chIdx < AES_NUM_CHANNELS; chIdx++)
	{
		for (unsigned offset = 0; offset < AES_SELFTEST_REGSET_LENGTH; offset += 4)
		{
			AES_WriteReg(InstancePtr->Channels[chIdx].BaseAddress, offset, MEM_TEST_VAL(chIdx, offset));
		}
	}

	for (uint32_t chIdx = 0; chIdx < AES_NUM_CHANNELS; chIdx++)
	{
		for (unsigned offset = 0; offset < AES_SELFTEST_REGSET_LENGTH; offset += 4)
		{
			uint32_t Mem32Val = AES_ReadReg(InstancePtr->Channels[chIdx].BaseAddress, offset);

			if ( Mem32Val != MEM_TEST_VAL(chIdx, offset) ) 
			{
				printf("   - write/read memory failed on address 0x%08lx\n\r",
								(uint32_t)(InstancePtr->Channels[chIdx].BaseAddress + offset));
				return XST_FAILURE;
			}
			// Reset memory value to 0
			AES_WriteReg(InstancePtr->Channels[chIdx].BaseAddress, offset, 0); 
		}
	}

	printf("   - write/read memory passed\r\n");


	printf("AES encryption flag test...\r\n");

	uint8_t testData[AES_BLOCKSIZE];
	AES_Channel *channel = AES_AcquireChannel(InstancePtr, AES_MAX_PRIORITY);

	AES_clearCCFlag(channel);

	if (AES_isCCFlagSet(channel)) {
		printf("  - failed to clear CCF completion flag\r\n");
		AES_ReleaseChannel(InstancePtr, channel);
		return XST_FAILURE;
	}

	AES_Encrypt(channel, testData, testData, AES_BLOCKSIZE);
	uint8_t isCCFSet = 0;
	for (uint32_t i = 0; i < 1e5; i++) {
		if (AES_isCCFlagSet(channel)) {
			isCCFSet = 1;
			break;
		}
	}

	if (!isCCFSet) {
		AES_ReleaseChannel(InstancePtr, channel);
		printf("  - failed: CCF completion flag never set\r\n");
		return XST_FAILURE;
	}

	AES_clearCCFlag(channel);

	if (AES_isCCFlagSet(channel)) {
		printf("  - failed to clear CCF completion flag\r\n");
		AES_ReleaseChannel(InstancePtr, channel);
		return XST_FAILURE;
	}

	AES_ReleaseChannel(InstancePtr, channel);
	printf("    - encryption flag test passed\r\n\n");
	return XST_SUCCESS;
}
