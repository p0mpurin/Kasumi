#include "utils.h"
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include "mbedtls/md.h"
#if defined(__3DS__)
#include <3ds.h>
#elif defined(__vita__)
#include <psp2/kernel/rng.h>
#elif defined(__WIIU__)
#include <mbedtls/entropy_poll.h>
#endif

void utils_random_string(char* s, const int len) {
  int i;

  static const char alphanum[] =
      "0123456789"
      "ABCDEFGHIJKLMNOPQRSTUVWXYZ"
      "abcdefghijklmnopqrstuvwxyz";

#if defined(__3DS__)
  unsigned char random_bytes[64];
  if (len <= (int)sizeof(random_bytes) && R_SUCCEEDED(psInit())) {
    Result rc = PS_GenerateRandomBytes(random_bytes, (size_t)len);
    psExit();
    if (R_SUCCEEDED(rc)) {
      for (i = 0; i < len; ++i) s[i] = alphanum[random_bytes[i] % (sizeof(alphanum) - 1)];
      s[len] = '\0';
      return;
    }
  }
#elif defined(__vita__)
  unsigned char random_bytes[64];
  if (len <= (int)sizeof(random_bytes) && sceKernelGetRandomNumber(random_bytes, (SceSize)len) >= 0) {
    for (i = 0; i < len; ++i) s[i] = alphanum[random_bytes[i] % (sizeof(alphanum) - 1)];
    s[len] = '\0';
    return;
  }
#elif defined(__WIIU__)
  /* Kasumi: the app's own entropy source (source/wiiu/random.c). */
  unsigned char random_bytes[64];
  size_t got = 0;
  if (len <= (int)sizeof(random_bytes) && mbedtls_hardware_poll(NULL, random_bytes, (size_t)len, &got) == 0 &&
      got == (size_t)len) {
    for (i = 0; i < len; ++i) s[i] = alphanum[random_bytes[i] % (sizeof(alphanum) - 1)];
    s[len] = '\0';
    return;
  }
#endif
  srand((unsigned)time(NULL));
  for (i = 0; i < len; ++i) s[i] = alphanum[rand() % (sizeof(alphanum) - 1)];

  s[len] = '\0';
}

void utils_get_hmac_sha1(const char* input, size_t input_len, const char* key, size_t key_len, unsigned char* output) {
  mbedtls_md_context_t ctx;
  mbedtls_md_type_t md_type = MBEDTLS_MD_SHA1;
  mbedtls_md_init(&ctx);
  mbedtls_md_setup(&ctx, mbedtls_md_info_from_type(md_type), 1);
  mbedtls_md_hmac_starts(&ctx, (const unsigned char*)key, key_len);
  mbedtls_md_hmac_update(&ctx, (const unsigned char*)input, input_len);
  mbedtls_md_hmac_finish(&ctx, output);
  mbedtls_md_free(&ctx);
}

void utils_get_md5(const char* input, size_t input_len, unsigned char* output) {
  mbedtls_md_context_t ctx;
  mbedtls_md_type_t md_type = MBEDTLS_MD_MD5;
  mbedtls_md_init(&ctx);
  mbedtls_md_setup(&ctx, mbedtls_md_info_from_type(md_type), 1);
  mbedtls_md_starts(&ctx);
  mbedtls_md_update(&ctx, (const unsigned char*)input, input_len);
  mbedtls_md_finish(&ctx, output);
  mbedtls_md_free(&ctx);
}
