# The toolkit asks for OpenSSL but uses none of it (its SHA-1, RC4 and HMAC are its own): nothing to link on Android.
if(NOT TARGET OpenSSL::Crypto)
    add_library(hitz_no_openssl INTERFACE IMPORTED GLOBAL)
    add_library(OpenSSL::Crypto ALIAS hitz_no_openssl)
endif()
set(OpenSSL_FOUND TRUE)
