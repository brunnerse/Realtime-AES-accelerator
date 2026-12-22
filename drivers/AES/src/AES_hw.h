#ifndef AES_HW_H
#define AES_HW_H

#ifdef __cplusplus
extern "C" {
#endif

#include "AES.h"


#define AES_ADDR_REGISTER_BITS 7

// Address offset definitions
#define AES_CR_OFFSET 0x00
#define AES_DATASIZE_OFFSET 0x04
#define AES_DINR_ADDR_OFFSET 0x08
#define AES_DOUTR_ADDR_OFFSET 0x0c
#define AES_KEYR_OFFSET 0x10
#define AES_IVR_OFFSET 0x30
#define AES_SUSPR_OFFSET 0x40
#define AES_HR_OFFSET 0x50   
#define AES_SR_OFFSET 0x60

// TODO better way than these little endian swaps?
// Position definitions in the Control Register CR
#if AES_BYTE_ORDER == LITTLE_ENDIAN
#define EN_POS 24
#define KEYSIZE_SEL_POS 25
#define MODE_POS 27
#define CHAIN_MODE_POS 29
#define CCFIE_POS 17
#define GCM_PHASE_POS 21
#define CCFC_POS 31
#define PRIORITY_POS 8
#define SR_IRQ_POS 24
#define SR_CCF_POS 16
#define SR_RDERR_POS 8
#define SR_WRERR_POS 0
#define MODE_GCM_IV_INIT 0x02000000
#define MODE_GCM_IV_FINAL 0x01000000
#else
// Normal, Big Endian Positions of the bits
#define EN_POS 0
#define KEYSIZE_SEL_POS 1
#define MODE_POS 3
#define CHAIN_MODE_POS 5
#define CCFIE_POS 9
#define GCM_PHASE_POS 13
#define CCFC_POS 7
#define PRIORITY_POS 16
#define SR_IRQ_POS 0
#define SR_CCF_POS 8
#define SR_RDERR_POS 16
#define SR_WRERR_POS 24
#define MODE_GCM_IV_INIT 0x00000002
#define MODE_GCM_IV_FINAL 0x00000001
#endif

#define MODE_CTR_IV_INIT 0x00000000
#define EN_LEN 1
#define KEYSIZE_SEL_LEN 2
#define MODE_LEN 2
#define CHAIN_MODE_LEN 2
#define CCFIE_LEN 1
#define GCM_PHASE_LEN 2
#define CCFC_LEN 1
#define PRIORITY_LEN 8
#define SR_IRQ_LEN 8
#define SR_CCF_LEN 8
#define SR_WRERR_LEN 8
#define SR_RDERR_LEN 8


// Writing and Reading for the specific microcontroller
/**
 *
 * Write/Read 32 bit value to/from AES_UNIT user logic memory (BRAM).
 *
 * @param   Address is the memory address of the AES device.
 * @param   Data is the value written to user logic memory.
 *
 * @return  The data from the user logic memory.
 *
 * @note
 * C-style signature:
 * 	void AES_mWriteMemory(uint32_t Address, uint32_t Data)
 * 	uint32_t AES_mReadMemory(uint32_t Address)
 *
 */
#include "xil_io.h" // Comment out if file not found
#ifdef XIL_IO_H
#define AES_WriteReg(BaseAddress, RegOffset, Data) \
    Xil_Out32((BaseAddress) + (RegOffset), (Data))
#define AES_ReadReg(BaseAddress, RegOffset) \
    Xil_In32((BaseAddress) + (RegOffset), (Data))
#else
// Alternative implementation of write and read functions if xil_io is not available
#define AES_WriteReg(BaseAddress, RegOffset, Data) \
    (*(volatile uint32_t*)((BaseAddress) + (RegOffset)) = (Data))
#define AES_ReadReg(BaseAddress, RegOffset) \
    (*(volatile uint32_t*)((BaseAddress) + (RegOffset))) 
#endif


#ifdef __cplusplus
}
#endif

#endif // AES_HW_H
