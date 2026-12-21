#if defined(SIMULATOR) && defined(FREEINK_CONTENT_WOLFSSL) && !defined(WOLFSSL_KEY_GEN)

// Some Linux distributions (such as Arch) package libwolfssl without
// --enable-keygen. Provide NOT_COMPILED_IN fallbacks for the DRM RSA keygen
// hooks so the native simulator links cleanly without altering freeink-sdk.
#include <wolfssl/wolfcrypt/asn_public.h>
#include <wolfssl/wolfcrypt/error-crypt.h>
#include <wolfssl/wolfcrypt/random.h>
#include <wolfssl/wolfcrypt/rsa.h>

extern "C" {

int wc_MakeRsaKey(RsaKey*, int, long, WC_RNG*) { return NOT_COMPILED_IN; }

int wc_RsaKeyToDer(RsaKey*, byte*, word32) { return NOT_COMPILED_IN; }

int wc_RsaKeyToPublicDer_ex(RsaKey*, byte*, word32, int) { return NOT_COMPILED_IN; }

}  // extern "C"

#endif
