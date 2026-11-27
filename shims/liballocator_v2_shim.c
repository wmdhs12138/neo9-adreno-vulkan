/*
 * Minimal zero-dependency ABI shim for android.hardware.graphics.allocator-V2-ndk.so
 * inside Android 14 (Vendor 33) sphal linker namespace.
 * Returns an empty std::shared_ptr<IAllocator> so Adreno v800+ vulkan.adreno.so
 * cleanly falls back to host HIDL IQtiMapper@4.0 / allocator@4.0.
 */
#include <stdint.h>

typedef struct {
    void* ptr;
    void* ctrl;
} empty_shared_ptr_t;

/*
 * C++ ABI (ARM64 AAPCS64 & ARM32 AAPCS):
 *   std::shared_ptr<IAllocator> aidl::android::hardware::graphics::allocator::IAllocator::fromBinder(const ndk::SpAIBinder&)
 * Because std::shared_ptr is non-trivially copyable, the caller passes a hidden pointer
 * to the uninitialized/zeroed return object:
 *   - On AArch64: passed in x8 (indirect result location)
 *   - On ARM32:   passed in r0 (first hidden arg, shifts SpAIBinder& to r1)
 */
#if defined(__aarch64__)
__attribute__((visibility("default")))
void _ZN4aidl7android8hardware8graphics9allocator10IAllocator10fromBinderERKN3ndk10SpAIBinderE(
    const void* binder_ref) {
    (void)binder_ref;
    empty_shared_ptr_t* sret;
    __asm__ volatile("mov %0, x8" : "=r"(sret));
    if (sret) {
        sret->ptr = 0;
        sret->ctrl = 0;
    }
}
#elif defined(__arm__)
__attribute__((visibility("default")))
empty_shared_ptr_t* _ZN4aidl7android8hardware8graphics9allocator10IAllocator10fromBinderERKN3ndk10SpAIBinderE(
    empty_shared_ptr_t* sret, const void* binder_ref) {
    (void)binder_ref;
    if (sret) {
        sret->ptr = 0;
        sret->ctrl = 0;
    }
    return sret;
}
#else
#error "Unsupported architecture"
#endif
