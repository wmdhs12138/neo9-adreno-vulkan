#define _GNU_SOURCE
#include <dlfcn.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>

typedef void* EGLDisplay;
typedef void* EGLConfig;
typedef void* EGLContext;
typedef void* EGLSurface;
typedef unsigned int EGLBoolean;
typedef int EGLint;
typedef unsigned int EGLenum;
typedef unsigned int GLenum;
typedef unsigned int GLuint;
typedef int GLint;

#define EGL_DEFAULT_DISPLAY ((void*)0)
#define EGL_NO_DISPLAY ((void*)0)
#define EGL_NO_CONTEXT ((void*)0)
#define EGL_NO_SURFACE ((void*)0)
#define EGL_NONE 0x3038
#define EGL_SURFACE_TYPE 0x3033
#define EGL_PBUFFER_BIT 0x0001
#define EGL_RENDERABLE_TYPE 0x3040
#define EGL_OPENGL_ES3_BIT 0x0040
#define EGL_RED_SIZE 0x3024
#define EGL_GREEN_SIZE 0x3023
#define EGL_BLUE_SIZE 0x3022
#define EGL_ALPHA_SIZE 0x3021
#define EGL_WIDTH 0x3057
#define EGL_HEIGHT 0x3056
#define EGL_CONTEXT_CLIENT_VERSION 0x3098
#define EGL_OPENGL_ES_API 0x30A0

#define GL_VENDOR 0x1F00
#define GL_RENDERER 0x1F01
#define GL_VERSION 0x1F02
#define GL_SHADING_LANGUAGE_VERSION 0x8B8C
#define GL_VERTEX_SHADER 0x8B31
#define GL_FRAGMENT_SHADER 0x8B30
#define GL_COMPILE_STATUS 0x8B81
#define GL_LINK_STATUS 0x8B82

int main(int argc, char** argv) {
    const char* egl_path = (argc > 1) ? argv[1] : "/system/lib64/libEGL.so";
    const char* gles_path = (argc > 2) ? argv[2] : "/system/lib64/libGLESv2.so";

    printf("[egl_probe] EGL : %s\n", egl_path);
    printf("[egl_probe] GLES: %s\n", gles_path);

    void* egl = dlopen(egl_path, RTLD_NOW | RTLD_LOCAL);
    if (!egl) { fprintf(stderr, "dlopen EGL failed: %s\n", dlerror()); return 1; }
    void* gles = dlopen(gles_path, RTLD_NOW | RTLD_LOCAL);
    if (!gles) { fprintf(stderr, "dlopen GLES failed: %s\n", dlerror()); return 2; }

    EGLDisplay (*eglGetDisplay)(void*) = dlsym(egl, "eglGetDisplay");
    EGLBoolean (*eglInitialize)(EGLDisplay, EGLint*, EGLint*) = dlsym(egl, "eglInitialize");
    EGLBoolean (*eglBindAPI)(EGLenum) = dlsym(egl, "eglBindAPI");
    EGLBoolean (*eglChooseConfig)(EGLDisplay, const EGLint*, EGLConfig*, EGLint, EGLint*) = dlsym(egl, "eglChooseConfig");
    EGLSurface (*eglCreatePbufferSurface)(EGLDisplay, EGLConfig, const EGLint*) = dlsym(egl, "eglCreatePbufferSurface");
    EGLContext (*eglCreateContext)(EGLDisplay, EGLConfig, EGLContext, const EGLint*) = dlsym(egl, "eglCreateContext");
    EGLBoolean (*eglMakeCurrent)(EGLDisplay, EGLSurface, EGLSurface, EGLContext) = dlsym(egl, "eglMakeCurrent");
    EGLBoolean (*eglDestroySurface)(EGLDisplay, EGLSurface) = dlsym(egl, "eglDestroySurface");
    EGLBoolean (*eglDestroyContext)(EGLDisplay, EGLContext) = dlsym(egl, "eglDestroyContext");
    EGLBoolean (*eglTerminate)(EGLDisplay) = dlsym(egl, "eglTerminate");
    EGLint (*eglGetError)(void) = dlsym(egl, "eglGetError");

    const unsigned char* (*glGetString)(GLenum) = dlsym(gles, "glGetString");
    GLuint (*glCreateShader)(GLenum) = dlsym(gles, "glCreateShader");
    void (*glShaderSource)(GLuint, int, const char* const*, const int*) = dlsym(gles, "glShaderSource");
    void (*glCompileShader)(GLuint) = dlsym(gles, "glCompileShader");
    void (*glGetShaderiv)(GLuint, GLenum, GLint*) = dlsym(gles, "glGetShaderiv");
    void (*glDeleteShader)(GLuint) = dlsym(gles, "glDeleteShader");

    if (!eglGetDisplay || !eglInitialize || !glGetString) {
        fprintf(stderr, "Required EGL/GLES entrypoints missing\n");
        return 3;
    }

    EGLDisplay dpy = eglGetDisplay(EGL_DEFAULT_DISPLAY);
    EGLint maj = 0, min = 0;
    if (dpy == EGL_NO_DISPLAY || !eglInitialize(dpy, &maj, &min)) {
        fprintf(stderr, "eglInitialize failed (err=0x%x)\n", eglGetError ? eglGetError() : 0);
        return 4;
    }
    printf("EGL Initialized : %d.%d\n", maj, min);
    if (eglBindAPI) eglBindAPI(EGL_OPENGL_ES_API);

    const EGLint cfg_attr[] = {
        EGL_SURFACE_TYPE, EGL_PBUFFER_BIT,
        EGL_RENDERABLE_TYPE, EGL_OPENGL_ES3_BIT,
        EGL_RED_SIZE, 8, EGL_GREEN_SIZE, 8, EGL_BLUE_SIZE, 8, EGL_ALPHA_SIZE, 8,
        EGL_NONE
    };
    EGLConfig cfg = NULL;
    EGLint num_cfg = 0;
    if (!eglChooseConfig(dpy, cfg_attr, &cfg, 1, &num_cfg) || num_cfg < 1) {
        fprintf(stderr, "eglChooseConfig failed (err=0x%x)\n", eglGetError ? eglGetError() : 0);
        return 5;
    }

    const EGLint pb_attr[] = { EGL_WIDTH, 64, EGL_HEIGHT, 64, EGL_NONE };
    EGLSurface surf = eglCreatePbufferSurface(dpy, cfg, pb_attr);
    const EGLint ctx_attr[] = { EGL_CONTEXT_CLIENT_VERSION, 3, EGL_NONE };
    EGLContext ctx = eglCreateContext(dpy, cfg, EGL_NO_CONTEXT, ctx_attr);
    if (surf == EGL_NO_SURFACE || ctx == EGL_NO_CONTEXT || !eglMakeCurrent(dpy, surf, surf, ctx)) {
        fprintf(stderr, "eglMakeCurrent failed (err=0x%x)\n", eglGetError ? eglGetError() : 0);
        return 6;
    }

    printf("GL_VENDOR       : %s\n", glGetString(GL_VENDOR));
    printf("GL_RENDERER     : %s\n", glGetString(GL_RENDERER));
    printf("GL_VERSION      : %s\n", glGetString(GL_VERSION));
    printf("GLSL_VERSION    : %s\n", glGetString(GL_SHADING_LANGUAGE_VERSION));

    const char* vs_src = "#version 300 es\nvoid main(){ gl_Position = vec4(0.0,0.0,0.0,1.0); }\n";
    GLuint vs = glCreateShader(GL_VERTEX_SHADER);
    glShaderSource(vs, 1, &vs_src, NULL);
    glCompileShader(vs);
    GLint ok = 0;
    glGetShaderiv(vs, GL_COMPILE_STATUS, &ok);
    printf("GLES3 Shader    : %s\n", ok ? "OK" : "FAILED");
    glDeleteShader(vs);

    eglMakeCurrent(dpy, EGL_NO_SURFACE, EGL_NO_SURFACE, EGL_NO_CONTEXT);
    eglDestroyContext(dpy, ctx);
    eglDestroySurface(dpy, surf);
    eglTerminate(dpy);
    return ok ? 0 : 7;
}
