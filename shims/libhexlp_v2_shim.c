/*
 * Minimal zero-dependency ABI shim for vendor.qti.hardware.hexlp-V2-ndk.so.
 * Satisfies Adreno v842+ libgsl.so DT_NEEDED for optional SM8850 NPU foreign command processor.
 * Returns empty shared_ptr from fromBinder so libgsl cleanly marks ForeignCmdProc unavailable.
 */
#include <stdint.h>

typedef struct { void* ptr; void* ctrl; } empty_shared_ptr_t;

__attribute__((visibility("default")))
const char* _ZN4aidl6vendor3qti8hardware5hexlp13IHexlpService10descriptorE =
    "vendor.qti.hardware.hexlp.IHexlpService";

__attribute__((visibility("default")))
void _ZN4aidl6vendor3qti8hardware5hexlp18BnHexlpCallbacksV2C2Ev(void* self) { (void)self; }

__attribute__((visibility("default")))
void _ZN4aidl6vendor3qti8hardware5hexlp18BnHexlpCallbacksV2D2Ev(void* self) { (void)self; }

__attribute__((visibility("default")))
void* _ZN4aidl6vendor3qti8hardware5hexlp18BnHexlpCallbacksV219getInterfaceVersionEPi(void* self, int32_t* ver) {
    (void)self;
    if (ver) *ver = 2;
    return 0;
}

__attribute__((visibility("default")))
void* _ZN4aidl6vendor3qti8hardware5hexlp18BnHexlpCallbacksV216getInterfaceHashEPNSt3__112basic_stringIcNS5_11char_traitsIcEENS5_9allocatorIcEEEE(void* self, void* out) {
    (void)self; (void)out;
    return 0;
}

__attribute__((visibility("default")))
void* _ZN4aidl6vendor3qti8hardware5hexlp18BnHexlpCallbacksV212createBinderEv(void* self) {
    (void)self;
    return 0;
}

#if defined(__aarch64__)
__attribute__((visibility("default")))
void _ZN4aidl6vendor3qti8hardware5hexlp13IHexlpService10fromBinderERKN3ndk10SpAIBinderE(const void* b) {
    (void)b;
    empty_shared_ptr_t* sret;
    __asm__ volatile("mov %0, x8" : "=r"(sret));
    if (sret) { sret->ptr = 0; sret->ctrl = 0; }
}
#elif defined(__arm__)
__attribute__((visibility("default")))
empty_shared_ptr_t* _ZN4aidl6vendor3qti8hardware5hexlp13IHexlpService10fromBinderERKN3ndk10SpAIBinderE(
    empty_shared_ptr_t* sret, const void* b) {
    (void)b;
    if (sret) { sret->ptr = 0; sret->ctrl = 0; }
    return sret;
}
#endif
