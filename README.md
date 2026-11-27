# Neo9 Adreno 740 Closed-Source GPU Driver (`V@0863.1` Vulkan 1.4 + `V@0800.77` GLES)

面向 **vivo iQOO Neo9 (PD2338 / SM8550 / Adreno 740v2, OriginOS 4 Vendor 33, Kernel 5.15.137)** 的纯高通闭源、可自动回滚 **KernelSU 64-bit GPU 驱动升级套件 (`v2.0`)**。

## 1. 实机全局验收对比（非 root App 直连 `/system/lib64/libvulkan.so` & `libEGL.so`）

| 项目 | 原厂固件 (`Stock`) | 本项目 (`v2.0.0-863.1-vk14`) |
|---|---|---|
| **Vulkan 驱动** | `V@0676.49 (2023-10-31)` | **高通闭源 `V@0863.1` (`512.863.1`)** |
| **Vulkan API** | `1.3.128` | **`1.4.295` (`0x00404127`)** |
| **系统总 Vulkan 扩展** | `114` | **`155`（净增 +41 项）** |
| **Vulkan 1.4 Core 实测** | 不支持 | `Map2` + `BindDS2` + `PushConst2` (**4096/4096 BIT-EXACT**) / `HostImageCopy` OPTIMAL (**16384/16384 BIT-EXACT**) / `Granularity 16x4` / `DynamicRenderingLocalRead` / `Maintenance5&6` **全 PASS** |
| **OpenGL ES / SurfaceFlinger** | `3.2 V@0676.49` | **高通闭源 `3.2 V@0800.77 (2026-06-11)`** |
| **OpenCL / 相机算法栈** | `OpenCL 3.0 Adreno 740` | **原厂无损保活（`OpenCL 3.0 Adreno 740` PASS）** |
| **SELinux AVC / KGSL 错误** | 0 | **0 / 0** |

## 2. 核心工程架构
1. **双闭源隔离融合栈（零冲突、吃满高通闭源 LLVM / GMEM / UBWC 优化）**：
   - Vulkan 1.4：`V@0863.1`（`hw/vulkan.adreno.so` + 独立命名 `notgsl.so` / `notadreno_utils.so` / `notllvm-*` / `adrenoutils_extra.so`）。
   - OpenGL ES 3.2：`V@0800.77`（`egl/*` + `libgsl.so` + `libadreno_utils.so` + `libllvm-glnext.so` + `libllvm-qgl.so`）。
   - OpenCL 3.0：保留原厂 `libOpenCL.so` / `libCB.so` / `libllvm-qcom.so`（80/80 符号与 `V@0800.77` `libgsl.so` 兼容，保护相机算法与 AI 算子）。
2. **`V@0863.1` 精准门控解锁 (`tools/patch_v863_vk14.py`)**：
   - `0x452430`：放行驱动内部的 `ro.build.version.sdk=34` 门控至 `SDK=36`，避免 Android 14 上被阉割 Vulkan 1.4 扩展。
   - `0x46b2b0..0x46c500`：仅保留 A7x `supportedVulkanVersions` bit 4（Vulkan 1.4），**完整保留所有 A8xx 专属硬件屏蔽（`mesh_shader=no`, `ray_tracing_pipeline=no`, `smoothLines=0`），绝不伪造硬件不支持特性**。
3. **隔离 C++ 运行时与零依赖 ABI Shim**：
   - `libc35.so`：等长重命名隔离新版 AOSP `libc++.so`，绝不覆盖系统 VNDK 33 `libc++.so`。
   - `shims/libmapperutils_shim.c` + `shims/liballocator_v2_shim.c`（`-nostdlib`）：满足 `sphal` 命名空间依赖并引导回退本机原生 `IQtiMapper@4.0`。
4. **免 `metamodule` 自包含 `tmpfs + overlayfs` 与自动防卡米看门狗**：
   - `post-fs-data.sh` 将 21 个库（77MB）载入 128MB 只读 `tmpfs`，按原厂精确贴标（`vendor_file` / `same_process_hal_file` / `vendor_hal_file`）后只读双层 `overlayfs` 挂载至 `/vendor/lib64`。
   - 开机完成后 `boot-completed.sh` 解除 `.boot_attempt` 标记；万一开机异常，**强重启一次即自动 `touch disable` 回退原厂**。

## 3. 工具链
- `tools/vk_probe.c`：Vulkan HAL/Loader 版本与扩展探测器
- `tools/vk14_verify.c`：Vulkan 1.4 Core 真实硬件功能验证套件（Map2 / Maint5 / Maint6 / HostImageCopy / LocalRead）
- `tools/vk_compute_verify.c`：Compute Shader 4096 元素比特级校验器
- `tools/egl_probe.c` / `tools/opencl_probe.c`：EGL/GLES3 与 OpenCL 3.0 冒烟验证器
- `tools/patch_v863_vk14.py` / `tools/patch_elf_soname.py` / `tools/audit_driver_abi.py` / `tools/build_ksu_module.py`
- `tools/gpu_bench.sh`：GPU 负载、温度、功耗与 `gfxinfo` 采样脚本
