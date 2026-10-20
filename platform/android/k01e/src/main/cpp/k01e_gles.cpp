// ARMv7 / Android 5 GLES 3.0 host and rendering foundation for the K01E.
//
// What this file proves on-device:
//   1. EGL 3.0 context creation on an ANativeWindow from SurfaceView
//   2. GLSL ES 3.00 compilation through TriAevum's PICA dialect translator
//   3. Real GPU geometry draws into an off-screen PICA-shaped framebuffer
//   4. Texture upload and two-texture fragment sampling
//   5. A display-transfer-style portrait -> landscape scanout to the window
//   6. The real 32-bit CTR engine running (symbol from k01e-jni)
//
// It does NOT parse PICA command lists yet. That is the next milestone, and
// the handoff states it explicitly.

#include <EGL/egl.h>
#include <GLES3/gl3.h>
#include <android/log.h>
#include <android/native_window.h>
#include <android/native_window_jni.h>
#include <jni.h>

#include <cmath>
#include <dlfcn.h>
#include <fcntl.h>
#include <unistd.h>
#include <atomic>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <string>
#include <vector>

#include "fast/renderer3ds/pica_gl_shader_dialect.h"

#define LOG_TAG "NebbyK01E"
#define LOGI(...) __android_log_print(ANDROID_LOG_INFO, LOG_TAG, __VA_ARGS__)
#define LOGW(...) __android_log_print(ANDROID_LOG_WARN, LOG_TAG, __VA_ARGS__)
#define LOGE(...) __android_log_print(ANDROID_LOG_ERROR, LOG_TAG, __VA_ARGS__)

#ifndef EGL_OPENGL_ES3_BIT_KHR
#define EGL_OPENGL_ES3_BIT_KHR 0x0040
#endif

namespace {

struct GLState {
    EGLDisplay display = EGL_NO_DISPLAY;
    EGLSurface surface = EGL_NO_SURFACE;
    EGLContext context = EGL_NO_CONTEXT;
    ANativeWindow* window = nullptr;
    int width = 0;
    int height = 0;

    GLuint vao = 0;
    GLuint vbo = 0;
    GLuint program = 0;
    GLuint scanoutProgram = 0;
    GLuint vertexUbo = 0;
    GLuint fragmentUbo = 0;
    GLuint fbo = 0;
    GLuint colorTexture = 0;
    GLuint depthStencil = 0;
    GLuint textures[2] = {0, 0};

    GLint scanoutTextureLocation = -1;
    GLint scanoutFlipLocation = -1;

    uint64_t frames = 0;
    uint64_t draws = 0;
    uint64_t glErrors = 0;
    uint64_t lastError = 0;
    bool ready = false;
    std::string info;
};

GLState g;

constexpr int kRenderWidth = 480;   // PICA top-screen native extent
constexpr int kRenderHeight = 800;  // portrait physical layout

const char* kCanonicalPicaVertex =
    "#version 450\n"
    "layout(location=0) in vec4 pica_input0;\n"
    "layout(location=1) in vec4 pica_input1;\n"
    "layout(location=2) in vec4 pica_input2;\n"
    "layout(location=0) out vec4 pica_primary_color;\n"
    "layout(location=1) out vec2 pica_texcoord0;\n"
    "layout(set=0,binding=0,std140) uniform PicaVertexUniforms {\n"
    "    uint b;\n"
    "    int flip_viewport;\n"
    "    uvec4 i[4];\n"
    "    vec4 f[96];\n"
    "} uniforms;\n"
    "void main() {\n"
    "    mat4 mvp = mat4(uniforms.f[0], uniforms.f[1], "
    "uniforms.f[2], uniforms.f[3]);\n"
    "    vec4 pica_position = mvp * pica_input0;\n"
    "    gl_Position = vec4(pica_position.x, pica_position.y, "
    "-pica_position.z, pica_position.w);\n"
    "    pica_primary_color = pica_input1;\n"
    "    pica_texcoord0 = pica_input2.xy;\n"
    "}\n";

const char* kCanonicalPicaFragment =
    "#version 450\n"
    "layout(location=0) in vec4 pica_primary_color;\n"
    "layout(location=1) in vec2 pica_texcoord0;\n"
    "layout(set=0,binding=1) uniform sampler2D pica_texture0;\n"
    "layout(set=0,binding=2) uniform sampler2D pica_texture1;\n"
    "layout(set=0,binding=4,std140) uniform PicaFragmentUniforms {\n"
    "    vec4 tev_constants[6];\n"
    "    vec4 combiner_buffer_color;\n"
    "    int alpha_reference;\n"
    "    float depth_scale;\n"
    "    float depth_offset;\n"
    "    int w_buffering;\n"
    "    vec4 fog_color;\n"
    "    vec4 fog_lut[64];\n"
    "} fragment_uniforms;\n"
    "layout(location=0) out vec4 pica_color;\n"
    "void main() {\n"
    "    precise vec4 rounded_primary_color = vec4(\n"
    "        floor(pica_primary_color.rgb * 255.0 + 0.5) / 255.0,\n"
    "        pica_primary_color.a);\n"
    "    vec4 tex0 = texture(pica_texture0, pica_texcoord0);\n"
    "    vec4 tex1 = texture(pica_texture1, pica_texcoord0 * 2.0);\n"
    "    pica_color = rounded_primary_color *\n"
    "        mix(tex0, tex1, fragment_uniforms.tev_constants[0].a);\n"
    "}\n";

const char* kScanoutVertex =
    "#version 300 es\n"
    "precision highp float;\n"
    "out vec2 pica_uv;\n"
    "void main() {\n"
    "    const vec2 positions[3] = vec2[3](\n"
    "        vec2(-1.0, -1.0), vec2(3.0, -1.0), vec2(-1.0, 3.0));\n"
    "    vec2 position = positions[gl_VertexID];\n"
    "    gl_Position = vec4(position, 0.0, 1.0);\n"
    "    pica_uv = position * 0.5 + 0.5;\n"
    "}\n";

const char* kScanoutFragment =
    "#version 300 es\n"
    "precision highp float;\n"
    "uniform sampler2D pica_scanout;\n"
    "uniform int pica_flip_y;\n"
    "in vec2 pica_uv;\n"
    "layout(location=0) out vec4 pica_color;\n"
    "void main() {\n"
    "    vec2 uv = vec2(pica_uv.y, pica_uv.x);\n"
    "    if (pica_flip_y != 0) uv.y = 1.0 - uv.y;\n"
    "    pica_color = texture(pica_scanout, uv);\n"
    "}\n";

GLuint CompileShader(GLenum stage, const std::string& source,
                     const char* label) {
    GLuint shader = glCreateShader(stage);
    const char* text = source.c_str();
    GLint length = static_cast<GLint>(source.size());
    glShaderSource(shader, 1, &text, &length);
    glCompileShader(shader);
    GLint compiled = GL_FALSE;
    glGetShaderiv(shader, GL_COMPILE_STATUS, &compiled);
    if (compiled != GL_TRUE) {
        GLint logLength = 0;
        glGetShaderiv(shader, GL_INFO_LOG_LENGTH, &logLength);
        std::string log(static_cast<size_t>(logLength > 1 ? logLength : 1),
                        '\0');
        glGetShaderInfoLog(shader, logLength, nullptr, log.data());
        LOGE("%s shader failed: %s", label, log.c_str());
        fprintf(stderr, "%s shader failed: %s\n", label, log.c_str());
        glDeleteShader(shader);
        return 0;
    }
    LOGI("%s shader compiled (%d bytes)", label,
         static_cast<int>(source.size()));
    return shader;
}

GLuint BuildProgram(const std::string& vertexSource,
                    const std::string& fragmentSource, const char* label) {
    GLuint vertex = CompileShader(GL_VERTEX_SHADER, vertexSource, label);
    if (vertex == 0) return 0;
    GLuint fragment = CompileShader(GL_FRAGMENT_SHADER, fragmentSource, label);
    if (fragment == 0) {
        glDeleteShader(vertex);
        return 0;
    }
    GLuint program = glCreateProgram();
    glAttachShader(program, vertex);
    glAttachShader(program, fragment);
    glLinkProgram(program);
    glDeleteShader(vertex);
    glDeleteShader(fragment);
    GLint linked = GL_FALSE;
    glGetProgramiv(program, GL_LINK_STATUS, &linked);
    if (linked != GL_TRUE) {
        GLint logLength = 0;
        glGetProgramiv(program, GL_INFO_LOG_LENGTH, &logLength);
        std::string log(static_cast<size_t>(logLength > 1 ? logLength : 1),
                        '\0');
        glGetProgramInfoLog(program, logLength, nullptr, log.data());
        LOGE("%s link failed: %s", label, log.c_str());
        fprintf(stderr, "%s link failed: %s\n", label, log.c_str());
        glDeleteProgram(program);
        return 0;
    }
    LOGI("%s program linked", label);
    return program;
}

void StoreMatrix(float* destination, const float* matrix) {
    std::memcpy(destination, matrix, sizeof(float) * 16);
}

void Multiply(const float* a, const float* b, float* out) {
    float result[16];
    for (int column = 0; column < 4; ++column) {
        for (int row = 0; row < 4; ++row) {
            result[column * 4 + row] =
                a[0 * 4 + row] * b[column * 4 + 0] +
                a[1 * 4 + row] * b[column * 4 + 1] +
                a[2 * 4 + row] * b[column * 4 + 2] +
                a[3 * 4 + row] * b[column * 4 + 3];
        }
    }
    std::memcpy(out, result, sizeof(result));
}

void Perspective(float fovRadians, float aspect, float nearPlane,
                 float farPlane, float* out) {
    // The canonical PICA vertex shader emits
    //     gl_Position = vec4(x, y, -pica_position.z, w)
    // and the OpenGL/ES translator converts the canonical clip z to
    //     z_gl = -2 * pica_position.z - w.
    // Visible points therefore need a NEGATIVE pica_position.z; this is the
    // z-flipped projection the canonical Vulkan source expects.
    const float f = 1.0f / std::tan(fovRadians * 0.5f);
    std::memset(out, 0, sizeof(float) * 16);
    out[0] = f / aspect;
    out[5] = f;
    out[10] = farPlane / (farPlane - nearPlane);
    out[11] = -1.0f;
    out[14] = (farPlane * nearPlane) / (farPlane - nearPlane);
}

void Rotation(float radiansX, float radiansY, float* out) {
    const float cx = std::cos(radiansX), sx = std::sin(radiansX);
    const float cy = std::cos(radiansY), sy = std::sin(radiansY);
    // Column-major Ry * Rx.
    std::memset(out, 0, sizeof(float) * 16);
    out[0] = cy;
    out[1] = 0.0f;
    out[2] = -sy;
    out[3] = 0.0f;
    out[4] = sy * sx;
    out[5] = cx;
    out[6] = cy * sx;
    out[7] = 0.0f;
    out[8] = sy * cx;
    out[9] = -sx;
    out[10] = cy * cx;
    out[11] = 0.0f;
    out[12] = 0.0f;
    out[13] = 0.0f;
    out[14] = 0.0f;
    out[15] = 1.0f;
}

// A small cube: position(3), colour(4), uv(2). The PICA vertex shader receives
// vec4 attributes, so the 3-component position gets w = 1.
const float kCubeVertices[] = {
    // front
    -1, -1,  1,  1, 0.2f, 0.9f, 1, 0, 0,
     1, -1,  1,  1, 0.2f, 0.9f, 1, 1, 0,
     1,  1,  1,  1, 0.2f, 0.9f, 1, 1, 1,
    -1, -1,  1,  1, 0.2f, 0.9f, 1, 0, 0,
     1,  1,  1,  1, 0.2f, 0.9f, 1, 1, 1,
    -1,  1,  1,  1, 0.2f, 0.9f, 1, 0, 1,
    // back
     1, -1, -1,  0.2f, 1, 0.6f, 1, 0, 0,
    -1, -1, -1,  0.2f, 1, 0.6f, 1, 1, 0,
    -1,  1, -1,  0.2f, 1, 0.6f, 1, 1, 1,
     1, -1, -1,  0.2f, 1, 0.6f, 1, 0, 0,
    -1,  1, -1,  0.2f, 1, 0.6f, 1, 1, 1,
     1,  1, -1,  0.2f, 1, 0.6f, 1, 0, 1,
    // left
    -1, -1, -1,  1, 1, 0.2f, 1, 0, 0,
    -1, -1,  1,  1, 1, 0.2f, 1, 1, 0,
    -1,  1,  1,  1, 1, 0.2f, 1, 1, 1,
    -1, -1, -1,  1, 1, 0.2f, 1, 0, 0,
    -1,  1,  1,  1, 1, 0.2f, 1, 1, 1,
    -1,  1, -1,  1, 1, 0.2f, 1, 0, 1,
    // right
     1, -1,  1,  1, 0.4f, 0.9f, 1, 0, 0,
     1, -1, -1,  1, 0.4f, 0.9f, 1, 1, 0,
     1,  1, -1,  1, 0.4f, 0.9f, 1, 1, 1,
     1, -1,  1,  1, 0.4f, 0.9f, 1, 0, 0,
     1,  1, -1,  1, 0.4f, 0.9f, 1, 1, 1,
     1,  1,  1,  1, 0.4f, 0.9f, 1, 0, 1,
    // top
    -1,  1,  1,  0.7f, 0.7f, 1, 1, 0, 0,
     1,  1,  1,  0.7f, 0.7f, 1, 1, 1, 0,
     1,  1, -1,  0.7f, 0.7f, 1, 1, 1, 1,
    -1,  1,  1,  0.7f, 0.7f, 1, 1, 0, 0,
     1,  1, -1,  0.7f, 0.7f, 1, 1, 1, 1,
    -1,  1, -1,  0.7f, 0.7f, 1, 1, 0, 1,
    // bottom
    -1, -1, -1,  0.9f, 0.5f, 0.8f, 1, 0, 0,
     1, -1, -1,  0.9f, 0.5f, 0.8f, 1, 1, 0,
     1, -1,  1,  0.9f, 0.5f, 0.8f, 1, 1, 1,
    -1, -1, -1,  0.9f, 0.5f, 0.8f, 1, 0, 0,
     1, -1,  1,  0.9f, 0.5f, 0.8f, 1, 1, 1,
    -1, -1,  1,  0.9f, 0.5f, 0.8f, 1, 0, 1,
};

void BuildTextures() {
    std::vector<uint8_t> checker(64 * 64 * 4);
    for (int y = 0; y < 64; ++y) {
        for (int x = 0; x < 64; ++x) {
            const bool on = ((x / 8) + (y / 8)) & 1;
            uint8_t* pixel = &checker[(y * 64 + x) * 4];
            pixel[0] = on ? 255 : 40;
            pixel[1] = on ? 220 : 60;
            pixel[2] = on ? 120 : 90;
            pixel[3] = 255;
        }
    }
    glGenTextures(2, g.textures);
    glBindTexture(GL_TEXTURE_2D, g.textures[0]);
    glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA8, 64, 64, 0, GL_RGBA,
                 GL_UNSIGNED_BYTE, checker.data());
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_REPEAT);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_REPEAT);

    std::vector<uint8_t> gradient(64 * 64 * 4);
    for (int y = 0; y < 64; ++y) {
        for (int x = 0; x < 64; ++x) {
            uint8_t* pixel = &gradient[(y * 64 + x) * 4];
            pixel[0] = static_cast<uint8_t>(x * 4);
            pixel[1] = static_cast<uint8_t>(y * 4);
            pixel[2] = static_cast<uint8_t>(255 - x * 2);
            pixel[3] = static_cast<uint8_t>((x + y) * 2);
        }
    }
    glBindTexture(GL_TEXTURE_2D, g.textures[1]);
    glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA8, 64, 64, 0, GL_RGBA,
                 GL_UNSIGNED_BYTE, gradient.data());
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_REPEAT);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_REPEAT);
}

void BuildFramebuffer() {
    glGenTextures(1, &g.colorTexture);
    glBindTexture(GL_TEXTURE_2D, g.colorTexture);
    glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA8, kRenderWidth, kRenderHeight, 0,
                 GL_RGBA, GL_UNSIGNED_BYTE, nullptr);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);

    glGenRenderbuffers(1, &g.depthStencil);
    glBindRenderbuffer(GL_RENDERBUFFER, g.depthStencil);
    glRenderbufferStorage(GL_RENDERBUFFER, GL_DEPTH24_STENCIL8,
                          kRenderWidth, kRenderHeight);

    glGenFramebuffers(1, &g.fbo);
    glBindFramebuffer(GL_FRAMEBUFFER, g.fbo);
    glFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0,
                           GL_TEXTURE_2D, g.colorTexture, 0);
    glFramebufferRenderbuffer(GL_FRAMEBUFFER, GL_DEPTH_STENCIL_ATTACHMENT,
                              GL_RENDERBUFFER, g.depthStencil);
    const GLenum status = glCheckFramebufferStatus(GL_FRAMEBUFFER);
    if (status != GL_FRAMEBUFFER_COMPLETE) {
        LOGE("PICA-shaped FBO incomplete: 0x%04x", status);
    } else {
        LOGI("PICA-shaped FBO complete %dx%d", kRenderWidth, kRenderHeight);
    }
    glBindFramebuffer(GL_FRAMEBUFFER, 0);
}

std::string BuildInfoString() {
    char buffer[1024];
    const char* version = reinterpret_cast<const char*>(glGetString(GL_VERSION));
    const char* renderer =
        reinterpret_cast<const char*>(glGetString(GL_RENDERER));
    const char* vendor = reinterpret_cast<const char*>(glGetString(GL_VENDOR));
    const char* glsl =
        reinterpret_cast<const char*>(glGetString(GL_SHADING_LANGUAGE_VERSION));
    GLint maxTexture = 0;
    GLint maxVertexUniformVectors = 0;
    GLint maxFragmentUniformVectors = 0;
    GLint maxVaryingVectors = 0;
    glGetIntegerv(GL_MAX_TEXTURE_SIZE, &maxTexture);
    glGetIntegerv(GL_MAX_VERTEX_UNIFORM_VECTORS, &maxVertexUniformVectors);
    glGetIntegerv(GL_MAX_FRAGMENT_UNIFORM_VECTORS, &maxFragmentUniformVectors);
    glGetIntegerv(GL_MAX_VARYING_VECTORS, &maxVaryingVectors);
    std::snprintf(buffer, sizeof(buffer),
                  "GL_VERSION=%s\nGL_RENDERER=%s\nGL_VENDOR=%s\n"
                  "GLSL=%s\nmax_texture=%d max_vs_uniform=%d "
                  "max_fs_uniform=%d max_varyings=%d",
                  version ? version : "?", renderer ? renderer : "?",
                  vendor ? vendor : "?", glsl ? glsl : "?", maxTexture,
                  maxVertexUniformVectors, maxFragmentUniformVectors,
                  maxVaryingVectors);
    return std::string(buffer);
}

bool InitEgl(ANativeWindow* window) {
    g.display = eglGetDisplay(EGL_DEFAULT_DISPLAY);
    if (g.display == EGL_NO_DISPLAY) {
        LOGE("eglGetDisplay failed");
        return false;
    }
    EGLint major = 0, minor = 0;
    if (eglInitialize(g.display, &major, &minor) != EGL_TRUE) {
        LOGE("eglInitialize failed 0x%04x", eglGetError());
        return false;
    }
    LOGI("EGL %d.%d initialized", major, minor);

    const EGLint configAttributes[] = {
        EGL_RENDERABLE_TYPE, EGL_OPENGL_ES3_BIT_KHR,
        EGL_SURFACE_TYPE, EGL_WINDOW_BIT,
        EGL_RED_SIZE, 8,
        EGL_GREEN_SIZE, 8,
        EGL_BLUE_SIZE, 8,
        EGL_ALPHA_SIZE, 8,
        EGL_DEPTH_SIZE, 24,
        EGL_STENCIL_SIZE, 8,
        EGL_NONE,
    };
    EGLConfig config = nullptr;
    EGLint configCount = 0;
    if (eglChooseConfig(g.display, configAttributes, &config, 1,
                        &configCount) != EGL_TRUE ||
        configCount == 0) {
        LOGE("no GLES 3.0 EGL config (0x%04x, count=%d)", eglGetError(),
             configCount);
        return false;
    }

    const EGLint surfaceAttributes[] = {EGL_NONE};
    g.surface = eglCreateWindowSurface(g.display, config, window,
                                      surfaceAttributes);
    if (g.surface == EGL_NO_SURFACE) {
        LOGE("eglCreateWindowSurface failed 0x%04x", eglGetError());
        return false;
    }

    const EGLint contextAttributes[] = {
        EGL_CONTEXT_CLIENT_VERSION, 3,
        EGL_NONE,
    };
    g.context = eglCreateContext(g.display, config, EGL_NO_CONTEXT,
                                 contextAttributes);
    if (g.context == EGL_NO_CONTEXT) {
        LOGE("eglCreateContext(GLES3) failed 0x%04x", eglGetError());
        return false;
    }
    if (eglMakeCurrent(g.display, g.surface, g.surface, g.context) != EGL_TRUE) {
        LOGE("eglMakeCurrent failed 0x%04x", eglGetError());
        return false;
    }
    EGLint queriedWidth = 0, queriedHeight = 0;
    eglQuerySurface(g.display, g.surface, EGL_WIDTH, &queriedWidth);
    eglQuerySurface(g.display, g.surface, EGL_HEIGHT, &queriedHeight);
    g.width = queriedWidth;
    g.height = queriedHeight;
    LOGI("EGL window surface %dx%d", g.width, g.height);
    return true;
}

void DestroyGl() {
    if (g.display != EGL_NO_DISPLAY) {
        eglMakeCurrent(g.display, EGL_NO_SURFACE, EGL_NO_SURFACE,
                       EGL_NO_CONTEXT);
        if (g.surface != EGL_NO_SURFACE) eglDestroySurface(g.display, g.surface);
        if (g.context != EGL_NO_CONTEXT) eglDestroyContext(g.display, g.context);
        eglTerminate(g.display);
    }
    g.display = EGL_NO_DISPLAY;
    g.surface = EGL_NO_SURFACE;
    g.context = EGL_NO_CONTEXT;
    if (g.window != nullptr) {
        ANativeWindow_release(g.window);
        g.window = nullptr;
    }
    g.ready = false;
}

}  // namespace

extern "C" {

JNIEXPORT jboolean JNICALL
Java_com_nebby_moon_k01e_GlBridge_nativeStart(JNIEnv* env, jobject,
                                              jobject surface) {
    if (g.ready) {
        LOGW("nativeStart called while already running");
        return JNI_TRUE;
    }
    if (surface == nullptr) {
        LOGE("nativeStart: null Surface");
        return JNI_FALSE;
    }
    g.window = ANativeWindow_fromSurface(env, surface);
    if (g.window == nullptr) {
        LOGE("ANativeWindow_fromSurface failed");
        return JNI_FALSE;
    }
    if (!InitEgl(g.window)) {
        DestroyGl();
        return JNI_FALSE;
    }

    g.info = BuildInfoString();
    LOGI("GL info:\n%s", g.info.c_str());
    fprintf(stderr, "NebbyK01E GL info:\n%s\n", g.info.c_str());

    std::string translatedVertex;
    std::string translatedFragment;
    std::string error;
    if (!Fast::Renderer3ds::TranslatePicaShaderToOpenGlEs300(
            kCanonicalPicaVertex, true, translatedVertex, &error)) {
        LOGE("PICA vertex ES translation failed: %s", error.c_str());
        DestroyGl();
        return JNI_FALSE;
    }
    if (!Fast::Renderer3ds::TranslatePicaShaderToOpenGlEs300(
            kCanonicalPicaFragment, false, translatedFragment, &error)) {
        LOGE("PICA fragment ES translation failed: %s", error.c_str());
        DestroyGl();
        return JNI_FALSE;
    }
    g.program = BuildProgram(translatedVertex, translatedFragment, "PICA");
    if (g.program == 0) {
        DestroyGl();
        return JNI_FALSE;
    }
    LOGI("translated ES vertex shader:\n%s", translatedVertex.c_str());
    LOGI("translated ES fragment shader:\n%s", translatedFragment.c_str());

    g.scanoutProgram =
        BuildProgram(kScanoutVertex, kScanoutFragment, "scanout");
    if (g.scanoutProgram == 0) {
        DestroyGl();
        return JNI_FALSE;
    }

    // Uniform-block bindings are explicit on GLES 3.0; layout(binding=) was
    // removed by the ES translator.
    glUseProgram(g.program);
    const GLuint vertexBlock =
        glGetUniformBlockIndex(g.program, "PicaVertexUniforms");
    const GLuint fragmentBlock =
        glGetUniformBlockIndex(g.program, "PicaFragmentUniforms");
    if (vertexBlock != GL_INVALID_INDEX) {
        glUniformBlockBinding(g.program, vertexBlock, 0);
        GLint blockSize = 0;
        glGetActiveUniformBlockiv(g.program, vertexBlock,
                                  GL_UNIFORM_BLOCK_DATA_SIZE, &blockSize);
        LOGI("PicaVertexUniforms block=%u size=%d", vertexBlock, blockSize);
    } else {
        LOGE("PicaVertexUniforms block not found");
    }
    if (fragmentBlock != GL_INVALID_INDEX) {
        glUniformBlockBinding(g.program, fragmentBlock, 4);
        GLint blockSize = 0;
        glGetActiveUniformBlockiv(g.program, fragmentBlock,
                                  GL_UNIFORM_BLOCK_DATA_SIZE, &blockSize);
        LOGI("PicaFragmentUniforms block=%u size=%d", fragmentBlock,
             blockSize);
    } else {
        LOGE("PicaFragmentUniforms block not found");
    }
    const GLint texture0 =
        glGetUniformLocation(g.program, "pica_texture0");
    const GLint texture1 =
        glGetUniformLocation(g.program, "pica_texture1");
    if (texture0 >= 0) glUniform1i(texture0, 1);
    if (texture1 >= 0) glUniform1i(texture1, 2);

    glUseProgram(g.scanoutProgram);
    g.scanoutTextureLocation =
        glGetUniformLocation(g.scanoutProgram, "pica_scanout");
    g.scanoutFlipLocation =
        glGetUniformLocation(g.scanoutProgram, "pica_flip_y");
    glUniform1i(g.scanoutTextureLocation, 0);
    glUniform1i(g.scanoutFlipLocation, 0);

    glGenVertexArrays(1, &g.vao);
    glBindVertexArray(g.vao);
    glGenBuffers(1, &g.vbo);
    glBindBuffer(GL_ARRAY_BUFFER, g.vbo);
    glBufferData(GL_ARRAY_BUFFER, sizeof(kCubeVertices), kCubeVertices,
                 GL_STATIC_DRAW);
    const GLsizei stride = 9 * sizeof(float);
    glEnableVertexAttribArray(0);
    glVertexAttribPointer(0, 3, GL_FLOAT, GL_FALSE, stride,
                          reinterpret_cast<const void*>(0));
    glEnableVertexAttribArray(1);
    glVertexAttribPointer(1, 4, GL_FLOAT, GL_FALSE, stride,
                          reinterpret_cast<const void*>(3 * sizeof(float)));
    glEnableVertexAttribArray(2);
    glVertexAttribPointer(2, 2, GL_FLOAT, GL_FALSE, stride,
                          reinterpret_cast<const void*>(7 * sizeof(float)));

    glGenBuffers(1, &g.vertexUbo);
    glBindBuffer(GL_UNIFORM_BUFFER, g.vertexUbo);
    glBufferData(GL_UNIFORM_BUFFER, 2048, nullptr, GL_DYNAMIC_DRAW);
    glBindBufferBase(GL_UNIFORM_BUFFER, 0, g.vertexUbo);

    glGenBuffers(1, &g.fragmentUbo);
    glBindBuffer(GL_UNIFORM_BUFFER, g.fragmentUbo);
    glBufferData(GL_UNIFORM_BUFFER, 1200, nullptr, GL_DYNAMIC_DRAW);
    glBindBufferBase(GL_UNIFORM_BUFFER, 4, g.fragmentUbo);

    BuildTextures();
    BuildFramebuffer();

    glDisable(GL_CULL_FACE);
    glEnable(GL_DEPTH_TEST);
    while (glGetError() != GL_NO_ERROR) {
    }

    g.ready = true;
    LOGI("GLES 3.0 foundation ready");
    return JNI_TRUE;
}

JNIEXPORT void JNICALL
Java_com_nebby_moon_k01e_GlBridge_nativeStop(JNIEnv*, jobject) {
    if (g.display != EGL_NO_DISPLAY) {
        eglMakeCurrent(g.display, g.surface, g.surface, g.context);
        if (g.program != 0) glDeleteProgram(g.program);
        if (g.scanoutProgram != 0) glDeleteProgram(g.scanoutProgram);
        if (g.vertexUbo != 0) glDeleteBuffers(1, &g.vertexUbo);
        if (g.fragmentUbo != 0) glDeleteBuffers(1, &g.fragmentUbo);
        if (g.vbo != 0) glDeleteBuffers(1, &g.vbo);
        if (g.vao != 0) glDeleteVertexArrays(1, &g.vao);
        if (g.fbo != 0) glDeleteFramebuffers(1, &g.fbo);
        if (g.colorTexture != 0) glDeleteTextures(1, &g.colorTexture);
        if (g.depthStencil != 0) glDeleteRenderbuffers(1, &g.depthStencil);
        glDeleteTextures(2, g.textures);
    }
    DestroyGl();
    g.program = 0;
    g.scanoutProgram = 0;
    g.vertexUbo = 0;
    g.fragmentUbo = 0;
    g.vbo = 0;
    g.vao = 0;
    g.fbo = 0;
    g.colorTexture = 0;
    g.depthStencil = 0;
    g.textures[0] = g.textures[1] = 0;
    g.frames = 0;
    g.draws = 0;
    g.glErrors = 0;
    g.lastError = 0;
    LOGI("GLES host stopped");
}

JNIEXPORT jboolean JNICALL
Java_com_nebby_moon_k01e_GlBridge_nativeFrame(JNIEnv*, jobject,
                                              jfloat seconds) {
    if (!g.ready) return JNI_FALSE;

    EGLint width = 0, height = 0;
    eglQuerySurface(g.display, g.surface, EGL_WIDTH, &width);
    eglQuerySurface(g.display, g.surface, EGL_HEIGHT, &height);
    if (width != g.width || height != g.height) {
        g.width = width;
        g.height = height;
        LOGI("EGL surface resized %dx%d", g.width, g.height);
    }

    // --- PICA-style render pass into the off-screen target -----------------
    glBindFramebuffer(GL_FRAMEBUFFER, g.fbo);
    const GLenum drawBuffer = GL_COLOR_ATTACHMENT0;
    glDrawBuffers(1, &drawBuffer);
    glViewport(0, 0, kRenderWidth, kRenderHeight);
    glClearColor(0.05f, 0.07f, 0.12f, 1.0f);
    glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT |
            GL_STENCIL_BUFFER_BIT);

    float perspective[16];
    float rotation[16];
    float modelViewProjection[16];
    Perspective(1.0f, static_cast<float>(kRenderWidth) / kRenderHeight, 0.5f,
                32.0f, perspective);
    Rotation(seconds * 0.7f, seconds * 0.9f, rotation);
    // Push the cube back into view (column-major translation).
    rotation[14] = -6.0f;
    Multiply(perspective, rotation, modelViewProjection);

    glBindBuffer(GL_UNIFORM_BUFFER, g.vertexUbo);
    std::vector<uint8_t> vertexUniforms(2048, 0);
    StoreMatrix(reinterpret_cast<float*>(vertexUniforms.data()) + 20,
                modelViewProjection);
    glBufferSubData(GL_UNIFORM_BUFFER, 0, vertexUniforms.size(),
                    vertexUniforms.data());

    glBindBuffer(GL_UNIFORM_BUFFER, g.fragmentUbo);
    std::vector<uint8_t> fragmentUniforms(1200, 0);
    float* tev =
        reinterpret_cast<float*>(fragmentUniforms.data());
    tev[0] = 0.0f;
    tev[1] = 0.0f;
    tev[2] = 0.0f;
    tev[3] = 0.35f;  // mix factor between texture0 and texture1
    glBufferSubData(GL_UNIFORM_BUFFER, 0, fragmentUniforms.size(),
                    fragmentUniforms.data());

    glUseProgram(g.program);
    glBindVertexArray(g.vao);
    glActiveTexture(GL_TEXTURE1);
    glBindTexture(GL_TEXTURE_2D, g.textures[0]);
    glActiveTexture(GL_TEXTURE2);
    glBindTexture(GL_TEXTURE_2D, g.textures[1]);
    glDrawArrays(GL_TRIANGLES, 0, 36);
    ++g.draws;


    // --- display transfer / scanout to the Android surface ----------------
    glBindFramebuffer(GL_FRAMEBUFFER, 0);
    glViewport(0, 0, g.width, g.height);
    glDisable(GL_DEPTH_TEST);
    glClearColor(0.02f, 0.02f, 0.03f, 1.0f);
    glClear(GL_COLOR_BUFFER_BIT);

    // The transfer image is physical portrait; fit it transposed to the
    // landscape tablet, exactly like GfxRenderingAPIOGL's PICA scanout.
    const float scale = std::fmin(
        static_cast<float>(g.width) / kRenderHeight,
        static_cast<float>(g.height) / kRenderWidth);
    const int viewportWidth =
        static_cast<int>(std::lround(kRenderHeight * scale));
    const int viewportHeight =
        static_cast<int>(std::lround(kRenderWidth * scale));
    const int viewportX = (g.width - viewportWidth) / 2;
    const int viewportY = (g.height - viewportHeight) / 2;
    glViewport(viewportX, viewportY, viewportWidth, viewportHeight);

    glUseProgram(g.scanoutProgram);
    glActiveTexture(GL_TEXTURE0);
    glBindTexture(GL_TEXTURE_2D, g.colorTexture);
    glBindVertexArray(g.vao);
    glDrawArrays(GL_TRIANGLES, 0, 3);
    ++g.draws;

    ++g.frames;

    GLenum error = GL_NO_ERROR;
    while ((error = glGetError()) != GL_NO_ERROR) {
        ++g.glErrors;
        g.lastError = error;
        if (g.glErrors <= 8) {
            LOGE("GL error 0x%04x at frame %llu", error,
                 static_cast<unsigned long long>(g.frames));
        }
    }

    if (!eglSwapBuffers(g.display, g.surface)) {
        LOGE("eglSwapBuffers failed 0x%04x", eglGetError());
        return JNI_FALSE;
    }
    return JNI_TRUE;
}

JNIEXPORT jstring JNICALL
Java_com_nebby_moon_k01e_GlBridge_nativeInfo(JNIEnv* env, jobject) {
    return env->NewStringUTF(g.info.c_str());
}

JNIEXPORT jstring JNICALL
Java_com_nebby_moon_k01e_GlBridge_nativeStats(JNIEnv* env, jobject) {
    char buffer[256];
    std::snprintf(buffer, sizeof(buffer),
                  "gl=%s frames=%llu draws=%llu gl_errors=%llu last=0x%04x "
                  "surface=%dx%d fbo=%dx%d",
                  g.ready ? "ready" : "stopped",
                  static_cast<unsigned long long>(g.frames),
                  static_cast<unsigned long long>(g.draws),
                  static_cast<unsigned long long>(g.glErrors),
                  static_cast<unsigned>(g.lastError), g.width, g.height,
                  kRenderWidth, kRenderHeight);
    return env->NewStringUTF(buffer);
}

}  // extern "C"

// The native process runs on this same thread and current EGL context.
extern "C" int moon_k01e_boot(const char*,const char*,const char*);
namespace {
std::atomic<void*> moonFrontend{nullptr};
bool SwapMoon(){return eglSwapBuffers(g.display,g.surface)==EGL_TRUE;}
}
extern "C" JNIEXPORT jint JNICALL
Java_com_nebby_moon_k01e_GlBridge_nativeBoot(JNIEnv* env,jobject,jstring libraries,jstring storage) {
    const char* libs=env->GetStringUTFChars(libraries,nullptr);
    const char* root=env->GetStringUTFChars(storage,nullptr);
    const std::string libDir(libs),rootDir(root);
    env->ReleaseStringUTFChars(libraries,libs);env->ReleaseStringUTFChars(storage,root);
    setenv("NEBBY_GLES_SHADER_DUMP",rootDir.c_str(),1);
    const int log=open((rootDir+"/moon-native.log").c_str(),O_WRONLY|O_CREAT|O_TRUNC,0600);
    if(log>=0){dup2(log,STDOUT_FILENO);dup2(log,STDERR_FILENO);close(log);setvbuf(stdout,nullptr,_IOLBF,0);setvbuf(stderr,nullptr,_IOLBF,0);}
    moonFrontend=dlopen((libDir+"/libmoon_triaevum_frontend.so").c_str(),RTLD_NOW);
    if(!moonFrontend.load()){LOGE("Moon frontend: %s",dlerror());return -1;}
    using Attach=bool(*)(int,int,bool(*)());
    const auto attach=reinterpret_cast<Attach>(dlsym(moonFrontend.load(),"moon_gles_attach"));
    if(!attach||!attach(g.width,g.height,SwapMoon)){LOGE("Moon backend initialization failed");return -2;}
    const int result=moon_k01e_boot((rootDir+"/moon.cxi").c_str(),libDir.c_str(),rootDir.c_str());
    LOGI("Moon boot returned %d",result);
    using Detach=void(*)();
    if(auto detach=reinterpret_cast<Detach>(dlsym(moonFrontend.load(),"moon_gles_detach")))detach();
    return result;
}
extern "C" JNIEXPORT void JNICALL
Java_com_nebby_moon_k01e_GlBridge_nativeRequestStop(JNIEnv*,jobject) {
    using Stop=uint32_t(*)();
    if(moonFrontend.load())if(auto stop=reinterpret_cast<Stop>(dlsym(moonFrontend.load(),"pokemon3ds_host_shutdown")))stop();
}

extern "C" JNIEXPORT void JNICALL
Java_com_nebby_moon_k01e_GlBridge_nativeInput(JNIEnv*,jobject,jint buttons,jfloat x,jfloat y) {
    using Input=void(*)(uint32_t,float,float);
    if(auto* module=moonFrontend.load())
        if(auto input=reinterpret_cast<Input>(dlsym(module,"moon_gles_input")))input(buttons,x,y);
}

extern "C" JNIEXPORT jint JNICALL
Java_com_nebby_moon_k01e_GlBridge_nativeToggleScreen(JNIEnv*,jobject) {
    using Toggle=uint32_t(*)();
    if(auto* module=moonFrontend.load())
        if(auto toggle=reinterpret_cast<Toggle>(dlsym(module,"moon_gles_toggle_screen")))return toggle();
    return 1;
}
