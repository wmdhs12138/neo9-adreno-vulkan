#define _GNU_SOURCE
#include <dlfcn.h>
#include <stdint.h>
#include <stdio.h>

typedef int32_t cl_int;
typedef uint32_t cl_uint;
typedef uint64_t cl_device_type;
typedef void* cl_platform_id;
typedef void* cl_device_id;

#define CL_DEVICE_TYPE_GPU (1ULL << 2)
#define CL_DEVICE_NAME 0x102B
#define CL_DEVICE_VERSION 0x102F
#define CL_DRIVER_VERSION 0x102D

int main(int argc, char** argv) {
    const char* path = (argc > 1) ? argv[1] : "/vendor/lib64/libOpenCL.so";
    void* lib = dlopen(path, RTLD_NOW | RTLD_LOCAL);
    if (!lib) { fprintf(stderr, "[opencl_probe] dlopen failed: %s\n", dlerror()); return 1; }

    cl_int (*clGetPlatformIDs)(cl_uint, cl_platform_id*, cl_uint*) = dlsym(lib, "clGetPlatformIDs");
    cl_int (*clGetDeviceIDs)(cl_platform_id, cl_device_type, cl_uint, cl_device_id*, cl_uint*) = dlsym(lib, "clGetDeviceIDs");
    cl_int (*clGetDeviceInfo)(cl_device_id, cl_uint, size_t, void*, size_t*) = dlsym(lib, "clGetDeviceInfo");

    cl_platform_id plat = NULL;
    cl_uint nplat = 0;
    cl_int rc = clGetPlatformIDs(1, &plat, &nplat);
    if (rc != 0 || nplat == 0) { fprintf(stderr, "[opencl_probe] clGetPlatformIDs failed: %d\n", rc); return 2; }

    cl_device_id dev = NULL;
    cl_uint ndev = 0;
    rc = clGetDeviceIDs(plat, CL_DEVICE_TYPE_GPU, 1, &dev, &ndev);
    if (rc != 0 || ndev == 0) { fprintf(stderr, "[opencl_probe] clGetDeviceIDs failed: %d\n", rc); return 3; }

    char name[256] = {0}, ver[256] = {0}, drv[256] = {0};
    clGetDeviceInfo(dev, CL_DEVICE_NAME, sizeof(name), name, NULL);
    clGetDeviceInfo(dev, CL_DEVICE_VERSION, sizeof(ver), ver, NULL);
    clGetDeviceInfo(dev, CL_DRIVER_VERSION, sizeof(drv), drv, NULL);

    printf("[opencl_probe] %s\n", path);
    printf("  CL_DEVICE_NAME    : %s\n", name);
    printf("  CL_DEVICE_VERSION : %s\n", ver);
    printf("  CL_DRIVER_VERSION : %s\n", drv);
    return 0;
}
