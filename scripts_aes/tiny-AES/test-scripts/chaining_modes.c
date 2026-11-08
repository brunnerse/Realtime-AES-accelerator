#include <stdio.h>
#include <stdbool.h>
#include <string.h>
#include <stdint.h>

// Enable ECB, CTR and CBC mode. Note this can be done before including aes.h or at compile-time.
// E.g. with GCC by using the -D flag: gcc -c aes.c -DCBC=0 -DCTR=1 -DECB=1
#define CBC 1
#define CTR 1
#define ECB 1

#include "aes.h"
#include "aes_constants.h"
#include "test_data.h"

static void test_xcrypt_cbc(bool encrypt);
static void test_xcrypt_cbc(bool encrypt);
static void test_xcrypt_ecb(bool encrypt);
static void test_xcrypt_ecb(bool encrypt);
static void test_xcrypt_ctr(bool encrypt);


const uint8_t *key = key1;

int main(int argc, char **argv)
{
    bool encrypt = true;
    if (argc > 1 && argv[1][0] == 'd')
        encrypt = false;


    printf("Running AES%u %s\n\n", Nk * 32, encrypt ? "Encryption" : "Decryption");


    printf("Key:\n\t");
    phex_len(key, Nk * 4);

    printf("\n============ %s ==========\n", "ECB");
    test_xcrypt_ecb(encrypt);


    printf("============ %s ==========\n", "CBC");
    test_xcrypt_cbc(encrypt); 

    printf("============ %s ==========\n", "CTR");
	test_xcrypt_ctr(encrypt);

    return 0;
}


static void test_xcrypt_ecb(bool encrypt)
{
    uint8_t in[AES_BLOCKLEN]; memcpy(in, plaintext1, AES_BLOCKLEN); 

    
    printf("Input data:\n\t");
    phex(in);

    struct AES_ctx ctx;

    AES_init_ctx(&ctx, key);

    if (encrypt)
        AES_ECB_encrypt(&ctx, in);
    else
        AES_ECB_decrypt(&ctx, in);

    printf("\n\nOutput:\n\t");
    phex(in);
    printf("\n");
}



static void test_xcrypt_cbc(bool encrypt)
{
    uint8_t iv [AES_BLOCKLEN]; memcpy(iv, iv1, AES_BLOCKLEN); 
    uint8_t in [AES_BLOCKLEN*3]; memcpy(in, plaintext, AES_BLOCKLEN * 3); 
    // Exploiting that plaintexts are placed behind each other in memory 

    struct AES_ctx ctx;

    printf("IV:\n\t");
    phex_len(iv, AES_BLOCKLEN);
    printf("\nInput:\n\t");
    phex_len(in, AES_BLOCKLEN * 3);

    AES_init_ctx_iv(&ctx, key, iv);

    if (encrypt)
        AES_CBC_encrypt_buffer(&ctx, in, AES_BLOCKLEN * 3);
    else
        AES_CBC_decrypt_buffer(&ctx, in, AES_BLOCKLEN * 3);

    printf("\n\nOutput:\n\t");
    phex_len(in, AES_BLOCKLEN * 3);
    printf("\n");
}



static void test_xcrypt_ctr(bool encrypt)
{
    (void)encrypt; // Is the same in both directions

    uint8_t iv [AES_BLOCKLEN]; memcpy(iv, iv1, AES_BLOCKLEN); 
    uint8_t in [AES_BLOCKLEN*3]; memcpy(in, plaintext, AES_BLOCKLEN * 3); 
    // TODO Do I need to set the lastword 0x1 by myself?


    *((uint32_t*) (iv + AES_BLOCKLEN - 4)) = 0;


    printf("IV:\n\t");
    phex_len(iv, AES_BLOCKLEN);
    printf("\nInput:\n\t");
    phex_len(in, AES_BLOCKLEN * 3);
    
    struct AES_ctx ctx;
    
    AES_init_ctx_iv(&ctx, key, iv);
    AES_CTR_xcrypt_buffer(&ctx, in, AES_BLOCKLEN * 3);

    printf("\n\nOutput:\n\t");
    phex_len(in, AES_BLOCKLEN * 3);
    printf("\n");
}


