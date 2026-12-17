#pragma once
// The simulator defines Arduino/PlatformIO for firmware compatibility, but
// crypto links the native wolfSSL library and must use its exact configuration.
#pragma push_macro("ARDUINO")
#pragma push_macro("PLATFORMIO")
#undef ARDUINO
#undef PLATFORMIO
// Keep host libc feature macros (_GNU_SOURCE, _POSIX_THREADS) intact when
// wolfssl/options.h is force-included before C++ standard library headers.
#ifndef WOLFSSL_OPTIONS_IGNORE_SYS
#define WOLFSSL_OPTIONS_IGNORE_SYS
#endif
#include <wolfssl/options.h>
#include <wolfssl/wolfcrypt/settings.h>
#if !defined(WOLFSSL_KEY_GEN) && defined(__cplusplus)
// Arch's packaged libwolfssl omits --enable-keygen; forward-declare the two
// RSA keygen helpers without pulling wolfSSL headers into every TU.
extern "C" {
struct RsaKey;
struct WC_RNG;
int wc_MakeRsaKey(struct RsaKey* key, int size, long e, struct WC_RNG* rng);
int wc_RsaKeyToDer(struct RsaKey* key, unsigned char* output, unsigned int outLen);
}
#endif
#pragma pop_macro("PLATFORMIO")
#pragma pop_macro("ARDUINO")
