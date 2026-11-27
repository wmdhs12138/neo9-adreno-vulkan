/*
 * Minimal zero-dependency ABI shim for libmapperutils.so on Android 14 (Vendor 33).
 * Satisfies Adreno v800+ vulkan.adreno.so & eglSubDriverAndroid.so DT_NEEDED
 * without pulling SM8750 gralloc5 libs.
 */
#include <stdbool.h>
#include <stdint.h>

/* mapper::GetMetadataState(native_handle const*, vendor_qti_hardware_display_common_MetadataType, bool*) */
__attribute__((visibility("default")))
int _ZN6mapper16GetMetadataStateEPK13native_handle47vendor_qti_hardware_display_common_MetadataTypePb(
    const void* handle, int32_t metadata_type, bool* out_state) {
    (void)handle;
    (void)metadata_type;
    if (out_state) {
        *out_state = false;
    }
    return 5; /* AIMAPPER_ERROR_UNSUPPORTED -> fallback to HIDL IQtiMapper@4.0 */
}

/* mapper::GetFromBufferDescriptor(BufferDescriptorInfo, MetadataType, void*, bool) */
__attribute__((visibility("default")))
int _ZN6mapper23GetFromBufferDescriptorEN4aidl7android8hardware8graphics9allocator20BufferDescriptorInfoE47vendor_qti_hardware_display_common_MetadataTypePvb(
    const void* desc, int32_t metadata_type, void* out_buf, bool flag) {
    (void)desc;
    (void)metadata_type;
    (void)out_buf;
    (void)flag;
    return 5; /* AIMAPPER_ERROR_UNSUPPORTED -> fallback to HIDL IQtiMapper@4.0 */
}
