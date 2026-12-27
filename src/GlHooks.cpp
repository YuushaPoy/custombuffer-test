#include "GlHooks.hpp"

#include <pl/memory/Hook.hpp>

#include <algorithm>
#include <atomic>
#include <chrono>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <cstdarg>
#if defined(__ANDROID__)
#include <android/log.h>
#endif
#include <dlfcn.h>
#include <elf.h>
#include <link.h>
#include <string>
#include <sys/mman.h>
#include <unistd.h>
#include <unordered_map>
#include <vector>

namespace buffers {
namespace {

using GLenum = unsigned int;
using GLuint = unsigned int;
using GLint = int;
using GLsizei = int;
using GLboolean = unsigned char;
using GLbitfield = unsigned int;
using GLsizeiptr = long;
using GLintptr = long;

constexpr GLenum GL_READ_FRAMEBUFFER = 0x8CA8, GL_DRAW_FRAMEBUFFER = 0x8CA9;
constexpr GLenum GL_DRAW_FRAMEBUFFER_BINDING = 0x8CA6, GL_READ_FRAMEBUFFER_BINDING = 0x8CAA, GL_RENDERBUFFER = 0x8D41;
constexpr GLenum GL_RENDERBUFFER_BINDING = 0x8CA7, GL_RENDERBUFFER_WIDTH = 0x8D42, GL_RENDERBUFFER_HEIGHT = 0x8D43;
constexpr GLenum GL_RENDERBUFFER_INTERNAL_FORMAT = 0x8D44, GL_RENDERBUFFER_SAMPLES = 0x8CAB;
constexpr GLenum GL_FRAMEBUFFER_COMPLETE = 0x8CD5;
constexpr GLenum GL_TEXTURE_2D = 0x0DE1, GL_TEXTURE0 = 0x84C0, GL_ACTIVE_TEXTURE = 0x84E0, GL_TEXTURE_BINDING_2D = 0x8069;
constexpr GLenum GL_TEXTURE_MIN_FILTER = 0x2801, GL_TEXTURE_MAG_FILTER = 0x2800, GL_TEXTURE_WRAP_S = 0x2802, GL_TEXTURE_WRAP_T = 0x2803;
constexpr GLint GL_NEAREST = 0x2600, GL_LINEAR = 0x2601, GL_CLAMP_TO_EDGE = 0x812F;
constexpr GLenum GL_TEXTURE_WIDTH = 0x1000, GL_TEXTURE_HEIGHT = 0x1001, GL_TEXTURE_INTERNAL_FORMAT = 0x1003;
constexpr GLenum GL_TEXTURE = 0x1702;
constexpr GLenum GL_FRAMEBUFFER_ATTACHMENT_OBJECT_TYPE = 0x8CD0, GL_FRAMEBUFFER_ATTACHMENT_OBJECT_NAME = 0x8CD1,
                 GL_FRAMEBUFFER_ATTACHMENT_TEXTURE_LEVEL = 0x8CD2;
constexpr GLenum GL_COLOR_ATTACHMENT0 = 0x8CE0;
constexpr GLbitfield GL_COLOR_BUFFER_BIT = 0x4000, GL_DEPTH_BUFFER_BIT = 0x0100;
constexpr GLenum GL_DEPTH_ATTACHMENT = 0x8D00, GL_DEPTH_STENCIL_ATTACHMENT = 0x821A;
constexpr GLenum GL_DEPTH = 0x1801;
constexpr GLenum GL_FRAMEBUFFER_ATTACHMENT_DEPTH_SIZE = 0x8216, GL_FRAMEBUFFER_ATTACHMENT_STENCIL_SIZE = 0x8217;
constexpr GLenum GL_DEPTH_COMPONENT16 = 0x81A5, GL_DEPTH_COMPONENT24 = 0x81A6, GL_DEPTH_COMPONENT32F = 0x8CAC,
                 GL_DEPTH24_STENCIL8 = 0x88F0, GL_DEPTH32F_STENCIL8 = 0x8CAD;
constexpr GLenum GL_TEXTURE_COMPARE_MODE = 0x884C, GL_NONE = 0;
constexpr GLenum GL_SCISSOR_TEST = 0x0C11, GL_RASTERIZER_DISCARD = 0x8C89, GL_VIEWPORT = 0x0BA2, GL_CURRENT_PROGRAM = 0x8B8D;
constexpr GLenum GL_RGBA8 = 0x8058, GL_RGB8 = 0x8051, GL_SRGB8_ALPHA8 = 0x8C43, GL_RGBA16F = 0x881A, GL_R11F_G11F_B10F = 0x8C3A,
                 GL_RGB10_A2 = 0x8059, GL_RGB565 = 0x8D62, GL_RGBA4 = 0x8056, GL_RGB5_A1 = 0x8057;
constexpr GLenum GL_BACK = 0x0405, GL_SAMPLES = 0x80A9;
constexpr GLenum GL_RGBA = 0x1908, GL_UNSIGNED_BYTE = 0x1401;
constexpr GLenum GL_PIXEL_PACK_BUFFER = 0x88EB, GL_PIXEL_PACK_BUFFER_BINDING = 0x88ED, GL_STREAM_READ = 0x88E1;
constexpr GLbitfield GL_MAP_READ_BIT = 0x0001;
constexpr GLenum GL_READ_BUFFER = 0x0C02, GL_COLOR_ATTACHMENT0_ENUM = 0x8CE0;
constexpr GLenum GL_FRAMEBUFFER_ATTACHMENT_TEXTURE_CUBE_MAP_FACE = 0x8CD3, GL_FRAMEBUFFER_ATTACHMENT_TEXTURE_LAYER = 0x8CD4;
constexpr GLenum GL_DEPTH_FUNC = 0x0B74, GL_DEPTH_WRITEMASK = 0x0B72, GL_DEPTH_TEST = 0x0B71, GL_DEPTH_CLEAR_VALUE = 0x0B73;
constexpr GLenum GL_POLYGON_OFFSET_FILL = 0x8037, GL_LESS = 0x0201;
constexpr GLenum GL_BLEND = 0x0BE2, GL_COLOR_WRITEMASK = 0x0C23, GL_COLOR_CLEAR_VALUE = 0x0C22;
constexpr GLenum GL_SCISSOR_BOX = 0x0C10, GL_DEPTH_RANGE = 0x0B70, GL_CULL_FACE = 0x0B44, GL_FRONT_FACE = 0x0B46, GL_CULL_FACE_MODE = 0x0B45;
constexpr int kEglDraw = 0x3059;
constexpr GLenum GL_COLOR_ATTACHMENT1 = 0x8CE1, GL_DRAW_BUFFER0 = 0x8825, GL_DRAW_BUFFER1 = 0x8826, GL_COLOR = 0x1800;
constexpr GLenum GL_PROGRAM_OUTPUT = 0x92E4, GL_ACTIVE_RESOURCES = 0x92F5;
// ---- shadow maps ----
// Three maps, the same split Iris/OptiFine use for transparent shadows:
//   s_ShadowMap    depth of OPAQUE casters only                       (Iris: shadowtex1)
//   s_ShadowAll    depth of ALL casters, opaque + transparent         (Iris: shadowtex0)
//   s_ShadowColor  RGBA written by the nearest of those casters       (Iris: shadowcolor0)
// A program that declares "ShadowPass" is an opaque caster: drawn into s_ShadowMap. A program that declares
// "ShadowTransparentPass" is a transparent caster: it is drawn into the all-casters map only (its fragment shader
// writes the colour). The all-casters depth starts as a copy of the opaque depth the first time a transparent
// caster is drawn in a frame, so the opaque casters are not drawn a third time.
// Every draw whose program declares the uniform "ShadowPass" is drawn a second time into a depth-only
// texture while that uniform is 1. Programs that declare the sampler "s_ShadowMap" get the finished map
// of the PREVIOUS frame (double buffered), so receivers never read a half-built map.
// Resolution comes from the material: the uniform "ShadowRes" (vec4: x = texels per side, y = depth bits, z/w unused) of the caster
// program, read once per frame. The map is recreated whenever it changes. Without that uniform: the default.
constexpr int kShadowSize = 1024;                 // default texels per side
constexpr int kShadowSizeMin = 256, kShadowSizeMax = 4096;
constexpr GLenum kShadowFormat = GL_DEPTH_COMPONENT16;   // default (ShadowRes.y unset / 0); ShadowRes.y = 24 or 32 picks DEPTH_COMPONENT24 / 32F
constexpr float kShadowPolySlope = 2.0f, kShadowPolyUnits = 4.0f;  // slope-scaled depth bias while casting
constexpr int kTrackedUnits = 32;
constexpr unsigned kRevalidateFrames = 60;
constexpr unsigned kPrevStaleFrames = 4;   // frames without any capture after which the s_Prev* buffers fall back to white
constexpr unsigned kVerifyMask = 1023;
constexpr GLenum GL_ATTACHMENT_RED_SIZE = 0x8212, GL_ATTACHMENT_ALPHA_SIZE = 0x8215;

struct Gl {
    void (*BindFramebuffer)(GLenum, GLuint);
    void (*FramebufferTexture2D)(GLenum, GLenum, GLenum, GLuint, GLint);
    void (*DrawElements)(GLenum, GLsizei, GLenum, const void*);
    void (*DrawArrays)(GLenum, GLint, GLsizei);
    void (*DrawElementsInstanced)(GLenum, GLsizei, GLenum, const void*, GLsizei);
    void (*DrawArraysInstanced)(GLenum, GLint, GLsizei, GLsizei);
    void (*GenTextures)(GLsizei, GLuint*);
    void (*DeleteTextures)(GLsizei, const GLuint*);
    void (*BindTexture)(GLenum, GLuint);
    void (*TexParameteri)(GLenum, GLenum, GLint);
    void (*TexStorage2D)(GLenum, GLsizei, GLenum, GLsizei, GLsizei);
    void (*ActiveTexture)(GLenum);
    void (*GenFramebuffers)(GLsizei, GLuint*);
    void (*BlitFramebuffer)(GLint, GLint, GLint, GLint, GLint, GLint, GLint, GLint, GLbitfield, GLenum);
    GLenum (*CheckFramebufferStatus)(GLenum);
    GLint (*GetUniformLocation)(GLuint, const char*);
    void (*GetUniformiv)(GLuint, GLint, GLint*);
    void (*GetUniformfv)(GLuint, GLint, float*);
    void (*GetIntegerv)(GLenum, GLint*);
    GLboolean (*IsEnabled)(GLenum);
    void (*Enable)(GLenum);
    void (*Disable)(GLenum);
    GLenum (*GetError)();
    void (*GetTexLevelParameteriv)(GLenum, GLint, GLenum, GLint*);
    void (*GetRenderbufferParameteriv)(GLenum, GLenum, GLint*);
    void (*BindRenderbuffer)(GLenum, GLuint);
    void (*GetFramebufferAttachmentParameteriv)(GLenum, GLenum, GLenum, GLint*);
    void (*UseProgram)(GLuint);
    void (*LinkProgram)(GLuint);
    void (*DeleteProgram)(GLuint);
    void (*ProgramBinary)(GLuint, GLenum, const void*, GLsizei);
    void (*DeleteFramebuffers)(GLsizei, const GLuint*);
    void (*DeleteRenderbuffers)(GLsizei, const GLuint*);
    void (*FramebufferTextureLayer)(GLenum, GLenum, GLuint, GLint, GLint);
    void (*FramebufferRenderbuffer)(GLenum, GLenum, GLenum, GLuint);
    void (*TexImage2D)(GLenum, GLint, GLint, GLsizei, GLsizei, GLint, GLenum, GLenum, const void*);
    void (*RenderbufferStorage)(GLenum, GLenum, GLsizei, GLsizei);
    void (*RenderbufferStorageMultisample)(GLenum, GLsizei, GLenum, GLsizei, GLsizei);
    void (*ReadBuffer)(GLenum);
    void (*Uniform4f)(GLint, float, float, float, float);
    void (*UniformMatrix4fv)(GLint, GLsizei, GLboolean, const float*);   // optional: only needed for PrevViewProj
    void (*Viewport)(GLint, GLint, GLsizei, GLsizei);
    void (*Clear)(GLbitfield);
    void (*ClearDepthf)(float);
    void (*DepthMask)(GLboolean);
    void (*DepthFunc)(GLenum);
    void (*DrawBuffers)(GLsizei, const GLenum*);
    void (*PolygonOffset)(float, float);
    void (*GetFloatv)(GLenum, float*);
    void (*ClearColor)(float, float, float, float);
    void (*ColorMask)(GLboolean, GLboolean, GLboolean, GLboolean);
    void (*GetBooleanv)(GLenum, GLboolean*);
    void (*Scissor)(GLint, GLint, GLsizei, GLsizei);   // optional, loaded separately
    void (*DepthRangef)(float, float);                  // optional, loaded separately
    // optional, only for the extra render target (EXTRA)
    void (*ClearBufferfv)(GLenum, GLint, const float*);
    void (*GetProgramiv)(GLuint, GLenum, GLint*);                                   // optional, diagnostics only
    void (*GetActiveUniform)(GLuint, GLuint, GLsizei, GLsizei*, GLint*, GLenum*, char*);
    void (*GetProgramInterfaceiv)(GLuint, GLenum, GLenum, GLint*);
    void (*Enablei)(GLenum, GLuint);
    void (*Disablei)(GLenum, GLuint);
    GLboolean (*IsEnabledi)(GLenum, GLuint);
    // optional, only for the point light scan (PBO readback)
    void (*GenBuffers)(GLsizei, GLuint*);
    void (*BindBuffer)(GLenum, GLuint);
    void (*BufferData)(GLenum, GLsizeiptr, const void*, GLenum);
    void (*ReadPixels)(GLint, GLint, GLsizei, GLsizei, GLenum, GLenum, void*);
    void* (*MapBufferRange)(GLenum, GLintptr, GLsizeiptr, GLbitfield);
    GLboolean (*UnmapBuffer)(GLenum);
};
Gl real{};

enum Slot {
    kDrawElements, kDrawArrays, kDrawElementsInstanced, kDrawArraysInstanced,
    kUseProgram, kActiveTexture, kBindTexture, kLinkProgram, kDeleteProgram, kProgramBinary,
    kDeleteFramebuffers, kDeleteRenderbuffers, kDeleteTextures, kFramebufferTexture2D, kFramebufferTextureLayer,
    kFramebufferRenderbuffer, kTexStorage2D, kTexImage2D, kRenderbufferStorage, kRenderbufferStorageMultisample, kClear,
    kSlotCount
};
std::atomic<void*> gOrig[kSlotCount];
std::atomic<void*> gSwapOrig{nullptr};
std::atomic<void*> gEglOrig{nullptr};
std::atomic_bool gActive{false};
std::atomic<unsigned> gFrame{0};
std::atomic<unsigned> gSwaps{0};
#if defined(__ANDROID__)
constexpr int kLogFiles = 4;
// Android 15 hides Android/data from file managers, so the log is written to every place that opens:
// the app folder, games/com.mojang, Download and the storage root (whichever the game is allowed to write)
int openLogFiles(FILE** out) {
    char cmd[256] = {0};
    if (FILE* f = std::fopen("/proc/self/cmdline", "r")) {
        std::size_t n = std::fread(cmd, 1, sizeof(cmd) - 1, f);
        cmd[n] = '\0';
        std::fclose(f);
    }
    char path[512];
    int count = 0;
    if (cmd[0]) {
        std::snprintf(path, sizeof(path), "/sdcard/Android/data/%s/files/CustomBuffers.log", cmd);
        if (FILE* f = std::fopen(path, "w")) out[count++] = f;
    }
    static const char* const kShared[] = {"/sdcard/games/com.mojang/CustomBuffers.log", "/sdcard/Download/CustomBuffers.log", "/sdcard/CustomBuffers.log"};
    for (const char* shared : kShared) {
        if (count >= kLogFiles) break;
        if (FILE* f = std::fopen(shared, "w")) out[count++] = f;
    }
    return count;
}
#endif
void logf(const char* fmt, ...) {
#if defined(__ANDROID__)
    char buf[600];
    va_list ap;
    va_start(ap, fmt);
    std::vsnprintf(buf, sizeof(buf), fmt, ap);
    va_end(ap);
    __android_log_print(ANDROID_LOG_INFO, "CustomBuffers", "%s", buf);
    static std::atomic<int> lines{0};
    static std::atomic<int> state{0};
    static FILE* files[kLogFiles] = {nullptr, nullptr, nullptr, nullptr};
    static int fileCount = 0;
    int expected = 0;
    if (state.compare_exchange_strong(expected, 1)) {
        fileCount = openLogFiles(files);
        state.store(2);
    }
    if (state.load() == 2 && fileCount > 0 && lines.fetch_add(1) < 1500) {
        for (int i = 0; i < fileCount; ++i) {
            std::fprintf(files[i], "%s\n", buf);
            std::fflush(files[i]);
        }
    }
#else
    (void)fmt;
#endif
}
void* (*gGetCurrentContext)() = nullptr;
void* (*gGetCurrentSurface)(int) = nullptr;

template <class F>
F resolve(Slot slot, F fallback) {
    void* p = gOrig[slot].load(std::memory_order_acquire);
    return p ? reinterpret_cast<F>(p) : fallback;
}

struct Attach {
    GLuint object = 0;
    bool texture = false;
};
enum Kind { kScreen, kDepth, kKinds };
constexpr const char* kSamplerName[kKinds] = {"s_ScreenBuffer", "s_SceneDepthBuffer"};

struct Own {
    GLuint tex = 0;
    GLuint fbo = 0;
    GLenum format = 0;
    int width = 0, height = 0;
    bool valid = false;
    bool failed = false;
};
constexpr int kSlots = 8;   // one copy per program (pass) and kind; programs beyond that share the last slot
struct CopySlot {
    Own own;
    GLint program = 0;
    unsigned copyFrame = 0xFFFFFFFFu;
    unsigned long long drawsAtCopy = 0, kindDraws = 0;
    unsigned copiesThisFrame = 0;
    std::chrono::steady_clock::time_point lastCopyAt{};
};
struct Units {
    GLint unit[kKinds] = {-1, -1};
    GLint shadowSampler = -1;   // texture unit of s_ShadowMap, -1 if the program has none
    GLint shadowPassLoc = -1;   // location of the "ShadowPass" uniform, -1 if the program is not a caster
    GLint shadowResLoc = -1;   // location of the "ShadowRes" uniform (vec4: x = shadow map resolution, y = depth bits, z/w unused), -1 if absent
    GLint transPassLoc = -1;    // location of "ShadowTransparentPass", -1 if the program is not a transparent caster
    GLint allSampler = -1;      // texture unit of s_ShadowAll, -1 if the program has none
    GLint colorSampler = -1;    // texture unit of s_ShadowColor, -1 if the program has none
    GLint prevSampler = -1;     // texture unit of s_PrevScreenBuffer (last frame's ScreenBuffer), -1 if the program has none
    GLint prevDepthSampler = -1;   // texture unit of s_PrevSceneDepthBuffer (last frame's SceneDepthBuffer), -1 if the program has none
    GLint prevVPLoc = -1;       // location of the "PrevViewProj" mat4 (last frame's u_viewProj, filled by the mod), -1 if absent
    GLint curVPLoc = -1;        // location of the program's own "u_viewProj"
    GLint dataPassLoc = -1;     // "DataPass" (vec4): the mod redraws the program into the data target with x = 1
    GLint dataSampler = -1;     // texture unit of s_PrevDataBuffer, -1 if the program has none
    GLint lightLoc[4] = {-1, -1, -1, -1};   // "PointLight0..3" (vec4: xyz = light position relative to the camera, w = radius, 0 = unused)
    GLint ptPassLoc = -1;       // "PointShadowPass" (vec4): the mod redraws the program into the point light atlas with x = face (1..6), y = light
    GLint ptSampler = -1;       // texture unit of s_PointShadow, -1 if the program has none
    GLint camLoc = -1;          // "CameraPosition" (vec4): read by the mod to keep lights in world space
    mutable unsigned lightFrame = 0xFFFFFFFFu;
    GLint projLoc = -1, viewLoc = -1;   // u_proj / u_view: used (proj * view) when the program has no u_viewProj
    mutable int vpLogs = 0;             // diagnostics already written for PrevViewProj
    GLint extraSampler = -1;    // texture unit of s_ExtraBuffer (the extra render target), -1 if the program has none
    bool extraWrites = false;   // the program writes a second fragment output (or declares the ExtraTarget marker): draw it into the extra target
    // chunk culling (see cullsOutsideMap): locations of u_model / ShadowCull / GameTimeOfDay, -1 if the program has none
    GLint modelLoc = -1, cullLoc = -1, timeLoc = -1;
    struct Cull {               // refreshed once per frame per program
        unsigned frame = 0xFFFFFFFFu;
        bool on = false;
        float radius = 0.0f, limit = 0.0f, lx = 0.0f, ly = 1.0f;
    };
    mutable Cull cull;
    mutable bool shadowLogged = false;   // the program's ShadowRes / ShadowCull values were written to the log
    // Minecraft's own renderer (Vibrant Visuals) also has a "ShadowPass" uniform and an "s_ShadowMap" sampler. Only programs that
    // opt into this mod's atlas contract by declaring ShadowRes (or ShadowCull) are cast or get the maps; native ones are left alone.
    bool customShadow() const { return shadowResLoc >= 0 || cullLoc >= 0; }
};
struct ExtraTarget {            // optional second colour attachment of the game's main framebuffer (opt-in per program)
    Own own;
    GLuint fbo = 0;             // game framebuffer the texture is attached to (as COLOR_ATTACHMENT1)
    GLuint attachedTex = 0;     // texture currently attached to it
    unsigned checkedFrame = 0xFFFFFFFFu;
    unsigned clearedFrame = 0xFFFFFFFFu;
    bool failed = false, blendWarned = false;
};
struct DataTarget {             // own half resolution RGBA8 target the program is redrawn into (DataPass), double buffered
    GLuint tex[2] = {0, 0}, fbo[2] = {0, 0}, depth = 0;
    int w = 0, h = 0;
    int write = 0;              // index written this frame; the other one is what s_PrevDataBuffer shows
    bool created = false, failed = false, readValid = false;
    unsigned clearedFrame = 0xFFFFFFFFu;
    unsigned noWrite = 0;
    unsigned casts = 0, logs = 0;
};
struct Shadow {
    GLuint tex[2] = {0, 0};
    GLuint fbo[2] = {0, 0};
    int write = 0;              // index being written this frame; the other one is read by receivers
    int size = 0;               // texels per side of the current (or last attempted) maps
    unsigned sizeFrame = 0xFFFFFFFFu;   // frame in which the material resolution was last read
    int wantedSize = 0;         // resolution the material asked for in that frame
    GLenum format = kShadowFormat, wantedFormat = kShadowFormat;   // depth format of the maps, and the one the material asked for
    unsigned castsSinceCreate = 0;   // caster draws since the maps were created (GL errors are only drained for the first few)
    bool created = false, failed = false, readValid = false;
    unsigned clearedFrame = 0xFFFFFFFFu;
    // all-casters map: depth + colour, double buffered like the opaque map, created when the first transparent caster draws
    GLuint allTex[2] = {0, 0}, colorTex[2] = {0, 0}, allFbo[2] = {0, 0};
    bool allCreated = false, allFailed = false, allReadValid = false;
    unsigned allFrame = 0xFFFFFFFFu;    // frame in which the all-casters map was started (depth copied, colour cleared)
    unsigned casts = 0, culled = 0;     // caster draws / culled chunk draws since the last diagnostic log line
    unsigned logFrame = 0xFFFFFFFFu;
    unsigned logCount = 0;
};
struct Probe {
    bool known = false, ok = false;
    GLuint fbo = 0;
    void* surface = nullptr;
    unsigned epoch = 0, frame = 0;
    int width = 0, height = 0, samples = 0;
    GLenum format = 0;
};
struct Track {
    GLint program = -1;
    GLint active = -1;
    GLint bound2d[kTrackedUnits];
    bool bad = false;
    Track() { std::fill(std::begin(bound2d), std::end(bound2d), -1); }
};
constexpr int kMaxLights = 4, kPtLights = 2;
constexpr unsigned kScanInterval = 6, kLightKeep = 150;
constexpr float kLightRadius = 14.0f;
constexpr int kPointRes = 192;
struct PointLights {
    struct L { float abs[3] = {0.0f, 0.0f, 0.0f}; unsigned seen = 0; bool used = false; };
    L l[kMaxLights];
    bool wanted = false;
    float camAbs[3] = {0.0f, 0.0f, 0.0f};
    unsigned camFrame = 0xFFFFFFFFu;
    bool camOk = false;
    // scan: DataPass = 2 redraw into a quarter resolution target, read back asynchronously
    DataTarget scan;
    bool scanDrawn = false, noPbo = false, pending = false;
    float scanP[16] = {}, scanV[16] = {}, scanCam[3] = {0.0f, 0.0f, 0.0f};
    bool scanMat = false;
    int scanW = 0, scanH = 0;
    GLuint pbo = 0;
    long pboBytes = 0;
    unsigned pendingFrame = 0;
    int pendW = 0, pendH = 0;
    float pendP[16] = {}, pendV[16] = {}, pendCam[3] = {0.0f, 0.0f, 0.0f};
    bool pendMat = false;
    // per frame view: lights sorted by distance, positions relative to the camera
    unsigned orderFrame = 0xFFFFFFFFu;
    int count = 0;
    int order[kMaxLights] = {0, 1, 2, 3};
    float rel[kMaxLights][3] = {};
    // point light shadow atlas: 3 x 2 faces per light, lights stacked, double buffered
    GLuint tex[2] = {0, 0}, fbo[2] = {0, 0};
    int write = 0;
    bool created = false, failed = false, readValid = false;
    unsigned clearedFrame = 0xFFFFFFFFu, noWrite = 0;
    unsigned logs = 0, casts = 0, culled = 0, detections = 0;
};
struct State {
    void* ctx = nullptr;
    unsigned frame = 0;
    unsigned epoch = 0;
    unsigned long long draws = 0;
    unsigned long long drawsAtSync = 0;
    unsigned capOk = 0, capSkip = 0, fbUsed = 0, skipLogs = 0;
    unsigned depthDebugLogs = 0;
    unsigned shadowProgramLogs = 0;
    unsigned depthCandidateLogs = 0;
    unsigned depthFoundLogs = 0;
    Track tr;
    Probe probe[kKinds];
    unsigned recaptures = 0;
    unsigned failedFrames[kKinds] = {}, retries[kKinds] = {};
    std::unordered_map<GLuint, Units> unitsOf;
    CopySlot slot[kKinds][kSlots];
    ExtraTarget extra;
    DataTarget data;
    PointLights pl;
    GLuint black = 0;           // 1x1 transparent black texture: what s_PrevDataBuffer shows before any data exists
    int curSlot[kKinds] = {0, 0};          // slot the running capture writes to
    int lastCaptureSlot[kKinds] = {-1, -1};   // slot captured last this frame, per kind
    int prevSlot[kKinds] = {-1, -1};          // slot that holds the last capture of the previous frame, per kind
    unsigned noCapture[kKinds] = {0, 0};      // frames in a row without a capture taken by a shader pass (s_ScreenBuffer / s_SceneDepthBuffer)
    unsigned noAny[kKinds] = {0, 0};          // frames in a row without any capture at all (shader pass or late capture)
    bool regular[kKinds] = {false, false};    // a shader pass took the copy this frame
    unsigned lateNeed[kKinds] = {0, 0};       // last frame a program that reads the s_Prev* buffer of that kind drew (+1)
    unsigned worldDraws = 0, worldPrev[2] = {0, 0};   // draws of programs that use our buffers, this frame and the two before
    bool lastWorld = false, lateDone = false;
    unsigned lateCaptures = 0;
    float curVP[16] = {}, prevVP[16] = {};    // u_viewProj of this / the previous frame
    bool haveCurVP = false, havePrevVP = false;
    unsigned vpFrame = 0xFFFFFFFFu;
    Shadow sh;
    GLuint fallback[kKinds] = {0, 0};
    GLuint lastProgram = 0;
    const Units* lastUnits = nullptr;
};
State& state() {
    static thread_local State s;
    return s;
}

Own& cur(State& st, Kind kind) { return st.slot[kind][st.curSlot[kind]].own; }

int slotFor(State& st, Kind kind, GLint program) {
    int freeSlot = -1;
    for (int i = 0; i < kSlots; ++i) {
        if (st.slot[kind][i].program == program) return i;
        if (freeSlot < 0 && st.slot[kind][i].program == 0) freeSlot = i;
    }
    if (freeSlot < 0) return kSlots - 1;
    st.slot[kind][freeSlot].program = program;
    logf("SLOT kind=%d program=%d -> slot %d", static_cast<int>(kind), program, freeSlot);
    return freeSlot;
}

constexpr int kScratchUnit = 15;
constexpr unsigned kMaxCopiesPerFrame = 6;
constexpr int kMinCopyGapMs = 5;

bool queryAttachment(const Attach& a, int& w, int& h, GLenum& format, int& samples) {
    GLint iw = 0, ih = 0, fmt = 0, ms = 0;
    if (a.texture) {
        real.ActiveTexture(GL_TEXTURE0 + kScratchUnit);
        real.BindTexture(GL_TEXTURE_2D, a.object);
        real.GetTexLevelParameteriv(GL_TEXTURE_2D, 0, GL_TEXTURE_WIDTH, &iw);
        real.GetTexLevelParameteriv(GL_TEXTURE_2D, 0, GL_TEXTURE_HEIGHT, &ih);
        real.GetTexLevelParameteriv(GL_TEXTURE_2D, 0, GL_TEXTURE_INTERNAL_FORMAT, &fmt);
    } else {
        real.BindRenderbuffer(GL_RENDERBUFFER, a.object);
        real.GetRenderbufferParameteriv(GL_RENDERBUFFER, GL_RENDERBUFFER_WIDTH, &iw);
        real.GetRenderbufferParameteriv(GL_RENDERBUFFER, GL_RENDERBUFFER_HEIGHT, &ih);
        real.GetRenderbufferParameteriv(GL_RENDERBUFFER, GL_RENDERBUFFER_INTERNAL_FORMAT, &fmt);
        real.GetRenderbufferParameteriv(GL_RENDERBUFFER, GL_RENDERBUFFER_SAMPLES, &ms);
    }
    samples = ms;
    w = iw;
    h = ih;
    format = static_cast<GLenum>(fmt);
    return iw > 0 && ih > 0 && fmt != 0;
}

bool currentAttachment(GLenum attachment, Attach& out) {
    GLint type = 0, name = 0, level = 0;
    real.GetFramebufferAttachmentParameteriv(GL_DRAW_FRAMEBUFFER, attachment, GL_FRAMEBUFFER_ATTACHMENT_OBJECT_TYPE, &type);
    if (type != static_cast<GLint>(GL_TEXTURE) && type != static_cast<GLint>(GL_RENDERBUFFER)) return false;
    real.GetFramebufferAttachmentParameteriv(GL_DRAW_FRAMEBUFFER, attachment, GL_FRAMEBUFFER_ATTACHMENT_OBJECT_NAME, &name);
    const bool isTexture = type == static_cast<GLint>(GL_TEXTURE);
    if (isTexture) {
        GLint layer = 0, face = 0;
        real.GetFramebufferAttachmentParameteriv(GL_DRAW_FRAMEBUFFER, attachment, GL_FRAMEBUFFER_ATTACHMENT_TEXTURE_LEVEL, &level);
        real.GetFramebufferAttachmentParameteriv(GL_DRAW_FRAMEBUFFER, attachment, GL_FRAMEBUFFER_ATTACHMENT_TEXTURE_LAYER, &layer);
        real.GetFramebufferAttachmentParameteriv(GL_DRAW_FRAMEBUFFER, attachment, GL_FRAMEBUFFER_ATTACHMENT_TEXTURE_CUBE_MAP_FACE, &face);
        if (level != 0 || layer != 0 || face != 0) return false;
    }
    out = {static_cast<GLuint>(name), isTexture};
    return name != 0;
}

struct Saved {
    GLint drawFbo, readFbo, renderbuffer, activeTexture, scratchTexture;
    GLint viewport[4];
    GLboolean scissor, discard;
};
void save(Saved& s) {
    real.GetIntegerv(GL_DRAW_FRAMEBUFFER_BINDING, &s.drawFbo);
    real.GetIntegerv(GL_READ_FRAMEBUFFER_BINDING, &s.readFbo);
    real.GetIntegerv(GL_RENDERBUFFER_BINDING, &s.renderbuffer);
    real.GetIntegerv(GL_ACTIVE_TEXTURE, &s.activeTexture);
    real.ActiveTexture(GL_TEXTURE0 + kScratchUnit);
    real.GetIntegerv(GL_TEXTURE_BINDING_2D, &s.scratchTexture);
    real.GetIntegerv(GL_VIEWPORT, s.viewport);
    s.scissor = real.IsEnabled(GL_SCISSOR_TEST);
    s.discard = real.IsEnabled(GL_RASTERIZER_DISCARD);
}
void setEnabled(GLenum cap, GLboolean on) {
    if (on) real.Enable(cap);
    else real.Disable(cap);
}
void restore(const Saved& s) {
    real.ActiveTexture(GL_TEXTURE0 + kScratchUnit);
    real.BindTexture(GL_TEXTURE_2D, static_cast<GLuint>(s.scratchTexture));
    real.ActiveTexture(static_cast<GLenum>(s.activeTexture));
    real.BindRenderbuffer(GL_RENDERBUFFER, static_cast<GLuint>(s.renderbuffer));
    real.BindFramebuffer(GL_READ_FRAMEBUFFER, static_cast<GLuint>(s.readFbo));
    real.BindFramebuffer(GL_DRAW_FRAMEBUFFER, static_cast<GLuint>(s.drawFbo));
    setEnabled(GL_SCISSOR_TEST, s.scissor);
    setEnabled(GL_RASTERIZER_DISCARD, s.discard);
}

bool screenFormatOk(GLenum f) {
    return f == GL_RGBA8 || f == GL_RGB8 || f == GL_SRGB8_ALPHA8 || f == GL_RGBA16F || f == GL_R11F_G11F_B10F || f == GL_RGB10_A2 ||
           f == GL_RGB565 || f == GL_RGBA4 || f == GL_RGB5_A1;
}
bool depthFormatOk(GLenum f) {
    return f == GL_DEPTH_COMPONENT16 || f == GL_DEPTH_COMPONENT24 || f == GL_DEPTH_COMPONENT32F || f == GL_DEPTH24_STENCIL8 ||
           f == GL_DEPTH32F_STENCIL8;
}
bool hasStencil(GLenum f) { return f == GL_DEPTH24_STENCIL8 || f == GL_DEPTH32F_STENCIL8; }

bool ensureTexture(Own& own, Kind kind, int w, int h, GLenum format) {
    if (own.tex && own.width == w && own.height == h && own.format == format) return true;
    if (own.tex) real.DeleteTextures(1, &own.tex);
    own.tex = 0;
    if (!own.fbo) real.GenFramebuffers(1, &own.fbo);

    real.GenTextures(1, &own.tex);
    real.ActiveTexture(GL_TEXTURE0 + kScratchUnit);
    real.BindTexture(GL_TEXTURE_2D, own.tex);
    real.TexStorage2D(GL_TEXTURE_2D, 1, format, w, h);
    const GLint filter = kind == kDepth ? GL_NEAREST : GL_LINEAR;
    real.TexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, filter);
    real.TexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, filter);
    real.TexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
    real.TexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
    if (kind == kDepth) real.TexParameteri(GL_TEXTURE_2D, GL_TEXTURE_COMPARE_MODE, GL_NONE);

    real.BindFramebuffer(GL_DRAW_FRAMEBUFFER, own.fbo);
    if (kind == kDepth) {
        real.FramebufferTexture2D(GL_DRAW_FRAMEBUFFER, GL_DEPTH_STENCIL_ATTACHMENT, GL_TEXTURE_2D, 0, 0);
        real.FramebufferTexture2D(GL_DRAW_FRAMEBUFFER, hasStencil(format) ? GL_DEPTH_STENCIL_ATTACHMENT : GL_DEPTH_ATTACHMENT, GL_TEXTURE_2D, own.tex, 0);
    } else {
        real.FramebufferTexture2D(GL_DRAW_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, own.tex, 0);
    }
    const GLenum status = real.CheckFramebufferStatus(GL_DRAW_FRAMEBUFFER);
    if (kind == kDepth) logf("DEPTH create: tex=%u fbo=%u size=%dx%d format=0x%x status=0x%x", own.tex, own.fbo, w, h, format, status);
    if (status != GL_FRAMEBUFFER_COMPLETE) {
        return false;
    }
    own.width = w;
    own.height = h;
    own.format = format;
    return true;
}

GLuint fallbackTexture(State& st, Kind kind) {
    GLuint& tex = st.fallback[kind];
    if (tex) return tex;
    Saved saved{};
    save(saved);
    while (real.GetError() != 0) {}
    GLuint t = 0;
    real.GenTextures(1, &t);
    real.ActiveTexture(GL_TEXTURE0 + kScratchUnit);
    real.BindTexture(GL_TEXTURE_2D, t);
    const unsigned char white[4] = {255, 255, 255, 255};
    real.TexImage2D(GL_TEXTURE_2D, 0, static_cast<GLint>(GL_RGBA8), 1, 1, 0, GL_RGBA, GL_UNSIGNED_BYTE, white);
    real.TexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_NEAREST);
    real.TexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_NEAREST);
    real.TexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
    real.TexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
    restore(saved);
    if (real.GetError() != 0) {
        while (real.GetError() != 0) {}
        if (t) real.DeleteTextures(1, &t);
        return 0;
    }
    tex = t;
    return tex;
}

GLuint blackTexture(State& st) {
    if (st.black) return st.black;
    Saved saved{};
    save(saved);
    while (real.GetError() != 0) {}
    GLuint t = 0;
    real.GenTextures(1, &t);
    real.ActiveTexture(GL_TEXTURE0 + kScratchUnit);
    real.BindTexture(GL_TEXTURE_2D, t);
    const unsigned char zero[4] = {0, 0, 0, 0};
    real.TexImage2D(GL_TEXTURE_2D, 0, static_cast<GLint>(GL_RGBA8), 1, 1, 0, GL_RGBA, GL_UNSIGNED_BYTE, zero);
    real.TexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_NEAREST);
    real.TexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_NEAREST);
    real.TexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
    real.TexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
    restore(saved);
    if (real.GetError() != 0) {
        while (real.GetError() != 0) {}
        if (t) real.DeleteTextures(1, &t);
        return 0;
    }
    st.black = t;
    return t;
}

void skip(State& st, Kind kind) {
    cur(st, kind).valid = false;
    ++st.capSkip;
    if (st.skipLogs < 12) {
        ++st.skipLogs;
        const Probe& pr = st.probe[kind];
        logf("capture skipped kind=%d frame=%u probe(ok=%d %dx%d ms=%d fmt=0x%x)", static_cast<int>(kind), st.frame, pr.ok ? 1 : 0, pr.width, pr.height, pr.samples, pr.format);
    }
}

void finishCapture(State& st, Kind kind, Saved& saved, GLuint sceneFbo, int vx, int vy, int vw, int vh, int w, int h, GLenum format,
                   int samples, bool known) {
    Own& own = cur(st, kind);
    if (real.GetError() != 0) known = false;
    if (vx < 0) { vw += vx; vx = 0; }
    if (vy < 0) { vh += vy; vy = 0; }
    vw = std::min(vw, w - vx);
    vh = std::min(vh, h - vy);

    if (!known) {
        if (kind == kDepth && st.depthDebugLogs++ < 80) logf("DEPTH capture rejected: frame=%u srcFbo=%u viewport=%d,%d %dx%d known=0", st.frame, sceneFbo, vx, vy, vw, vh);
        restore(saved);
        skip(st, kind);
        return;
    }
    const bool formatOk = kind == kDepth ? depthFormatOk(format) : screenFormatOk(format);
    if (!formatOk || vw < 16 || vh < 16) {
        if (kind == kDepth && st.depthDebugLogs++ < 80) logf("DEPTH capture unsupported: frame=%u srcFbo=%u size=%dx%d fmt=0x%x formatOk=%d", st.frame, sceneFbo, vw, vh, format, formatOk ? 1 : 0);
        restore(saved);
        skip(st, kind);
        return;
    }
    int dw = vw, dh = vh;
    GLint filter = GL_NEAREST;
    if (kind == kScreen && samples == 0) {
        dw = (vw + 1) / 2;
        dh = (vh + 1) / 2;
        filter = GL_LINEAR;
    }
    if (!ensureTexture(own, kind, dw, dh, format)) {
        if (kind == kDepth && st.depthDebugLogs++ < 80) logf("DEPTH destination FBO failed: frame=%u tex=%u fbo=%u size=%dx%d fmt=0x%x", st.frame, own.tex, own.fbo, dw, dh, format);
        restore(saved);
        own.failed = true;
        return;
    }

    real.Disable(GL_SCISSOR_TEST);
    real.Disable(GL_RASTERIZER_DISCARD);
    real.BindFramebuffer(GL_READ_FRAMEBUFFER, sceneFbo);
    real.BindFramebuffer(GL_DRAW_FRAMEBUFFER, own.fbo);
    GLint prevRead = static_cast<GLint>(GL_COLOR_ATTACHMENT0_ENUM);
    bool forcedRead = false;
    if (kind == kScreen && sceneFbo != 0 && real.ReadBuffer) {
        real.GetIntegerv(GL_READ_BUFFER, &prevRead);
        if (prevRead != static_cast<GLint>(GL_COLOR_ATTACHMENT0_ENUM)) {
            real.ReadBuffer(GL_COLOR_ATTACHMENT0_ENUM);
            forcedRead = true;
        }
    }
    real.BlitFramebuffer(vx, vy, vx + vw, vy + vh, 0, 0, dw, dh, kind == kDepth ? GL_DEPTH_BUFFER_BIT : GL_COLOR_BUFFER_BIT, static_cast<GLenum>(filter));
    if (forcedRead) real.ReadBuffer(static_cast<GLenum>(prevRead));
    restore(saved);

    const GLenum error = real.GetError();
    while (real.GetError() != 0) {}
    if (kind == kDepth && st.depthDebugLogs++ < 80) logf("DEPTH blit: frame=%u srcFbo=%u dstFbo=%u viewport=%d,%d %dx%d target=%dx%d samples=%d error=0x%x", st.frame, sceneFbo, own.fbo, vx, vy, vw, vh, dw, dh, samples, error);
    if (error != 0) {
        own.failed = true;
        return;
    }
    own.valid = true;
    ++st.capOk;
}

bool measureScene(State& st, Kind kind, GLuint fbo, void* surface, Probe& pr) {
    int w = 0, h = 0, samples = 0;
    GLenum format = 0;
    if (fbo == 0) {
        if (!surface) return false;
        GLint red = 0, alpha = 0, depthBits = 0, stencilBits = 0, ms = 0;
        real.GetIntegerv(GL_SAMPLES, &ms);
        samples = ms;
        if (kind == kScreen) {
            real.GetFramebufferAttachmentParameteriv(GL_DRAW_FRAMEBUFFER, GL_BACK, GL_ATTACHMENT_RED_SIZE, &red);
            real.GetFramebufferAttachmentParameteriv(GL_DRAW_FRAMEBUFFER, GL_BACK, GL_ATTACHMENT_ALPHA_SIZE, &alpha);
            format = red == 8 ? (alpha > 0 ? GL_RGBA8 : GL_RGB8) : (red == 10 ? GL_RGB10_A2 : 0);
        } else {
            real.GetFramebufferAttachmentParameteriv(GL_DRAW_FRAMEBUFFER, GL_DEPTH, GL_FRAMEBUFFER_ATTACHMENT_DEPTH_SIZE, &depthBits);
            real.GetFramebufferAttachmentParameteriv(GL_DRAW_FRAMEBUFFER, GL_DEPTH, GL_FRAMEBUFFER_ATTACHMENT_STENCIL_SIZE, &stencilBits);
            if (depthBits >= 24) format = stencilBits > 0 ? GL_DEPTH24_STENCIL8 : GL_DEPTH_COMPONENT24;
            else if (depthBits >= 16) format = GL_DEPTH_COMPONENT16;
        }
        w = h = 16384;
    } else {
        Attach attach;
        bool attached = false;
        if (kind == kDepth) {
            // RenderDragon may attach a packed depth/stencil renderbuffer through
            // GL_DEPTH_STENCIL_ATTACHMENT rather than GL_DEPTH_ATTACHMENT.
            attached = currentAttachment(GL_DEPTH_ATTACHMENT, attach);
            if (!attached) attached = currentAttachment(GL_DEPTH_STENCIL_ATTACHMENT, attach);
        } else {
            attached = currentAttachment(GL_COLOR_ATTACHMENT0, attach);
        }
        if (!attached) return false;
        if (!queryAttachment(attach, w, h, format, samples)) return false;
        if (real.CheckFramebufferStatus(GL_DRAW_FRAMEBUFFER) != GL_FRAMEBUFFER_COMPLETE) return false;
    }
    if (real.GetError() != 0) return false;

    real.BindFramebuffer(GL_READ_FRAMEBUFFER, fbo);
    GLint readBuffer = 0;
    real.GetIntegerv(GL_READ_BUFFER, &readBuffer);
    if (real.GetError() != 0) return false;
    if (kind == kScreen && fbo == 0 && readBuffer != static_cast<GLint>(GL_BACK))
        return false;

    pr.width = w;
    pr.height = h;
    pr.samples = samples;
    pr.format = format;
    // Depth can be resolved from a multisampled renderbuffer into our
    // single-sample texture with BlitFramebuffer, provided the dimensions
    // match. finishCapture keeps depth at the source viewport size and uses
    // GL_NEAREST, satisfying the multisample resolve restrictions.
    (void)st;
    return kind == kDepth ? depthFormatOk(format) : screenFormatOk(format);
}

bool probeScene(State& st, Kind kind, GLuint fbo, void* surface) {
    Probe& pr = st.probe[kind];
    if (pr.known && pr.fbo == fbo && pr.surface == surface && pr.epoch == st.epoch && st.frame - pr.frame < kRevalidateFrames) return pr.ok;
    pr = Probe{};
    pr.known = true;
    pr.fbo = fbo;
    pr.surface = surface;
    pr.epoch = st.epoch;
    pr.frame = st.frame;
    pr.ok = measureScene(st, kind, fbo, surface, pr);
    while (real.GetError() != 0) {}
    return pr.ok;
}

void capture(State& st, Kind kind) {
    cur(st, kind).valid = false;
    while (real.GetError() != 0) {}

    Saved saved{};
    save(saved);
    const GLuint sceneFbo = static_cast<GLuint>(saved.drawFbo);
    void* surface = nullptr;
    if (sceneFbo == 0) surface = gGetCurrentSurface ? gGetCurrentSurface(kEglDraw) : reinterpret_cast<void*>(1);

    const int vx = saved.viewport[0], vy = saved.viewport[1], vw = saved.viewport[2], vh = saved.viewport[3];
    if (!probeScene(st, kind, sceneFbo, surface)) {
        if (kind == kDepth && st.depthDebugLogs++ < 80) { const Probe& p = st.probe[kind]; logf("DEPTH probe failed: frame=%u srcFbo=%u known=%d size=%dx%d samples=%d fmt=0x%x", st.frame, sceneFbo, p.known ? 1 : 0, p.width, p.height, p.samples, p.format); }
        restore(saved);
        skip(st, kind);
        return;
    }
    const Probe& pr = st.probe[kind];
    finishCapture(st, kind, saved, sceneFbo, vx, vy, vw, vh, pr.width, pr.height, pr.format, pr.samples, true);
}

struct Bind {
    int unit[kKinds] = {-1, -1};
    GLint prevTexture[kKinds] = {0, 0};
    GLint prevActive = 0;
    GLint current = 0;
    int shadowUnit = -1;
    GLint prevShadow = 0;
    int allUnit = -1, colorUnit = -1, prevScreenUnit = -1, prevDepthUnit = -1;
    GLint prevAll = 0, prevColor = 0, prevPrevScreen = 0, prevPrevDepth = 0;
    GLint program = 0;
    GLuint extraFbo = 0;         // framebuffer whose draw buffers were widened to {0, 1} for this draw
    GLint extraBufs[2] = {0, 0}; // the draw buffers to put back
    bool extraBlend = false;     // blending of attachment 1 was switched off for this draw
    int extraUnit = -1;
    GLint prevExtra = 0;
    int dataUnit = -1;
    GLint prevData = 0;
    int ptUnit = -1;
    GLint prevPt = 0;
};

GLint lookupUnit(GLuint program, Kind kind) {
    GLint unit = -1;
    const GLint loc = real.GetUniformLocation(program, kSamplerName[kind]);
    if (loc >= 0) {
        real.GetUniformiv(program, loc, &unit);
        if (unit < 0 || unit >= kTrackedUnits) unit = -1;
    }
    return unit;
}

GLint trackedActive(State& st) {
    if (!st.tr.bad && st.tr.active >= 0) return st.tr.active;
    GLint v = 0;
    real.GetIntegerv(GL_ACTIVE_TEXTURE, &v);
    const GLint unit = v - static_cast<GLint>(GL_TEXTURE0);
    if (!st.tr.bad) st.tr.active = unit;
    return unit;
}

GLint trackedTexture(State& st, GLint unit) {
    if (!st.tr.bad && st.tr.bound2d[unit] >= 0) return st.tr.bound2d[unit];
    const GLint active = trackedActive(st);
    real.ActiveTexture(GL_TEXTURE0 + unit);
    GLint v = 0;
    real.GetIntegerv(GL_TEXTURE_BINDING_2D, &v);
    real.ActiveTexture(GL_TEXTURE0 + active);
    if (!st.tr.bad) st.tr.bound2d[unit] = v;
    return v;
}

const Units* unitsFor(State& st, GLuint program) {
    if (st.lastUnits && st.lastProgram == program) return st.lastUnits;
    auto known = st.unitsOf.find(program);
    if (known == st.unitsOf.end()) {
        Units u;
        for (int k = 0; k < kKinds; ++k) u.unit[k] = lookupUnit(program, static_cast<Kind>(k));
        const GLint depthLoc = real.GetUniformLocation(program, kSamplerName[kDepth]);
        GLint depthValue = -1;
        if (depthLoc >= 0) real.GetUniformiv(program, depthLoc, &depthValue);
        if (u.unit[kDepth] >= 0 && st.depthFoundLogs++ < 40) logf("DEPTH found: frame=%u program=%u depthUnit=%d screenUnit=%d", st.frame, program, u.unit[kDepth], u.unit[kScreen]);
        if (u.unit[kScreen] >= 0 && st.depthCandidateLogs++ < 120) logf("DEPTH candidate: frame=%u program=%u screenUnit=%d depthLoc=%d depthUnit=%d", st.frame, program, u.unit[kScreen], depthLoc, depthValue);
        u.shadowPassLoc = real.GetUniformLocation(program, "ShadowPass");
        u.shadowResLoc = real.GetUniformLocation(program, "ShadowRes");
        const GLint sloc = real.GetUniformLocation(program, "s_ShadowMap");
        if (sloc >= 0) {
            GLint unit = -1;
            real.GetUniformiv(program, sloc, &unit);
            if (unit >= 0 && unit < kTrackedUnits) u.shadowSampler = unit;
        }
        u.transPassLoc = real.GetUniformLocation(program, "ShadowTransparentPass");
        auto samplerUnit = [&](const char* name) {
            const GLint loc = real.GetUniformLocation(program, name);
            GLint unit = -1;
            if (loc >= 0) real.GetUniformiv(program, loc, &unit);
            return (unit >= 0 && unit < kTrackedUnits) ? unit : -1;
        };
        u.allSampler = samplerUnit("s_ShadowAll");
        u.colorSampler = samplerUnit("s_ShadowColor");
        u.prevSampler = samplerUnit("s_PrevScreenBuffer");
        u.prevDepthSampler = samplerUnit("s_PrevSceneDepthBuffer");
        u.extraSampler = samplerUnit("s_ExtraBuffer");
        u.dataSampler = samplerUnit("s_PrevDataBuffer");
        u.dataPassLoc = real.GetUniformLocation(program, "DataPass");
        {
            static const char* const names[4] = {"PointLight0", "PointLight1", "PointLight2", "PointLight3"};
            for (int i = 0; i < 4; ++i) u.lightLoc[i] = real.GetUniformLocation(program, names[i]);
            u.ptPassLoc = real.GetUniformLocation(program, "PointShadowPass");
            u.ptSampler = samplerUnit("s_PointShadow");
            u.camLoc = real.GetUniformLocation(program, "CameraPosition");
            if (u.dataPassLoc >= 0 || u.lightLoc[0] >= 0 || u.ptPassLoc >= 0) {
                u.projLoc = real.GetUniformLocation(program, "u_proj");
                if (u.projLoc < 0) u.projLoc = real.GetUniformLocation(program, "u_proj[0]");
                u.viewLoc = real.GetUniformLocation(program, "u_view");
                if (u.viewLoc < 0) u.viewLoc = real.GetUniformLocation(program, "u_view[0]");
            }
            if (u.lightLoc[0] >= 0 || u.ptPassLoc >= 0 || u.ptSampler >= 0) {
                st.pl.wanted = true;
                logf("POINT program=%u PointLight0=%d PointShadowPass=%d s_PointShadow unit=%d CameraPosition=%d DataPass=%d proj=%d view=%d", program, u.lightLoc[0], u.ptPassLoc, u.ptSampler, u.camLoc, u.dataPassLoc, u.projLoc, u.viewLoc);
            }
        }
        if (u.dataPassLoc >= 0) logf("DATA program=%u DataPass loc=%d s_PrevDataBuffer unit=%d", program, u.dataPassLoc, u.dataSampler);
        {
            GLint outputs = 0;
            if (real.GetProgramInterfaceiv) real.GetProgramInterfaceiv(program, GL_PROGRAM_OUTPUT, GL_ACTIVE_RESOURCES, &outputs);
            const bool marker = real.GetUniformLocation(program, "ExtraTarget") >= 0;
            u.extraWrites = outputs >= 2 || marker;
            if (u.extraWrites) logf("EXTRA program=%u outputs=%d marker=%d", program, outputs, marker ? 1 : 0);
        }
        u.prevVPLoc = real.GetUniformLocation(program, "PrevViewProj");
        if (u.prevVPLoc < 0) u.prevVPLoc = real.GetUniformLocation(program, "PrevViewProj[0]");
        u.curVPLoc = real.GetUniformLocation(program, "u_viewProj");
        if (u.curVPLoc < 0) u.curVPLoc = real.GetUniformLocation(program, "u_viewProj[0]");
        if (u.prevVPLoc >= 0 && u.curVPLoc < 0 && real.GetProgramiv && real.GetActiveUniform) {
            // diagnostics + fallback: look for any mat4 uniform that looks like the camera matrix
            GLint count = 0, maxLen = 0;
            real.GetProgramiv(program, 0x8B86, &count);
            real.GetProgramiv(program, 0x8B87, &maxLen);
            if (maxLen > 0 && maxLen < 128) {
                char name[128];
                for (GLint i = 0; i < count && i < 200; ++i) {
                    GLsizei len = 0; GLint size = 0; GLenum type = 0;
                    real.GetActiveUniform(program, static_cast<GLuint>(i), sizeof(name), &len, &size, &type, name);
                    if (type != 0x8B5C) continue;
                    logf("PrevViewProj program=%u: mat4 uniform '%s' (size %d)", program, name, size);
                    const bool vp = std::strstr(name, "iewProj") != nullptr && std::strstr(name, "revViewProj") == nullptr && std::strstr(name, "odel") == nullptr;
                    if (vp && u.curVPLoc < 0) u.curVPLoc = real.GetUniformLocation(program, name);
                }
            }
        }
        logf("PrevViewProj program=%u prev loc=%d u_viewProj loc=%d", program, u.prevVPLoc, u.curVPLoc);
        if (u.prevVPLoc >= 0 && u.curVPLoc < 0) {
            u.projLoc = real.GetUniformLocation(program, "u_proj");
            if (u.projLoc < 0) u.projLoc = real.GetUniformLocation(program, "u_proj[0]");
            u.viewLoc = real.GetUniformLocation(program, "u_view");
            if (u.viewLoc < 0) u.viewLoc = real.GetUniformLocation(program, "u_view[0]");
            logf("PrevViewProj program=%u no u_viewProj: u_proj loc=%d u_view loc=%d", program, u.projLoc, u.viewLoc);
        }
        if (u.curVPLoc < 0 && !(u.projLoc >= 0 && u.viewLoc >= 0)) u.prevVPLoc = -1;   // cannot learn the camera matrix from this program: leave PrevViewProj alone
        u.cullLoc = real.GetUniformLocation(program, "ShadowCull");
        u.timeLoc = real.GetUniformLocation(program, "GameTimeOfDay");
        u.modelLoc = real.GetUniformLocation(program, "u_model");
        if (u.modelLoc < 0) u.modelLoc = real.GetUniformLocation(program, "u_model[0]");
        if ((u.cullLoc < 0 || u.timeLoc < 0) && u.ptPassLoc < 0) u.modelLoc = -1;   // neither a culling nor a point light program: never query the model matrix
        known = st.unitsOf.emplace(program, u).first;
    }
    st.lastProgram = program;
    st.lastUnits = &known->second;
    return st.lastUnits;
}

// Opt-in second render target: attaches a screen-sized RGBA8 texture to the game's main framebuffer as COLOR_ATTACHMENT1 and widens the
// draw buffers to {0, 1} around draws of programs that write a second fragment output. Anything unexpected switches the feature off.
bool setupExtra(State& st, Bind& bind) {
    ExtraTarget& ex = st.extra;
    if (ex.failed) return false;
    auto fail = [&](const char* why) {
        ex.failed = true;
        logf("EXTRA disabled: %s", why);
        return false;
    };
    if (!real.DrawBuffers || !real.ClearBufferfv) return fail("glDrawBuffers / glClearBufferfv missing");
    GLint fbo = 0;
    real.GetIntegerv(GL_DRAW_FRAMEBUFFER_BINDING, &fbo);
    if (fbo == 0 || static_cast<GLuint>(fbo) == ex.own.fbo) return false;

    GLint type1 = 0, name1 = 0;
    real.GetFramebufferAttachmentParameteriv(GL_DRAW_FRAMEBUFFER, GL_COLOR_ATTACHMENT1, GL_FRAMEBUFFER_ATTACHMENT_OBJECT_TYPE, &type1);
    if (type1 != 0) {
        real.GetFramebufferAttachmentParameteriv(GL_DRAW_FRAMEBUFFER, GL_COLOR_ATTACHMENT1, GL_FRAMEBUFFER_ATTACHMENT_OBJECT_NAME, &name1);
        if (!(type1 == static_cast<GLint>(GL_TEXTURE) && static_cast<GLuint>(name1) == ex.attachedTex)) return false;   // the game uses attachment 1 itself
    }

    bool attach = static_cast<GLuint>(fbo) != ex.fbo || type1 == 0;
    if (type1 != 0 && ex.attachedTex != ex.own.tex) attach = true;
    if (attach || ex.checkedFrame == 0xFFFFFFFFu || st.frame - ex.checkedFrame >= kRevalidateFrames) {
        Saved saved{};
        save(saved);
        Attach a;
        int w = 0, h = 0, samples = 0;
        GLenum fmt = 0;
        const bool ok = currentAttachment(GL_COLOR_ATTACHMENT0, a) && queryAttachment(a, w, h, fmt, samples);
        bool made = false;
        if (ok && samples == 0) {
            const bool had = ex.own.tex && ex.own.width == w && ex.own.height == h;
            made = ensureTexture(ex.own, kScreen, w, h, GL_RGBA8);
            if (made && !had) attach = true;
        }
        restore(saved);
        if (!ok) return false;
        if (samples > 0) return fail("the main framebuffer is multisampled");
        if (!made) return fail("could not create the extra texture");
        ex.checkedFrame = st.frame;
    }
    if (attach) {
        real.FramebufferTexture2D(GL_DRAW_FRAMEBUFFER, GL_COLOR_ATTACHMENT1, GL_TEXTURE_2D, ex.own.tex, 0);
        const GLenum status = real.CheckFramebufferStatus(GL_DRAW_FRAMEBUFFER);
        if (status != GL_FRAMEBUFFER_COMPLETE) {
            real.FramebufferTexture2D(GL_DRAW_FRAMEBUFFER, GL_COLOR_ATTACHMENT1, GL_TEXTURE_2D, 0, 0);
            logf("EXTRA status=0x%x with the extra attachment", status);
            return fail("the framebuffer is incomplete with the extra attachment");
        }
        ex.fbo = static_cast<GLuint>(fbo);
        ex.attachedTex = ex.own.tex;
        ex.own.valid = true;
        logf("EXTRA attached: fbo=%d tex=%u size=%dx%d", fbo, ex.own.tex, ex.own.width, ex.own.height);
    }

    if (ex.clearedFrame != st.frame) {
        ex.clearedFrame = st.frame;
        Saved saved{};
        save(saved);
        GLboolean mask[4] = {1, 1, 1, 1};
        real.GetBooleanv(GL_COLOR_WRITEMASK, mask);
        real.Disable(GL_SCISSOR_TEST);
        real.Disable(GL_RASTERIZER_DISCARD);
        real.ColorMask(1, 1, 1, 1);
        real.BindFramebuffer(GL_DRAW_FRAMEBUFFER, ex.own.fbo);
        const float zero[4] = {0.0f, 0.0f, 0.0f, 0.0f};
        real.ClearBufferfv(GL_COLOR, 0, zero);
        real.ColorMask(mask[0], mask[1], mask[2], mask[3]);
        restore(saved);
    }

    GLint b0 = 0, b1 = 0;
    real.GetIntegerv(GL_DRAW_BUFFER0, &b0);
    real.GetIntegerv(GL_DRAW_BUFFER1, &b1);
    const GLenum both[2] = {GL_COLOR_ATTACHMENT0, GL_COLOR_ATTACHMENT1};
    real.DrawBuffers(2, both);
    bind.extraFbo = static_cast<GLuint>(fbo);
    bind.extraBufs[0] = b0;
    bind.extraBufs[1] = b1;
    if (real.IsEnabledi && real.Disablei && real.Enablei) {
        if (real.IsEnabledi(GL_BLEND, 1)) {
            real.Disablei(GL_BLEND, 1);
            bind.extraBlend = true;
        }
    } else if (!ex.blendWarned) {
        ex.blendWarned = true;
        logf("EXTRA warning: per-attachment blend control is missing; translucent draws will blend into the extra target");
    }
    return true;
}

void plUniforms(State& st, GLuint program, const Units* units);

Bind bindBuffers(State& st, GLint program) {
    Bind bind;
    if (program <= 0) return bind;

    const Units* units = unitsFor(st, static_cast<GLuint>(program));
    if (units->unit[0] < 0 && units->unit[1] < 0 && units->shadowSampler < 0 && units->allSampler < 0 && units->colorSampler < 0 && units->prevSampler < 0 && units->prevDepthSampler < 0 && units->prevVPLoc < 0 && units->extraSampler < 0 && units->dataSampler < 0 && units->dataPassLoc < 0 && units->lightLoc[0] < 0 && units->ptSampler < 0 && !units->extraWrites) return bind;

    if (units->extraWrites) setupExtra(st, bind);
    plUniforms(st, static_cast<GLuint>(program), units);

    bool havePrevActive = false;
    for (int k = 0; k < kKinds; ++k) {
        const GLint unit = units->unit[k];
        if (unit < 0) continue;
        const int si = slotFor(st, static_cast<Kind>(k), program);
        CopySlot& sl = st.slot[k][si];
        Own& own = sl.own;
        st.curSlot[k] = si;
        if (k == kDepth && st.frame % 120 == 0) logf("DEPTH bind: frame=%u program=%d samplerUnit=%d tex=%u valid=%d failed=%d", st.frame, program, unit, own.tex, own.valid ? 1 : 0, own.failed ? 1 : 0);

        if (!own.failed) {
            const bool fresh = sl.copyFrame != st.frame;
            if (fresh) sl.copiesThisFrame = 0;
            const unsigned long long other = st.draws - sl.drawsAtCopy - 1 - sl.kindDraws;
            const auto now = std::chrono::steady_clock::now();
            const bool gapOk = now - sl.lastCopyAt >= std::chrono::milliseconds(kMinCopyGapMs);
            const bool changed = !fresh && other > 0 && (sl.copiesThisFrame < kMaxCopiesPerFrame || gapOk);
            if (fresh || changed) {
                if (changed) ++st.recaptures;
                sl.lastCopyAt = now;
                sl.copyFrame = st.frame;
                sl.drawsAtCopy = st.draws;
                sl.kindDraws = 0;
                ++sl.copiesThisFrame;
                capture(st, static_cast<Kind>(k));
                st.lastCaptureSlot[k] = si;
                st.regular[k] = true;
            } else {
                ++sl.kindDraws;
            }
        }
        const bool haveOwn = !own.failed && own.valid && own.tex;
        if (!haveOwn) ++st.fbUsed;
        const GLuint source = haveOwn ? own.tex : fallbackTexture(st, static_cast<Kind>(k));
        if (!source) continue;

        if (!havePrevActive) {
            bind.prevActive = bind.current = trackedActive(st);
            havePrevActive = true;
        }
        bind.prevTexture[k] = trackedTexture(st, unit);
        if (bind.current != unit) {
            real.ActiveTexture(GL_TEXTURE0 + unit);
            bind.current = unit;
        }
        real.BindTexture(GL_TEXTURE_2D, source);
        bind.unit[k] = unit;
    }

    // shadow maps: last frame's finished maps; until they exist a white texture reads as depth 1.0 (= lit, uncoloured)
    auto bindExtra = [&](GLint unit, GLuint wanted, int& unitOut, GLint& prevOut, bool black = false) {
        if (unit < 0) return;
        const GLuint source = wanted ? wanted : (black ? blackTexture(st) : fallbackTexture(st, kDepth));
        if (!source) return;
        if (!havePrevActive) {
            bind.prevActive = bind.current = trackedActive(st);
            havePrevActive = true;
        }
        prevOut = trackedTexture(st, unit);
        if (bind.current != unit) {
            real.ActiveTexture(GL_TEXTURE0 + unit);
            bind.current = unit;
        }
        real.BindTexture(GL_TEXTURE_2D, source);
        unitOut = unit;
    };
    const int rd = st.sh.write ^ 1;
    const bool customShadow = units->customShadow();   // never replace Minecraft's native s_ShadowMap
    bindExtra(customShadow ? units->shadowSampler : -1, st.sh.readValid ? st.sh.tex[rd] : 0, bind.shadowUnit, bind.prevShadow);
    // Without transparent casters in that frame the all-casters depth IS the opaque depth, so hand out the opaque map
    // (a white texture here would read as "nothing in the way" and wipe out every opaque shadow). Colour: white.
    const bool allOk = st.sh.readValid && st.sh.allReadValid;
    bindExtra(customShadow ? units->allSampler : -1, allOk ? st.sh.allTex[rd] : (st.sh.readValid ? st.sh.tex[rd] : 0), bind.allUnit, bind.prevAll);
    bindExtra(customShadow ? units->colorSampler : -1, allOk ? st.sh.colorTex[rd] : 0, bind.colorUnit, bind.prevColor);
    // the ScreenBuffer texture still holds last frame's copy until this frame's first capture overwrites it
    static const Own none{};
    const Own& scr = st.prevSlot[kScreen] >= 0 ? st.slot[kScreen][st.prevSlot[kScreen]].own : none;
    const bool prevOk = !scr.failed && scr.valid && scr.tex;
    if (units->prevSampler >= 0) st.lateNeed[kScreen] = st.frame + 1;
    if (units->prevDepthSampler >= 0) st.lateNeed[kDepth] = st.frame + 1;
    bindExtra(units->prevSampler, prevOk ? scr.tex : 0, bind.prevScreenUnit, bind.prevPrevScreen);
    const Own& dep = st.prevSlot[kDepth] >= 0 ? st.slot[kDepth][st.prevSlot[kDepth]].own : none;
    const bool prevDepthOk = !dep.failed && dep.valid && dep.tex;
    bindExtra(units->prevDepthSampler, prevDepthOk ? dep.tex : 0, bind.prevDepthUnit, bind.prevPrevDepth);
    bindExtra(units->ptSampler, (st.pl.readValid && !st.pl.failed) ? st.pl.tex[st.pl.write ^ 1] : 0, bind.ptUnit, bind.prevPt);
    bindExtra(units->dataSampler, (st.data.readValid && !st.data.failed) ? st.data.tex[st.data.write ^ 1] : 0, bind.dataUnit, bind.prevData, true);
    if (!units->extraWrites) bindExtra(units->extraSampler, (!st.extra.failed && st.extra.own.valid) ? st.extra.own.tex : 0, bind.extraUnit, bind.prevExtra);
    if (units->prevVPLoc >= 0 && real.UniformMatrix4fv) {
        if (st.vpFrame != st.frame) {
            st.vpFrame = st.frame;
            if (units->curVPLoc >= 0) {
                real.GetUniformfv(static_cast<GLuint>(program), units->curVPLoc, st.curVP);
            } else {
                float P[16], V[16];
                real.GetUniformfv(static_cast<GLuint>(program), units->projLoc, P);
                real.GetUniformfv(static_cast<GLuint>(program), units->viewLoc, V);
                for (int c = 0; c < 4; ++c)
                    for (int r = 0; r < 4; ++r) {
                        float sum = 0.0f;
                        for (int k = 0; k < 4; ++k) sum += P[k * 4 + r] * V[c * 4 + k];
                        st.curVP[c * 4 + r] = sum;
                    }
            }
            st.haveCurVP = true;
        }
        real.UniformMatrix4fv(units->prevVPLoc, 1, 0, st.havePrevVP ? st.prevVP : st.curVP);
        if (units->vpLogs < 3) {
            ++units->vpLogs;
            const float* m = st.havePrevVP ? st.prevVP : st.curVP;
            logf("PrevViewProj set: program=%d frame=%u prev=%d m00=%.3f m11=%.3f m22=%.3f m23=%.3f m32=%.3f cur00=%.3f", program, st.frame, st.havePrevVP ? 1 : 0, m[0], m[5], m[10], m[11], m[14], st.curVP[0]);
        }
    }
    return bind;
}

void unbindBuffers(const Bind& bind) {
    if (bind.unit[kScreen] < 0 && bind.unit[kDepth] < 0 && bind.shadowUnit < 0 && bind.allUnit < 0 && bind.colorUnit < 0 && bind.prevScreenUnit < 0 && bind.prevDepthUnit < 0 && bind.extraUnit < 0 && bind.dataUnit < 0 && bind.ptUnit < 0 && !bind.extraFbo) return;
    GLint current = bind.current;
    auto restoreUnit = [&](int unit, GLint previous) {
        if (unit < 0) return;
        if (current != unit) {
            real.ActiveTexture(GL_TEXTURE0 + unit);
            current = unit;
        }
        real.BindTexture(GL_TEXTURE_2D, static_cast<GLuint>(previous));
    };
    restoreUnit(bind.ptUnit, bind.prevPt);
    restoreUnit(bind.dataUnit, bind.prevData);
    restoreUnit(bind.extraUnit, bind.prevExtra);
    restoreUnit(bind.prevDepthUnit, bind.prevPrevDepth);
    restoreUnit(bind.prevScreenUnit, bind.prevPrevScreen);
    restoreUnit(bind.colorUnit, bind.prevColor);
    restoreUnit(bind.allUnit, bind.prevAll);
    restoreUnit(bind.shadowUnit, bind.prevShadow);
    for (int k = kKinds - 1; k >= 0; --k) {
        if (bind.unit[k] < 0) continue;
        if (current != bind.unit[k]) {
            real.ActiveTexture(GL_TEXTURE0 + bind.unit[k]);
            current = bind.unit[k];
        }
        real.BindTexture(GL_TEXTURE_2D, static_cast<GLuint>(bind.prevTexture[k]));
    }
    if (current != bind.prevActive) real.ActiveTexture(GL_TEXTURE0 + bind.prevActive);
    if (bind.extraFbo) {
        GLint fbo = 0;
        real.GetIntegerv(GL_DRAW_FRAMEBUFFER_BINDING, &fbo);
        if (static_cast<GLuint>(fbo) == bind.extraFbo) {
            const GLenum back[2] = {static_cast<GLenum>(bind.extraBufs[0]), static_cast<GLenum>(bind.extraBufs[1])};
            real.DrawBuffers(bind.extraBufs[1] == 0 || bind.extraBufs[1] == static_cast<GLint>(GL_NONE) ? 1 : 2, back);
            if (bind.extraBlend && real.Enablei) real.Enablei(GL_BLEND, 1);
        }
    }
}


// Deletes the shadow maps so ensureShadow() can recreate them at another resolution.
void releaseShadow(State& st) {
    Shadow& sh = st.sh;
    for (int i = 0; i < 2; ++i) {
        if (sh.fbo[i]) real.DeleteFramebuffers(1, &sh.fbo[i]);
        if (sh.tex[i]) real.DeleteTextures(1, &sh.tex[i]);
        if (sh.allFbo[i]) real.DeleteFramebuffers(1, &sh.allFbo[i]);
        if (sh.allTex[i]) real.DeleteTextures(1, &sh.allTex[i]);
        if (sh.colorTex[i]) real.DeleteTextures(1, &sh.colorTex[i]);
    }
    const unsigned frame = sh.sizeFrame;
    const int wantedSize = sh.wantedSize;
    const GLenum wantedFormat = sh.wantedFormat;
    const unsigned logFrame = sh.logFrame, logCount = sh.logCount;
    sh = Shadow{};
    sh.logFrame = logFrame;
    sh.logCount = logCount;
    sh.sizeFrame = frame;
    sh.wantedSize = wantedSize;
    sh.wantedFormat = wantedFormat;
}

// Resolution and depth format requested by the material (ShadowRes.x / .y), read at most once per frame.
void wantedShadowRes(GLuint program, const Units* units, int& size, GLenum& format) {
    float v[4] = {0.0f, 0.0f, 0.0f, 0.0f};   // x = size, y = depth bits
    if (units->shadowResLoc >= 0 && real.GetUniformfv) real.GetUniformfv(program, units->shadowResLoc, v);
    size = kShadowSize;   // unset / zero: default
    if (v[0] >= 1.0f) size = std::clamp(static_cast<int>(v[0] + 0.5f), kShadowSizeMin, kShadowSizeMax);
    // 16 bit (default) halves the memory and bandwidth (good on tile based GPUs); 24 bit for more precision, 32 bit float for very long shadow ranges
    format = v[1] > 28.0f ? GL_DEPTH_COMPONENT32F : (v[1] >= 20.0f ? GL_DEPTH_COMPONENT24 : kShadowFormat);
}

// Creates the two depth textures + framebuffers once per context (and again when the resolution changes).
bool ensureShadow(State& st, int size) {
    Shadow& sh = st.sh;
    if (sh.created) return true;
    if (sh.failed) return false;
    sh.size = size;
    sh.format = sh.wantedFormat;
    Saved saved{};
    save(saved);
    while (real.GetError() != 0) {}
    bool ok = true;
    for (int i = 0; i < 2 && ok; ++i) {
        real.GenTextures(1, &sh.tex[i]);
        real.ActiveTexture(GL_TEXTURE0 + kScratchUnit);
        real.BindTexture(GL_TEXTURE_2D, sh.tex[i]);
        real.TexStorage2D(GL_TEXTURE_2D, 1, sh.format, size * 3, size);
        real.TexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_NEAREST);
        real.TexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_NEAREST);
        real.TexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
        real.TexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
        real.TexParameteri(GL_TEXTURE_2D, GL_TEXTURE_COMPARE_MODE, GL_NONE);
        real.GenFramebuffers(1, &sh.fbo[i]);
        real.BindFramebuffer(GL_DRAW_FRAMEBUFFER, sh.fbo[i]);
        real.FramebufferTexture2D(GL_DRAW_FRAMEBUFFER, GL_DEPTH_ATTACHMENT, GL_TEXTURE_2D, sh.tex[i], 0);
        const GLenum none = GL_NONE;   // depth-only: no colour output
        real.DrawBuffers(1, &none);
        ok = real.CheckFramebufferStatus(GL_DRAW_FRAMEBUFFER) == GL_FRAMEBUFFER_COMPLETE;
    }
    restore(saved);
    if (real.GetError() != 0) ok = false;
    while (real.GetError() != 0) {}
    if (!ok) {
        sh.failed = true;
        return false;
    }
    sh.created = true;
    return true;
}

// Creates the all-casters map (depth + colour, twice) the first time a transparent caster is drawn.
// On failure only the coloured shadows are lost, the opaque map keeps working.
bool ensureAllCasters(State& st) {
    Shadow& sh = st.sh;
    if (sh.allCreated) return true;
    if (sh.allFailed) return false;
    Saved saved{};
    save(saved);
    while (real.GetError() != 0) {}
    bool ok = true;
    for (int i = 0; i < 2 && ok; ++i) {
        auto makeTexture = [&](GLuint& tex, GLenum format) {
            real.GenTextures(1, &tex);
            real.ActiveTexture(GL_TEXTURE0 + kScratchUnit);
            real.BindTexture(GL_TEXTURE_2D, tex);
            real.TexStorage2D(GL_TEXTURE_2D, 1, format, sh.size * 3, sh.size);
            real.TexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_NEAREST);
            real.TexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_NEAREST);
            real.TexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
            real.TexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
            real.TexParameteri(GL_TEXTURE_2D, GL_TEXTURE_COMPARE_MODE, GL_NONE);
        };
        makeTexture(sh.allTex[i], sh.format);
        makeTexture(sh.colorTex[i], GL_RGBA8);
        real.GenFramebuffers(1, &sh.allFbo[i]);
        real.BindFramebuffer(GL_DRAW_FRAMEBUFFER, sh.allFbo[i]);
        real.FramebufferTexture2D(GL_DRAW_FRAMEBUFFER, GL_DEPTH_ATTACHMENT, GL_TEXTURE_2D, sh.allTex[i], 0);
        real.FramebufferTexture2D(GL_DRAW_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, sh.colorTex[i], 0);
        const GLenum buffer = GL_COLOR_ATTACHMENT0;
        real.DrawBuffers(1, &buffer);
        ok = real.CheckFramebufferStatus(GL_DRAW_FRAMEBUFFER) == GL_FRAMEBUFFER_COMPLETE;
    }
    restore(saved);
    if (real.GetError() != 0) ok = false;
    while (real.GetError() != 0) {}
    if (!ok) {
        for (int i = 0; i < 2; ++i) {
            if (sh.allFbo[i]) real.DeleteFramebuffers(1, &sh.allFbo[i]);
            if (sh.allTex[i]) real.DeleteTextures(1, &sh.allTex[i]);
            if (sh.colorTex[i]) real.DeleteTextures(1, &sh.colorTex[i]);
            sh.allFbo[i] = sh.allTex[i] = sh.colorTex[i] = 0;
        }
        sh.allFailed = true;
        return false;
    }
    sh.allCreated = true;
    return true;
}

// Shadow-pass culling (the same idea as OptiFine's ShadowFrustum / applyFrustumShadow): a chunk draw whose box lies
// completely outside the shadow map cannot put a single pixel into it, so the second draw is skipped. The hardware
// would clip all of its triangles anyway, but only after the vertex shader ran for every vertex of the chunk.
// Opt-in per material through the uniform ShadowCull (vec4): x = map radius in blocks (also used by the shader),
// y = depth range, z = 1 to enable culling for this program (terrain only, entities have no known bounds).
// The chunk position comes from the u_model translation, which is relative to the camera like the caster maths.
// Anything unexpected (no uniform, instanced draw, matrix that is not a plain translation) -> not culled.
bool cullsOutsideMap(State& st, GLuint program, const Units* units, bool instanced) {
    if (instanced || units->modelLoc < 0) return false;
    Units::Cull& c = units->cull;
    if (c.frame != st.frame) {
        c.frame = st.frame;
        float p[4] = {0.0f, 0.0f, 0.0f, 0.0f}, t[4] = {0.0f, 0.0f, 0.0f, 0.0f};
        real.GetUniformfv(program, units->cullLoc, p);
        real.GetUniformfv(program, units->timeLoc, t);
        c.on = p[2] > 0.5f && p[0] > 1.0f;
        c.radius = p[0];
        // Same circle as sunDirection() in the shader, but without its stepping: the sun is at most one step (half a degree
        // by default, SHADOW_SUN_STEP) away from this, and the margin below covers up to about 5 degrees.
        const float turns = t[0] - std::floor(t[0]);
        const float a = 6.28318530718f * turns;
        c.lx = -std::sin(a);
        c.ly = std::cos(a);
        if (!(c.ly > 0.0f)) { c.lx = -c.lx; c.ly = -c.ly; }
        c.limit = p[0] * 1.5f + 32.0f;
    }
    if (!c.on) return false;
    float m[16];
    real.GetUniformfv(program, units->modelLoc, m);
    // chunk draws use a plain translation (unit scale, no rotation); the translation is either in elements 12-14 or 3,7,11
    // depending on the matrix layout, the other three are zero
    const float eps = 0.01f;
    if (std::fabs(m[0] - 1.0f) > eps || std::fabs(m[5] - 1.0f) > eps || std::fabs(m[10] - 1.0f) > eps) return false;
    const bool zeroA = std::fabs(m[3]) < eps && std::fabs(m[7]) < eps && std::fabs(m[11]) < eps;
    const bool zeroB = std::fabs(m[12]) < eps && std::fabs(m[13]) < eps && std::fabs(m[14]) < eps;
    float x, y, z;
    if (zeroA) { x = m[12]; y = m[13]; z = m[14]; }
    else if (zeroB) { x = m[3]; y = m[7]; z = m[11]; }
    else return false;
    constexpr float kHalf = 32.0f;
    const float cx = z + 8.0f;                              // light space "right" = (0, 0, 1)
    const float cy = (x + 8.0f) * c.ly - (y + 8.0f) * c.lx; // light space "up" = (ly, -lx, 0)
    const float ey = kHalf * (std::fabs(c.lx) + std::fabs(c.ly));
    return std::fabs(cx) > c.limit + kHalf || std::fabs(cy) > c.limit + ey;
}

// Called right after a real draw: if the current program is a shadow caster, repeat the exact same draw
// into the shadow maps with the caster's pass uniform = 1. All other GL state (VAO, buffers, textures, uniforms) is the
// one the game just used, so nothing has to be recorded. Everything we touch is restored afterwards.
//   opaque caster      ("ShadowPass")            -> opaque depth map; also the all-casters map if that one is already running this frame
//   transparent caster ("ShadowTransparentPass") -> all-casters map only (depth test against the opaque depth copied into it)
bool ensureData(DataTarget& dt, int w, int h) {
    if (dt.created && dt.w == w && dt.h == h) return true;
    if (dt.failed) return false;
    Saved saved{};
    save(saved);
    while (real.GetError() != 0) {}
    if (dt.created) {
        for (int i = 0; i < 2; ++i) {
            if (dt.fbo[i]) real.DeleteFramebuffers(1, &dt.fbo[i]);
            if (dt.tex[i]) real.DeleteTextures(1, &dt.tex[i]);
        }
        if (dt.depth) real.DeleteTextures(1, &dt.depth);
        dt = DataTarget{};
    }
    auto texture = [&](GLuint& t, GLenum format, GLint filter) {
        real.GenTextures(1, &t);
        real.ActiveTexture(GL_TEXTURE0 + kScratchUnit);
        real.BindTexture(GL_TEXTURE_2D, t);
        real.TexStorage2D(GL_TEXTURE_2D, 1, format, w, h);
        real.TexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, filter);
        real.TexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, filter);
        real.TexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
        real.TexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
    };
    bool ok = true;
    texture(dt.depth, GL_DEPTH_COMPONENT24, GL_NEAREST);
    real.TexParameteri(GL_TEXTURE_2D, GL_TEXTURE_COMPARE_MODE, GL_NONE);
    for (int i = 0; i < 2 && ok; ++i) {
        texture(dt.tex[i], GL_RGBA8, GL_LINEAR);
        real.GenFramebuffers(1, &dt.fbo[i]);
        real.BindFramebuffer(GL_DRAW_FRAMEBUFFER, dt.fbo[i]);
        real.FramebufferTexture2D(GL_DRAW_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, dt.tex[i], 0);
        real.FramebufferTexture2D(GL_DRAW_FRAMEBUFFER, GL_DEPTH_ATTACHMENT, GL_TEXTURE_2D, dt.depth, 0);
        const GLenum buf = GL_COLOR_ATTACHMENT0;
        real.DrawBuffers(1, &buf);
        ok = real.CheckFramebufferStatus(GL_DRAW_FRAMEBUFFER) == GL_FRAMEBUFFER_COMPLETE;
    }
    restore(saved);
    if (real.GetError() != 0) ok = false;
    while (real.GetError() != 0) {}
    dt.w = w;
    dt.h = h;
    if (!ok) {
        dt.failed = true;
        logf("DATA target %dx%d could not be created, DataPass is off", w, h);
        return false;
    }
    dt.created = true;
    logf("DATA target created: %dx%d tex=%u,%u depth=%u", w, h, dt.tex[0], dt.tex[1], dt.depth);
    return true;
}

// DataPass: redraws the draw (same geometry, DataPass = 1 so the fragment shader writes its own data) into the half resolution
// data target. Opaque draws on the default framebuffer only; blending is off there. The finished target is what s_PrevDataBuffer shows next frame.
template <class Redraw>
void castInto(const Bind& bind, Redraw&& redraw, DataTarget& dt, int div, float mode, bool scan) {
    if (bind.program <= 0) return;
    State& st = state();
    const Units* units = unitsFor(st, static_cast<GLuint>(bind.program));
    if (units->dataPassLoc < 0) return;
    if (dt.failed || !real.ClearDepthf) return;
    GLint drawFbo = 0, viewport[4] = {0, 0, 0, 0};
    real.GetIntegerv(GL_DRAW_FRAMEBUFFER_BINDING, &drawFbo);
    if (drawFbo != 0) return;
    real.GetIntegerv(GL_VIEWPORT, viewport);
    if (viewport[2] < 64 || viewport[3] < 64) return;
    const int w = (viewport[0] + viewport[2] + div - 1) / div, h = (viewport[1] + viewport[3] + div - 1) / div;
    if (!ensureData(dt, w, h)) return;
    if (scan && !st.pl.scanDrawn) {
        PointLights& pl = st.pl;
        pl.scanDrawn = true;
        pl.scanW = w;
        pl.scanH = h;
        pl.scanMat = units->projLoc >= 0 && units->viewLoc >= 0;
        if (pl.scanMat) {
            real.GetUniformfv(static_cast<GLuint>(bind.program), units->projLoc, pl.scanP);
            real.GetUniformfv(static_cast<GLuint>(bind.program), units->viewLoc, pl.scanV);
        }
        float c[4] = {0.0f, 0.0f, 0.0f, 0.0f};
        if (units->camLoc >= 0) {
            real.GetUniformfv(static_cast<GLuint>(bind.program), units->camLoc, c);
            pl.camOk = true;
        }
        pl.scanCam[0] = c[0]; pl.scanCam[1] = c[1]; pl.scanCam[2] = c[2];
    }
    ++dt.casts;
    if (dt.logs < 4 && dt.casts == 1) {
        ++dt.logs;
        logf("DATA frame=%u program=%d viewport=%d,%d %dx%d target=%dx%d", st.frame, bind.program, viewport[0], viewport[1], viewport[2], viewport[3], w, h);
    }

    const GLboolean scissor = real.IsEnabled(GL_SCISSOR_TEST), discard = real.IsEnabled(GL_RASTERIZER_DISCARD), blend = real.IsEnabled(GL_BLEND);
    GLint scissorBox[4] = {0, 0, 0, 0};
    if (scissor && real.Scissor) real.GetIntegerv(GL_SCISSOR_BOX, scissorBox);
    GLboolean colorMask[4] = {1, 1, 1, 1};
    real.GetBooleanv(GL_COLOR_WRITEMASK, colorMask);

    if (discard) real.Disable(GL_RASTERIZER_DISCARD);
    if (blend) real.Disable(GL_BLEND);
    real.ColorMask(1, 1, 1, 1);
    real.BindFramebuffer(GL_DRAW_FRAMEBUFFER, dt.fbo[dt.write]);
    if (dt.clearedFrame != st.frame) {
        dt.clearedFrame = st.frame;
        float clearDepth = 1.0f, clearColor[4] = {0.0f, 0.0f, 0.0f, 0.0f};
        real.GetFloatv(GL_DEPTH_CLEAR_VALUE, &clearDepth);
        real.GetFloatv(GL_COLOR_CLEAR_VALUE, clearColor);
        if (scissor) real.Disable(GL_SCISSOR_TEST);
        GLint dm = 1;
        real.GetIntegerv(GL_DEPTH_WRITEMASK, &dm);
        if (!dm) real.DepthMask(1);
        real.ClearColor(0.0f, 0.0f, 0.0f, 0.0f);
        real.ClearDepthf(1.0f);
        real.Clear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);
        real.ClearDepthf(clearDepth);
        real.ClearColor(clearColor[0], clearColor[1], clearColor[2], clearColor[3]);
        if (!dm) real.DepthMask(0);
        if (scissor) real.Enable(GL_SCISSOR_TEST);
    }
    real.Viewport(viewport[0] / div, viewport[1] / div, (viewport[2] + div - 1) / div, (viewport[3] + div - 1) / div);
    if (scissor && real.Scissor) real.Scissor(scissorBox[0] / div, scissorBox[1] / div, (scissorBox[2] + div - 1) / div, (scissorBox[3] + div - 1) / div);
    real.Uniform4f(units->dataPassLoc, mode, 0.0f, 0.0f, 0.0f);
    redraw();
    real.Uniform4f(units->dataPassLoc, 0.0f, 0.0f, 0.0f, 0.0f);

    real.ColorMask(colorMask[0], colorMask[1], colorMask[2], colorMask[3]);
    if (scissor && real.Scissor) real.Scissor(scissorBox[0], scissorBox[1], scissorBox[2], scissorBox[3]);
    if (blend) real.Enable(GL_BLEND);
    if (discard) real.Enable(GL_RASTERIZER_DISCARD);
    real.Viewport(viewport[0], viewport[1], viewport[2], viewport[3]);
    real.BindFramebuffer(GL_DRAW_FRAMEBUFFER, static_cast<GLuint>(drawFbo));
}


template <class Redraw>
void castData(const Bind& bind, Redraw&& redraw) {
    castInto(bind, redraw, state().data, 2, 1.0f, false);
}

// ---------------------------------------------------------------------------------------------------------------------
// Point lights (experimental, opt-in): the mod finds emissive blocks on screen and optionally renders shadow maps for them.
//   scan    programs with DataPass are redrawn every kScanInterval frames with DataPass.x = 2 into a quarter resolution target.
//           The shader writes rgb = clip w of the pixel (24 bit, 0..256 blocks) and a = 1 for light sources, 0 otherwise.
//           The target is read back through a PBO two frames later and clustered into up to 4 lights (world space).
//   deliver programs with PointLight0..3 get xyz = light position relative to the camera, w = radius (0 = unused).
//   shadow  programs with PointShadowPass are redrawn per light and cube face into an atlas (s_PointShadow, last finished frame).
// ---------------------------------------------------------------------------------------------------------------------
struct PlDet { float rel[3]; unsigned pix; };

int plDetect(const unsigned char* px, int w, int h, const float* P, const float* V, PlDet* out, int maxOut) {
    if (!px || w <= 0 || h <= 0 || std::fabs(P[0]) < 1e-6f || std::fabs(P[5]) < 1e-6f || std::fabs(P[11]) < 0.5f) return 0;
    const int cw = (w + 3) / 4, ch = (h + 3) / 4;
    struct Acc { double s[3]; unsigned n; };
    std::vector<Acc> cells(static_cast<size_t>(cw) * ch, Acc{{0.0, 0.0, 0.0}, 0});
    for (int y = 0; y < h; ++y) {
        for (int x = 0; x < w; ++x) {
            const unsigned char* q = px + (static_cast<size_t>(y) * w + x) * 4;
            if (q[3] < 128) continue;
            const double wd = ((q[0] << 16) | (q[1] << 8) | q[2]) / 16777215.0 * 256.0;
            if (wd < 0.05) continue;
            const double ndcx = (x + 0.5) / w * 2.0 - 1.0, ndcy = (y + 0.5) / h * 2.0 - 1.0;
            const double z = wd / P[11];
            const double vx = (ndcx * wd - P[8] * z - P[12]) / P[0], vy = (ndcy * wd - P[9] * z - P[13]) / P[5];
            const double dx = vx - V[12], dy = vy - V[13], dz = z - V[14];
            Acc& a = cells[static_cast<size_t>(y / 4) * cw + x / 4];
            a.s[0] += V[0] * dx + V[1] * dy + V[2] * dz;
            a.s[1] += V[4] * dx + V[5] * dy + V[6] * dz;
            a.s[2] += V[8] * dx + V[9] * dy + V[10] * dz;
            ++a.n;
        }
    }
    struct Cl { double s[3]; unsigned n; };
    Cl cl[16];
    int ncl = 0;
    for (const Acc& a : cells) {
        if (a.n < 2) continue;
        const double c[3] = {a.s[0] / a.n, a.s[1] / a.n, a.s[2] / a.n};
        int found = -1;
        for (int i = 0; i < ncl; ++i) {
            const double dx = cl[i].s[0] / cl[i].n - c[0], dy = cl[i].s[1] / cl[i].n - c[1], dz = cl[i].s[2] / cl[i].n - c[2];
            if (dx * dx + dy * dy + dz * dz < 9.0) { found = i; break; }
        }
        if (found < 0) {
            if (ncl >= 16) continue;
            found = ncl++;
            cl[found] = Cl{{0.0, 0.0, 0.0}, 0};
        }
        for (int k = 0; k < 3; ++k) cl[found].s[k] += a.s[k];
        cl[found].n += a.n;
    }
    int n = 0;
    for (int i = 0; i < ncl; ++i) {
        if (cl[i].n < 3) continue;
        PlDet d;
        for (int k = 0; k < 3; ++k) d.rel[k] = static_cast<float>(cl[i].s[k] / cl[i].n);
        d.pix = cl[i].n;
        // keep the maxOut nearest
        int at = n;
        const float dist = d.rel[0] * d.rel[0] + d.rel[1] * d.rel[1] + d.rel[2] * d.rel[2];
        while (at > 0 && out[at - 1].rel[0] * out[at - 1].rel[0] + out[at - 1].rel[1] * out[at - 1].rel[1] + out[at - 1].rel[2] * out[at - 1].rel[2] > dist) --at;
        if (at >= maxOut) continue;
        const int last = n < maxOut ? n : maxOut - 1;
        for (int j = last; j > at; --j) out[j] = out[j - 1];
        out[at] = d;
        if (n < maxOut) ++n;
    }
    return n;
}

void plMerge(State& st, const PlDet* det, int n, const float cam[3]) {
    PointLights& pl = st.pl;
    for (int i = 0; i < n; ++i) {
        const float a[3] = {det[i].rel[0] + cam[0], det[i].rel[1] + cam[1], det[i].rel[2] + cam[2]};
        int slot = -1;
        for (int j = 0; j < kMaxLights; ++j) {
            if (!pl.l[j].used) continue;
            const float dx = pl.l[j].abs[0] - a[0], dy = pl.l[j].abs[1] - a[1], dz = pl.l[j].abs[2] - a[2];
            if (dx * dx + dy * dy + dz * dz < 4.0f) { slot = j; break; }
        }
        if (slot < 0) {
            unsigned oldest = 0xFFFFFFFFu;
            for (int j = 0; j < kMaxLights; ++j) {
                if (!pl.l[j].used) { slot = j; break; }
                if (pl.l[j].seen < oldest) { oldest = pl.l[j].seen; slot = j; }
            }
            pl.l[slot].used = true;
            for (int k = 0; k < 3; ++k) pl.l[slot].abs[k] = a[k];
        } else {
            for (int k = 0; k < 3; ++k) pl.l[slot].abs[k] += (a[k] - pl.l[slot].abs[k]) * 0.5f;
        }
        pl.l[slot].seen = st.frame;
    }
    pl.orderFrame = 0xFFFFFFFFu;
}

bool plRefreshView(State& st, const Units* units, GLuint program) {
    PointLights& pl = st.pl;
    if (units->camLoc >= 0 && pl.camFrame != st.frame) {
        float c[4] = {0.0f, 0.0f, 0.0f, 0.0f};
        real.GetUniformfv(program, units->camLoc, c);
        pl.camAbs[0] = c[0]; pl.camAbs[1] = c[1]; pl.camAbs[2] = c[2];
        pl.camFrame = st.frame;
        pl.camOk = true;
        pl.orderFrame = 0xFFFFFFFFu;
    }
    if (pl.orderFrame == st.frame) return pl.count > 0;
    pl.orderFrame = st.frame;
    pl.count = 0;
    float dist[kMaxLights];
    for (int i = 0; i < kMaxLights; ++i) {
        if (!pl.l[i].used || st.frame - pl.l[i].seen > kLightKeep) continue;
        float r[3];
        float d = 0.0f;
        for (int k = 0; k < 3; ++k) { r[k] = pl.l[i].abs[k] - pl.camAbs[k]; d += r[k] * r[k]; }
        int at = pl.count;
        while (at > 0 && dist[at - 1] > d) { dist[at] = dist[at - 1]; pl.order[at] = pl.order[at - 1]; for (int k = 0; k < 3; ++k) pl.rel[at][k] = pl.rel[at - 1][k]; --at; }
        dist[at] = d;
        pl.order[at] = i;
        for (int k = 0; k < 3; ++k) pl.rel[at][k] = r[k];
        ++pl.count;
    }
    return pl.count > 0;
}

void plUniforms(State& st, GLuint program, const Units* units) {
    if (units->lightLoc[0] < 0 || units->lightFrame == st.frame) return;
    units->lightFrame = st.frame;
    plRefreshView(st, units, program);
    const PointLights& pl = st.pl;
    for (int i = 0; i < kMaxLights; ++i) {
        if (units->lightLoc[i] < 0) continue;
        if (i < pl.count) real.Uniform4f(units->lightLoc[i], pl.rel[i][0], pl.rel[i][1], pl.rel[i][2], kLightRadius);
        else real.Uniform4f(units->lightLoc[i], 0.0f, 0.0f, 0.0f, 0.0f);
    }
}

template <class Redraw>
void castScan(const Bind& bind, Redraw&& redraw) {
    State& st = state();
    if (!st.pl.wanted || st.pl.noPbo || st.frame % kScanInterval != 0 || st.pl.pending) return;
    if (!real.GenBuffers || !real.BindBuffer || !real.BufferData || !real.ReadPixels || !real.MapBufferRange || !real.UnmapBuffer) {
        st.pl.noPbo = true;
        logf("POINT PBO functions missing, light scan is off");
        return;
    }
    castInto(bind, redraw, st.pl.scan, 4, 2.0f, true);
}

void plIssueRead(State& st) {
    PointLights& pl = st.pl;
    pl.scanDrawn = false;
    if (pl.pending || pl.noPbo || !pl.scan.created || pl.scan.failed) return;
    const long bytes = static_cast<long>(pl.scanW) * pl.scanH * 4;
    GLint readFbo = 0, packBuf = 0;
    real.GetIntegerv(GL_READ_FRAMEBUFFER_BINDING, &readFbo);
    real.GetIntegerv(GL_PIXEL_PACK_BUFFER_BINDING, &packBuf);
    while (real.GetError() != 0) {}
    if (!pl.pbo) real.GenBuffers(1, &pl.pbo);
    real.BindBuffer(GL_PIXEL_PACK_BUFFER, pl.pbo);
    if (bytes != pl.pboBytes) {
        real.BufferData(GL_PIXEL_PACK_BUFFER, bytes, nullptr, GL_STREAM_READ);
        pl.pboBytes = bytes;
    }
    real.BindFramebuffer(GL_READ_FRAMEBUFFER, pl.scan.fbo[pl.scan.write]);
    real.ReadPixels(0, 0, pl.scanW, pl.scanH, GL_RGBA, GL_UNSIGNED_BYTE, nullptr);
    real.BindFramebuffer(GL_READ_FRAMEBUFFER, static_cast<GLuint>(readFbo));
    real.BindBuffer(GL_PIXEL_PACK_BUFFER, static_cast<GLuint>(packBuf));
    if (real.GetError() != 0) {
        while (real.GetError() != 0) {}
        pl.noPbo = true;
        logf("POINT scan readback failed, light scan is off");
        return;
    }
    pl.pending = true;
    pl.pendingFrame = st.frame;
    pl.pendW = pl.scanW;
    pl.pendH = pl.scanH;
    pl.pendMat = pl.scanMat;
    std::memcpy(pl.pendP, pl.scanP, sizeof(pl.pendP));
    std::memcpy(pl.pendV, pl.scanV, sizeof(pl.pendV));
    std::memcpy(pl.pendCam, pl.scanCam, sizeof(pl.pendCam));
}

void plProcess(State& st) {
    PointLights& pl = st.pl;
    pl.pending = false;
    GLint packBuf = 0;
    real.GetIntegerv(GL_PIXEL_PACK_BUFFER_BINDING, &packBuf);
    real.BindBuffer(GL_PIXEL_PACK_BUFFER, pl.pbo);
    const void* ptr = real.MapBufferRange(GL_PIXEL_PACK_BUFFER, 0, pl.pboBytes, GL_MAP_READ_BIT);
    if (ptr && pl.pendMat) {
        PlDet det[kMaxLights];
        const int n = plDetect(static_cast<const unsigned char*>(ptr), pl.pendW, pl.pendH, pl.pendP, pl.pendV, det, kMaxLights);
        plMerge(st, det, n, pl.pendCam);
        ++pl.detections;
        if (pl.logs < 40 && (n > 0 || pl.detections % 40 == 1)) {
            ++pl.logs;
            logf("LIGHT frame=%u scan=%dx%d found=%d camOk=%d cam=(%.1f,%.1f,%.1f)", st.frame, pl.pendW, pl.pendH, n, pl.camOk ? 1 : 0, pl.pendCam[0], pl.pendCam[1], pl.pendCam[2]);
            for (int i = 0; i < n; ++i) logf("LIGHT   #%d rel=(%.2f,%.2f,%.2f) pixels=%u", i, det[i].rel[0], det[i].rel[1], det[i].rel[2], det[i].pix);
        }
    } else if (!ptr) {
        pl.noPbo = true;
        logf("POINT MapBufferRange failed, light scan is off");
    }
    if (ptr) real.UnmapBuffer(GL_PIXEL_PACK_BUFFER);
    real.BindBuffer(GL_PIXEL_PACK_BUFFER, static_cast<GLuint>(packBuf));
    while (real.GetError() != 0) {}
}

bool ensurePoint(State& st) {
    PointLights& pl = st.pl;
    if (pl.created) return true;
    if (pl.failed) return false;
    Saved saved{};
    save(saved);
    while (real.GetError() != 0) {}
    bool ok = true;
    const int w = 3 * kPointRes, h = 2 * kPtLights * kPointRes;
    for (int i = 0; i < 2 && ok; ++i) {
        real.GenTextures(1, &pl.tex[i]);
        real.ActiveTexture(GL_TEXTURE0 + kScratchUnit);
        real.BindTexture(GL_TEXTURE_2D, pl.tex[i]);
        real.TexStorage2D(GL_TEXTURE_2D, 1, GL_DEPTH_COMPONENT24, w, h);
        real.TexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_NEAREST);
        real.TexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_NEAREST);
        real.TexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
        real.TexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
        real.TexParameteri(GL_TEXTURE_2D, GL_TEXTURE_COMPARE_MODE, GL_NONE);
        real.GenFramebuffers(1, &pl.fbo[i]);
        real.BindFramebuffer(GL_DRAW_FRAMEBUFFER, pl.fbo[i]);
        real.FramebufferTexture2D(GL_DRAW_FRAMEBUFFER, GL_DEPTH_ATTACHMENT, GL_TEXTURE_2D, pl.tex[i], 0);
        const GLenum none = GL_NONE;
        real.DrawBuffers(1, &none);
        real.ReadBuffer(GL_NONE);
        ok = real.CheckFramebufferStatus(GL_DRAW_FRAMEBUFFER) == GL_FRAMEBUFFER_COMPLETE;
    }
    restore(saved);
    if (real.GetError() != 0) ok = false;
    while (real.GetError() != 0) {}
    if (!ok) {
        pl.failed = true;
        logf("POINT shadow atlas %dx%d could not be created, point shadows are off", w, h);
        return false;
    }
    pl.created = true;
    logf("POINT shadow atlas created: %dx%d tex=%u,%u", w, h, pl.tex[0], pl.tex[1]);
    return true;
}

bool chunkOrigin(const Units* units, GLuint program, float& x, float& y, float& z) {
    if (units->modelLoc < 0) return false;
    float m[16];
    real.GetUniformfv(program, units->modelLoc, m);
    const float eps = 0.01f;
    if (std::fabs(m[0] - 1.0f) > eps || std::fabs(m[5] - 1.0f) > eps || std::fabs(m[10] - 1.0f) > eps) return false;
    const bool zeroA = std::fabs(m[3]) < eps && std::fabs(m[7]) < eps && std::fabs(m[11]) < eps;
    const bool zeroB = std::fabs(m[12]) < eps && std::fabs(m[13]) < eps && std::fabs(m[14]) < eps;
    if (zeroA) { x = m[12]; y = m[13]; z = m[14]; return true; }
    if (zeroB) { x = m[3]; y = m[7]; z = m[11]; return true; }
    return false;
}

// true if a 16 block chunk at (centre - light = p) cannot reach the face's 90 degree pyramid or the light radius
bool plFaceCulls(const float p[3], int face) {
    const float R = 14.0f;
    const float len2 = p[0] * p[0] + p[1] * p[1] + p[2] * p[2];
    const float reach = kLightRadius + R;
    if (len2 > reach * reach) return true;
    const int k = face / 2;
    const float sgn = (face % 2 == 0) ? 1.0f : -1.0f;
    const float m = sgn * p[k];
    for (int j = 0; j < 3; ++j) {
        if (j == k) continue;
        if (m - p[j] < -R * 1.4143f || m + p[j] < -R * 1.4143f) return true;
    }
    return false;
}

template <class Redraw>
void castPoint(const Bind& bind, bool instanced, Redraw&& redraw) {
    if (bind.program <= 0 || instanced) return;
    State& st = state();
    const Units* units = unitsFor(st, static_cast<GLuint>(bind.program));
    if (units->ptPassLoc < 0) return;
    PointLights& pl = st.pl;
    if (pl.failed || !real.ClearDepthf) return;
    if (!plRefreshView(st, units, static_cast<GLuint>(bind.program))) return;
    if (!ensurePoint(st)) return;
    GLint drawFbo = 0, viewport[4] = {0, 0, 0, 0};
    real.GetIntegerv(GL_DRAW_FRAMEBUFFER_BINDING, &drawFbo);
    for (int i = 0; i < 2; ++i) if (drawFbo == static_cast<GLint>(pl.fbo[i])) return;
    const int lights = pl.count < kPtLights ? pl.count : kPtLights;
    float ox = 0.0f, oy = 0.0f, oz = 0.0f;
    const bool haveOrigin = chunkOrigin(units, static_cast<GLuint>(bind.program), ox, oy, oz);
    bool any = false;
    bool faces[kPtLights][6];
    for (int li = 0; li < lights; ++li) {
        for (int f = 0; f < 6; ++f) {
            bool cull = false;
            if (haveOrigin) {
                const float p[3] = {ox + 8.0f - pl.rel[li][0], oy + 8.0f - pl.rel[li][1], oz + 8.0f - pl.rel[li][2]};
                cull = plFaceCulls(p, f);
            }
            faces[li][f] = !cull;
            if (cull) ++pl.culled; else any = true;
        }
    }
    if (!any) return;
    real.GetIntegerv(GL_VIEWPORT, viewport);
    GLint depthFunc = 0, depthMask = 0;
    real.GetIntegerv(GL_DEPTH_FUNC, &depthFunc);
    real.GetIntegerv(GL_DEPTH_WRITEMASK, &depthMask);
    const GLboolean scissor = real.IsEnabled(GL_SCISSOR_TEST), discard = real.IsEnabled(GL_RASTERIZER_DISCARD);
    const GLboolean depthTest = real.IsEnabled(GL_DEPTH_TEST), polyOffset = real.IsEnabled(GL_POLYGON_OFFSET_FILL);
    GLint scissorBox[4] = {0, 0, 0, 0};
    if (scissor && real.Scissor) real.GetIntegerv(GL_SCISSOR_BOX, scissorBox);
    if (discard) real.Disable(GL_RASTERIZER_DISCARD);
    if (!depthTest) real.Enable(GL_DEPTH_TEST);
    if (static_cast<GLenum>(depthFunc) != GL_LESS) real.DepthFunc(GL_LESS);
    if (!depthMask) real.DepthMask(1);
    if (!polyOffset) real.Enable(GL_POLYGON_OFFSET_FILL);
    real.PolygonOffset(kShadowPolySlope, kShadowPolyUnits);
    real.BindFramebuffer(GL_DRAW_FRAMEBUFFER, pl.fbo[pl.write]);
    if (pl.clearedFrame != st.frame) {
        pl.clearedFrame = st.frame;
        float clearDepth = 1.0f;
        real.GetFloatv(GL_DEPTH_CLEAR_VALUE, &clearDepth);
        if (scissor) real.Disable(GL_SCISSOR_TEST);
        real.ClearDepthf(1.0f);
        real.Clear(GL_DEPTH_BUFFER_BIT);
        real.ClearDepthf(clearDepth);
        if (scissor) real.Enable(GL_SCISSOR_TEST);
    }
    if (real.Scissor && !scissor) real.Enable(GL_SCISSOR_TEST);
    for (int li = 0; li < lights; ++li) {
        for (int f = 0; f < 6; ++f) {
            if (!faces[li][f]) continue;
            const int tx = (f % 3) * kPointRes, ty = (li * 2 + f / 3) * kPointRes;
            real.Viewport(tx, ty, kPointRes, kPointRes);
            if (real.Scissor) real.Scissor(tx, ty, kPointRes, kPointRes);
            real.Uniform4f(units->ptPassLoc, static_cast<float>(f + 1), static_cast<float>(li), static_cast<float>(kPointRes), kLightRadius);
            redraw();
            ++pl.casts;
        }
    }
    real.Uniform4f(units->ptPassLoc, 0.0f, 0.0f, 0.0f, 0.0f);
    if (real.Scissor && !scissor) real.Disable(GL_SCISSOR_TEST);
    if (scissor && real.Scissor) real.Scissor(scissorBox[0], scissorBox[1], scissorBox[2], scissorBox[3]);
    if (!polyOffset) real.Disable(GL_POLYGON_OFFSET_FILL);
    if (!depthMask) real.DepthMask(0);
    if (static_cast<GLenum>(depthFunc) != GL_LESS) real.DepthFunc(static_cast<GLenum>(depthFunc));
    if (!depthTest) real.Disable(GL_DEPTH_TEST);
    if (discard) real.Enable(GL_RASTERIZER_DISCARD);
    real.Viewport(viewport[0], viewport[1], viewport[2], viewport[3]);
    real.BindFramebuffer(GL_DRAW_FRAMEBUFFER, static_cast<GLuint>(drawFbo));
    if (pl.logs < 40 && pl.casts > 0 && pl.casts <= 12) {
        ++pl.logs;
        logf("POINT shadow frame=%u lights=%d program=%d casts=%u culled=%u first light rel=(%.1f,%.1f,%.1f)", st.frame, lights, bind.program, pl.casts, pl.culled, pl.rel[0][0], pl.rel[0][1], pl.rel[0][2]);
    }
}

void plEndFrame(State& st) {
    PointLights& pl = st.pl;
    if (pl.scanDrawn) plIssueRead(st);
    if (pl.pending && st.frame >= pl.pendingFrame + 2) plProcess(st);
    if (pl.created) {
        if (pl.clearedFrame == st.frame) {
            pl.write ^= 1;
            pl.readValid = true;
            pl.noWrite = 0;
        } else if (++pl.noWrite >= kPrevStaleFrames) {
            pl.readValid = false;
        }
    }
}

template <class Redraw>
void castShadow(const Bind& bind, bool instanced, Redraw&& redraw) {
    if (bind.program <= 0) return;
    State& st = state();
    const Units* units = unitsFor(st, static_cast<GLuint>(bind.program));
    // ShadowPass is also used by Minecraft's own renderer: only replay programs that opt into this mod's contract
    const bool customShadow = units->customShadow();
    const bool opaque = customShadow && units->shadowPassLoc >= 0;
    const bool transparent = customShadow && !opaque && units->transPassLoc >= 0;
    if (!opaque && !transparent) return;
    if (cullsOutsideMap(st, static_cast<GLuint>(bind.program), units, instanced)) {   // nothing of it can land in the map
        ++st.sh.culled;
        return;
    }
    if (!units->shadowLogged && st.shadowProgramLogs < 24) {
        // what each material really asks for; a RenderChunk / Actor pair with different values breaks the shared map
        units->shadowLogged = true;
        ++st.shadowProgramLogs;
        float res[4] = {0.0f, 0.0f, 0.0f, 0.0f}, cull[4] = {0.0f, 0.0f, 0.0f, 0.0f};
        if (units->shadowResLoc >= 0) real.GetUniformfv(static_cast<GLuint>(bind.program), units->shadowResLoc, res);
        if (units->cullLoc >= 0) real.GetUniformfv(static_cast<GLuint>(bind.program), units->cullLoc, cull);
        logf("SHADOW program=%d kind=%s ShadowRes=(%g,%g) ShadowCull=(%g,%g,%g) receives=%d instanced=%d",
             bind.program, opaque ? "opaque" : "transparent", res[0], res[1], cull[0], cull[1], cull[2], units->shadowSampler >= 0 ? 1 : 0, instanced ? 1 : 0);
    }
    if (st.sh.sizeFrame != st.frame) {
        st.sh.sizeFrame = st.frame;
        int wanted = 0;
        GLenum wantedFormat = kShadowFormat;
        wantedShadowRes(static_cast<GLuint>(bind.program), units, wanted, wantedFormat);
        st.sh.wantedSize = wanted;
        st.sh.wantedFormat = wantedFormat;
        if ((st.sh.created || st.sh.failed) && (st.sh.size != wanted || st.sh.format != wantedFormat)) releaseShadow(st);
    }
    if (!ensureShadow(st, st.sh.wantedSize ? st.sh.wantedSize : kShadowSize)) return;
    if (transparent && !ensureAllCasters(st)) return;
    Shadow& sh = st.sh;
    ++sh.casts;
    if (sh.logFrame != st.frame && (st.frame % 300 == 0 || sh.logCount < 3) && sh.logCount < 60) {
        sh.logFrame = st.frame;
        ++sh.logCount;
        float dr[2] = {0.0f, 1.0f};
        GLint frontFace = 0, cullMode = 0, depthFn = 0, vp[4] = {0, 0, 0, 0}, fbo = 0;
        real.GetFloatv(GL_DEPTH_RANGE, dr);
        real.GetIntegerv(GL_FRONT_FACE, &frontFace);
        real.GetIntegerv(GL_DEPTH_FUNC, &depthFn);
        real.GetIntegerv(GL_CULL_FACE_MODE, &cullMode);
        real.GetIntegerv(GL_VIEWPORT, vp);
        real.GetIntegerv(GL_DRAW_FRAMEBUFFER_BINDING, &fbo);
        logf("SHADOW frame=%u swaps=%u size=%d fmt=0x%x castDraws=%u culledDraws=%u readValid=%d allCreated=%d depthRange=%g,%g cull=%d mode=0x%x front=0x%x depthFunc=0x%x viewport=%d,%d %dx%d fbo=%d",
             st.frame, gSwaps.load(), sh.size, sh.format, sh.casts, sh.culled, sh.readValid ? 1 : 0, sh.allCreated ? 1 : 0, dr[0], dr[1],
             real.IsEnabled(GL_CULL_FACE) ? 1 : 0, cullMode, frontFace, depthFn, vp[0], vp[1], vp[2], vp[3], fbo);
        sh.casts = sh.culled = 0;
    }

    GLint drawFbo = 0, depthFunc = 0, depthMask = 0, viewport[4] = {0, 0, 0, 0};
    float clearDepth = 1.0f;
    real.GetIntegerv(GL_DRAW_FRAMEBUFFER_BINDING, &drawFbo);
    for (int i = 0; i < 2; ++i) {
        if (drawFbo == static_cast<GLint>(sh.fbo[i]) || (sh.allFbo[i] && drawFbo == static_cast<GLint>(sh.allFbo[i]))) return;
    }
    real.GetIntegerv(GL_VIEWPORT, viewport);
    real.GetIntegerv(GL_DEPTH_FUNC, &depthFunc);
    real.GetIntegerv(GL_DEPTH_WRITEMASK, &depthMask);
    const GLboolean scissor = real.IsEnabled(GL_SCISSOR_TEST), discard = real.IsEnabled(GL_RASTERIZER_DISCARD);
    GLint scissorBox[4] = {0, 0, 0, 0};
    if (scissor && real.Scissor) real.GetIntegerv(GL_SCISSOR_BOX, scissorBox);
    // The shadow depth range must be 0..1 like the shader assumes (and like the map is cleared to); restored afterwards
    float depthRange[2] = {0.0f, 1.0f};
    bool depthRangeChanged = false;
    if (real.DepthRangef) {
        real.GetFloatv(GL_DEPTH_RANGE, depthRange);
        depthRangeChanged = depthRange[0] != 0.0f || depthRange[1] != 1.0f;
        if (depthRangeChanged) real.DepthRangef(0.0f, 1.0f);
    }
    const GLboolean depthTest = real.IsEnabled(GL_DEPTH_TEST), polyOffset = real.IsEnabled(GL_POLYGON_OFFSET_FILL);
    // colour state is only touched while drawing into the all-casters map
    const bool colour = transparent || (opaque && sh.allCreated && sh.allFrame == st.frame);
    GLboolean blend = 0, colorMask[4] = {1, 1, 1, 1};
    float clearColor[4] = {0.0f, 0.0f, 0.0f, 0.0f};
    if (colour) {
        blend = real.IsEnabled(GL_BLEND);
        real.GetBooleanv(GL_COLOR_WRITEMASK, colorMask);
        real.GetFloatv(GL_COLOR_CLEAR_VALUE, clearColor);
    }

    // Only change what differs from the game's state (during chunk draws that is usually just the viewport,
    // the depth function and polygon offset); the same checks are used to restore it afterwards.
    const bool sameViewport = viewport[0] == 0 && viewport[1] == 0 && viewport[2] == sh.size && viewport[3] == sh.size;
    if (!sameViewport) real.Viewport(0, 0, sh.size, sh.size);
    if (scissor) real.Disable(GL_SCISSOR_TEST);
    if (discard) real.Disable(GL_RASTERIZER_DISCARD);
    if (!depthTest) real.Enable(GL_DEPTH_TEST);
    if (static_cast<GLenum>(depthFunc) != GL_LESS) real.DepthFunc(GL_LESS);
    if (!depthMask) real.DepthMask(1);
    if (!polyOffset) real.Enable(GL_POLYGON_OFFSET_FILL);
    real.PolygonOffset(kShadowPolySlope, kShadowPolyUnits);

    // the opaque depth map is cleared once per frame, whichever kind of caster comes first
    if (sh.clearedFrame != st.frame) {
        sh.clearedFrame = st.frame;
        real.BindFramebuffer(GL_DRAW_FRAMEBUFFER, sh.fbo[sh.write]);
        real.GetFloatv(GL_DEPTH_CLEAR_VALUE, &clearDepth);
        real.ClearDepthf(1.0f);
        real.Clear(GL_DEPTH_BUFFER_BIT);
        real.ClearDepthf(clearDepth);
    }

    bool tileScissor = false;   // scissor enabled by us for the cascade tiles (the game's own scissor state is restored below)
    auto drawCascade = [&](int cascade, GLint passLoc) {
        real.Viewport(cascade * sh.size, 0, sh.size, sh.size);
        if (real.Scissor) {
            // Keep every cascade inside its own tile of the atlas, whatever the driver does with guard bands:
            // a stray fragment of the near cascade would otherwise paint wrong occluders into the mid / far tiles.
            if (!tileScissor) {
                real.Enable(GL_SCISSOR_TEST);
                tileScissor = true;
            }
            real.Scissor(cascade * sh.size, 0, sh.size, sh.size);
        }
        real.Uniform4f(passLoc, 1.0f, static_cast<float>(cascade), 0.0f, 0.0f);
        redraw();
    };

    auto drawAll = [&](GLint passLoc) {
        real.BindFramebuffer(GL_DRAW_FRAMEBUFFER, sh.allFbo[sh.write]);
        real.Disable(GL_BLEND);
        real.ColorMask(1, 1, 1, 1);
        drawCascade(0, passLoc);
        drawCascade(1, passLoc);
        drawCascade(2, passLoc);
        real.Uniform4f(passLoc, 0.0f, 0.0f, 0.0f, 0.0f);
    };

    if (opaque) {
        real.BindFramebuffer(GL_DRAW_FRAMEBUFFER, sh.fbo[sh.write]);
        drawCascade(0, units->shadowPassLoc);
        drawCascade(1, units->shadowPassLoc);
        drawCascade(2, units->shadowPassLoc);
        real.Uniform4f(units->shadowPassLoc, 0.0f, 0.0f, 0.0f, 0.0f);
        if (colour) drawAll(units->shadowPassLoc);
    } else {
        if (sh.allFrame != st.frame) {
            sh.allFrame = st.frame;
            GLint readFbo = 0;
            real.GetIntegerv(GL_READ_FRAMEBUFFER_BINDING, &readFbo);
            real.BindFramebuffer(GL_READ_FRAMEBUFFER, sh.fbo[sh.write]);
            real.BindFramebuffer(GL_DRAW_FRAMEBUFFER, sh.allFbo[sh.write]);
            real.BlitFramebuffer(0, 0, sh.size * 3, sh.size, 0, 0, sh.size * 3, sh.size, GL_DEPTH_BUFFER_BIT, static_cast<GLenum>(GL_NEAREST));
            real.BindFramebuffer(GL_READ_FRAMEBUFFER, static_cast<GLuint>(readFbo));
            real.ColorMask(1, 1, 1, 1);
            real.ClearColor(1.0f, 1.0f, 1.0f, 0.0f);
            real.Clear(GL_COLOR_BUFFER_BIT);
        }
        drawAll(units->transPassLoc);
    }

    if (colour) {
        real.ColorMask(colorMask[0], colorMask[1], colorMask[2], colorMask[3]);
        real.ClearColor(clearColor[0], clearColor[1], clearColor[2], clearColor[3]);
        setEnabled(GL_BLEND, blend);
    }
    if (tileScissor && !scissor) real.Disable(GL_SCISSOR_TEST);
    if (scissor && real.Scissor) real.Scissor(scissorBox[0], scissorBox[1], scissorBox[2], scissorBox[3]);
    if (depthRangeChanged) real.DepthRangef(depthRange[0], depthRange[1]);
    if (!polyOffset) real.Disable(GL_POLYGON_OFFSET_FILL);
    if (!depthMask) real.DepthMask(0);
    if (static_cast<GLenum>(depthFunc) != GL_LESS) real.DepthFunc(static_cast<GLenum>(depthFunc));
    if (!depthTest) real.Disable(GL_DEPTH_TEST);
    if (discard) real.Enable(GL_RASTERIZER_DISCARD);
    if (scissor) real.Enable(GL_SCISSOR_TEST);
    real.Viewport(viewport[0], viewport[1], viewport[2], viewport[3]);   // always: the last cascade left its own viewport behind
    real.BindFramebuffer(GL_DRAW_FRAMEBUFFER, static_cast<GLuint>(drawFbo));
    // Our calls were validated when the maps were created; draining the error queue after every single draw is a
    // driver round trip, so only do it for the first draws (keeps a one-off error from reaching the game's own checks).
    if (sh.castsSinceCreate < 240) {
        ++sh.castsSinceCreate;
        while (real.GetError() != 0) {}
    }
}

void onContextChanged(State& st, void* ctx) {
    st.ctx = ctx;
    st.unitsOf.clear();
    st.lastProgram = 0;
    st.lastUnits = nullptr;
    const bool bad = st.tr.bad;
    st.tr = Track{};
    st.tr.bad = bad;
    ++st.epoch;
    st.sh = Shadow{};
    st.data = DataTarget{};
    st.pl = PointLights{};
    st.black = 0;
    for (int k = 0; k < kKinds; ++k) { st.lastCaptureSlot[k] = st.prevSlot[k] = -1; st.noCapture[k] = st.noAny[k] = 0; st.regular[k] = false; st.lateNeed[k] = 0; }
    st.worldDraws = st.worldPrev[0] = st.worldPrev[1] = 0;
    st.lastWorld = st.lateDone = false;
    st.haveCurVP = st.havePrevVP = false;
    st.vpFrame = 0xFFFFFFFFu;
    for (int k = 0; k < kKinds; ++k) {
        for (int i = 0; i < kSlots; ++i) st.slot[k][i] = CopySlot{};
        st.curSlot[k] = 0;
        st.fallback[k] = 0;
        st.probe[k] = Probe{};
        st.failedFrames[k] = st.retries[k] = 0;
    }
}

bool hasContext(State& st) {
    void* ctx = gGetCurrentContext ? gGetCurrentContext() : nullptr;
    if (!ctx) return false;
    if (ctx != st.ctx) onContextChanged(st, ctx);
    return true;
}

void verifyTracking(State& st) {
    Track& t = st.tr;
    if (t.bad) return;
    GLint v = 0;
    const char* wrong = nullptr;
    if (t.program >= 0 && (real.GetIntegerv(GL_CURRENT_PROGRAM, &v), v != t.program)) wrong = "program";
    else if (t.active >= 0 && (real.GetIntegerv(GL_ACTIVE_TEXTURE, &v), v - static_cast<GLint>(GL_TEXTURE0) != t.active)) wrong = "active texture";
    else if (t.active >= 0 && t.active < kTrackedUnits && t.bound2d[t.active] >= 0 &&
             (real.GetIntegerv(GL_TEXTURE_BINDING_2D, &v), v != t.bound2d[t.active])) wrong = "texture";
    if (wrong) {
        t = Track{};
        t.bad = true;
        st.unitsOf.clear();
        st.lastProgram = 0;
        st.lastUnits = nullptr;
    }
}

void endFrame(State& st);
void syncFrame(State& st) {
    if (st.draws - st.drawsAtSync > 40000) {
        gFrame.fetch_add(1, std::memory_order_relaxed);
        static std::atomic_bool warned{false};
        if (gSwaps.load(std::memory_order_relaxed) == 0 && !warned.exchange(true)) {
            logf("WARNING: no eglSwapBuffers seen after %llu draws, frame boundaries are guessed (shadow map will smear)", st.draws);
        }
    }
    const unsigned g = gFrame.load(std::memory_order_relaxed);
    if (st.frame == g) return;
    st.drawsAtSync = st.draws;
    endFrame(st);
    st.frame = g;
    if (g % 600 == 0) {
        logf("frame %u swaps=%u capOk=%u recap=%u capSkip=%u fallbackUsed=%u scrProbe(ok=%d %dx%d ms=%d fmt=0x%x) ctx=%p",
             g, gSwaps.load(), st.capOk, st.recaptures, st.capSkip, st.fbUsed, st.probe[kScreen].ok ? 1 : 0, st.probe[kScreen].width,
             st.probe[kScreen].height, st.probe[kScreen].samples, st.probe[kScreen].format, st.ctx);
    }
}

// Late capture: when no shader pass takes the screen / depth copy (a view without water or glass), the s_Prev* buffers would stay empty.
// The mod then takes the copy itself, in the frame's last switch from a program that uses our buffers (terrain, entities, hand) to one that does not
// (UI, ...). The number of such draws is learned from the two frames before, so the copy is the finished 3D scene.
bool isWorldUnits(const Units& u) {
    return u.shadowResLoc >= 0 || u.shadowSampler >= 0 || u.cullLoc >= 0 || u.unit[0] >= 0 || u.unit[1] >= 0 || u.prevSampler >= 0 || u.prevDepthSampler >= 0 || u.dataPassLoc >= 0 || u.dataSampler >= 0 || u.lightLoc[0] >= 0 || u.ptPassLoc >= 0 || u.ptSampler >= 0;
}

void lateCapture(State& st, bool atClear) {
    const unsigned target = std::min(st.worldPrev[0], st.worldPrev[1]);
    if (target == 0 || st.worldDraws == 0 || st.worldDraws < (atClear ? (target + 1) / 2 : target)) return;
    bool want[kKinds];
    bool any = false;
    for (int k = 0; k < kKinds; ++k) {
        want[k] = st.lateNeed[k] + 2 >= st.frame + 1 && st.noCapture[k] >= 1 && !st.regular[k];
        any = any || want[k];
    }
    if (!any) return;
    GLint fbo = 0;
    real.GetIntegerv(GL_DRAW_FRAMEBUFFER_BINDING, &fbo);
    st.lateDone = true;
    if (fbo != 0) return;
    ++st.lateCaptures;
    if (st.lateCaptures <= 6 || st.lateCaptures % 600 == 0) logf("LATE capture #%u (%s): frame=%u worldDraws=%u target=%u screen=%d depth=%d", st.lateCaptures, atClear ? "before depth clear" : "after last world draw", st.frame, st.worldDraws, target, want[kScreen] ? 1 : 0, want[kDepth] ? 1 : 0);
    for (int k = 0; k < kKinds; ++k) {
        if (!want[k]) continue;
        const int si = slotFor(st, static_cast<Kind>(k), -1);
        st.curSlot[k] = si;
        capture(st, static_cast<Kind>(k));
        st.lastCaptureSlot[k] = si;
    }
}

Bind onDraw() {
    if (!gActive.load(std::memory_order_relaxed)) return {};
    State& st = state();
    if (!hasContext(st)) return {};
    syncFrame(st);
    if ((++st.draws & kVerifyMask) == 0) verifyTracking(st);
    GLint program = st.tr.bad ? -1 : st.tr.program;
    if (program < 0) {
        real.GetIntegerv(GL_CURRENT_PROGRAM, &program);
        if (!st.tr.bad) st.tr.program = program;
    }
    if (program > 0) {
        const bool world = isWorldUnits(*unitsFor(st, static_cast<GLuint>(program)));
        if (world) ++st.worldDraws;
        else if (st.lastWorld && !st.lateDone) lateCapture(st, false);
        st.lastWorld = world;
    }
    Bind bind = bindBuffers(st, program);
    bind.program = program;
    return bind;
}

void drawElementsDetour(GLenum mode, GLsizei count, GLenum type, const void* indices) {
    const Bind bind = onDraw();
    resolve(kDrawElements, real.DrawElements)(mode, count, type, indices);
    if (count > 0) castShadow(bind, false, [&] { resolve(kDrawElements, real.DrawElements)(mode, count, type, indices); });
    if (count > 0) castData(bind, [&] { resolve(kDrawElements, real.DrawElements)(mode, count, type, indices); });
    if (count > 0) castScan(bind, [&] { resolve(kDrawElements, real.DrawElements)(mode, count, type, indices); });
    if (count > 0) castPoint(bind, false, [&] { resolve(kDrawElements, real.DrawElements)(mode, count, type, indices); });
    unbindBuffers(bind);
}
void drawArraysDetour(GLenum mode, GLint first, GLsizei count) {
    const Bind bind = onDraw();
    resolve(kDrawArrays, real.DrawArrays)(mode, first, count);
    if (count > 0) castShadow(bind, false, [&] { resolve(kDrawArrays, real.DrawArrays)(mode, first, count); });
    if (count > 0) castData(bind, [&] { resolve(kDrawArrays, real.DrawArrays)(mode, first, count); });
    if (count > 0) castScan(bind, [&] { resolve(kDrawArrays, real.DrawArrays)(mode, first, count); });
    if (count > 0) castPoint(bind, false, [&] { resolve(kDrawArrays, real.DrawArrays)(mode, first, count); });
    unbindBuffers(bind);
}
void drawElementsInstancedDetour(GLenum mode, GLsizei count, GLenum type, const void* indices, GLsizei instances) {
    const Bind bind = onDraw();
    resolve(kDrawElementsInstanced, real.DrawElementsInstanced)(mode, count, type, indices, instances);
    if (count > 0 && instances > 0) castShadow(bind, true, [&] { resolve(kDrawElementsInstanced, real.DrawElementsInstanced)(mode, count, type, indices, instances); });
    if (count > 0 && instances > 0) castData(bind, [&] { resolve(kDrawElementsInstanced, real.DrawElementsInstanced)(mode, count, type, indices, instances); });
    if (count > 0 && instances > 0) castScan(bind, [&] { resolve(kDrawElementsInstanced, real.DrawElementsInstanced)(mode, count, type, indices, instances); });
    if (count > 0 && instances > 0) castPoint(bind, true, [&] { resolve(kDrawElementsInstanced, real.DrawElementsInstanced)(mode, count, type, indices, instances); });
    unbindBuffers(bind);
}
void drawArraysInstancedDetour(GLenum mode, GLint first, GLsizei count, GLsizei instances) {
    const Bind bind = onDraw();
    resolve(kDrawArraysInstanced, real.DrawArraysInstanced)(mode, first, count, instances);
    if (count > 0 && instances > 0) castShadow(bind, true, [&] { resolve(kDrawArraysInstanced, real.DrawArraysInstanced)(mode, first, count, instances); });
    if (count > 0 && instances > 0) castData(bind, [&] { resolve(kDrawArraysInstanced, real.DrawArraysInstanced)(mode, first, count, instances); });
    if (count > 0 && instances > 0) castScan(bind, [&] { resolve(kDrawArraysInstanced, real.DrawArraysInstanced)(mode, first, count, instances); });
    if (count > 0 && instances > 0) castPoint(bind, true, [&] { resolve(kDrawArraysInstanced, real.DrawArraysInstanced)(mode, first, count, instances); });
    unbindBuffers(bind);
}

// The game may clear the depth buffer mid-frame (before the hand is drawn): take the late capture right before that, while the depth still holds the scene.
void clearDetour(GLbitfield mask) {
    if ((mask & GL_DEPTH_BUFFER_BIT) && gActive.load(std::memory_order_relaxed)) {
        State& st = state();
        if (hasContext(st)) {
            syncFrame(st);
            static std::atomic<int> logged{0};
            if (logged.fetch_add(1) < 40) logf("CLEAR mask=0x%x frame=%u worldDraws=%u target=%u lateDone=%d", mask, st.frame, st.worldDraws, std::min(st.worldPrev[0], st.worldPrev[1]), st.lateDone ? 1 : 0);
            if (!st.lateDone) lateCapture(st, true);
        }
    }
    if (auto f = resolve(kClear, real.Clear)) f(mask);
}
void useProgramDetour(GLuint program) {
    state().tr.program = static_cast<GLint>(program);
    if (auto f = resolve(kUseProgram, real.UseProgram)) f(program);
}
void activeTextureDetour(GLenum texture) {
    state().tr.active = static_cast<GLint>(texture) - static_cast<GLint>(GL_TEXTURE0);
    if (auto f = resolve(kActiveTexture, real.ActiveTexture)) f(texture);
}
void bindTextureDetour(GLenum target, GLuint texture) {
    if (target == GL_TEXTURE_2D) {
        Track& t = state().tr;
        if (t.active >= 0 && t.active < kTrackedUnits) t.bound2d[t.active] = static_cast<GLint>(texture);
    }
    if (auto f = resolve(kBindTexture, real.BindTexture)) f(target, texture);
}
void forgetProgram(GLuint program) {
    State& st = state();
    st.unitsOf.erase(program);
    if (st.lastProgram == program) {
        st.lastProgram = 0;
        st.lastUnits = nullptr;
    }
}
void linkProgramDetour(GLuint program) {
    forgetProgram(program);
    if (auto f = resolve(kLinkProgram, real.LinkProgram)) f(program);
}
void deleteProgramDetour(GLuint program) {
    forgetProgram(program);
    if (auto f = resolve(kDeleteProgram, real.DeleteProgram)) f(program);
}
void programBinaryDetour(GLuint program, GLenum format, const void* binary, GLsizei length) {
    forgetProgram(program);
    if (auto f = resolve(kProgramBinary, real.ProgramBinary)) f(program, format, binary, length);
}
void deleteFramebuffersDetour(GLsizei n, const GLuint* framebuffers) {
    ++state().epoch;
    if (auto f = resolve(kDeleteFramebuffers, real.DeleteFramebuffers)) f(n, framebuffers);
}
void deleteRenderbuffersDetour(GLsizei n, const GLuint* renderbuffers) {
    ++state().epoch;
    if (auto f = resolve(kDeleteRenderbuffers, real.DeleteRenderbuffers)) f(n, renderbuffers);
}
void deleteTexturesDetour(GLsizei n, const GLuint* textures) {
    State& st = state();
    ++st.epoch;
    if (textures && n > 0) {
        for (GLsizei i = 0; i < n; ++i)
            for (GLint& bound : st.tr.bound2d)
                if (bound == static_cast<GLint>(textures[i])) bound = 0;
    }
    if (auto f = resolve(kDeleteTextures, real.DeleteTextures)) f(n, textures);
}
void framebufferTexture2DDetour(GLenum target, GLenum attachment, GLenum textarget, GLuint texture, GLint level) {
    ++state().epoch;
    if (auto f = resolve(kFramebufferTexture2D, real.FramebufferTexture2D)) f(target, attachment, textarget, texture, level);
}
void framebufferTextureLayerDetour(GLenum target, GLenum attachment, GLuint texture, GLint level, GLint layer) {
    ++state().epoch;
    if (auto f = resolve(kFramebufferTextureLayer, real.FramebufferTextureLayer)) f(target, attachment, texture, level, layer);
}
void framebufferRenderbufferDetour(GLenum target, GLenum attachment, GLenum renderbuffertarget, GLuint renderbuffer) {
    ++state().epoch;
    if (auto f = resolve(kFramebufferRenderbuffer, real.FramebufferRenderbuffer)) f(target, attachment, renderbuffertarget, renderbuffer);
}
void texStorage2DDetour(GLenum target, GLsizei levels, GLenum format, GLsizei width, GLsizei height) {
    ++state().epoch;
    if (auto f = resolve(kTexStorage2D, real.TexStorage2D)) f(target, levels, format, width, height);
}
void texImage2DDetour(GLenum target, GLint level, GLint internalformat, GLsizei width, GLsizei height, GLint border, GLenum format, GLenum type, const void* pixels) {
    if (level == 0) ++state().epoch;
    if (auto f = resolve(kTexImage2D, real.TexImage2D)) f(target, level, internalformat, width, height, border, format, type, pixels);
}
void renderbufferStorageDetour(GLenum target, GLenum format, GLsizei width, GLsizei height) {
    ++state().epoch;
    if (auto f = resolve(kRenderbufferStorage, real.RenderbufferStorage)) f(target, format, width, height);
}
void renderbufferStorageMultisampleDetour(GLenum target, GLsizei samples, GLenum format, GLsizei width, GLsizei height) {
    ++state().epoch;
    if (auto f = resolve(kRenderbufferStorageMultisample, real.RenderbufferStorageMultisample)) f(target, samples, format, width, height);
}

void plEndFrame(State& st);
void endFrame(State& st) {
    plEndFrame(st);
    for (int k = 0; k < kKinds; ++k) {
        if (st.lastCaptureSlot[k] >= 0) {
            st.prevSlot[k] = st.lastCaptureSlot[k];
            st.noAny[k] = 0;
        } else if (++st.noAny[k] >= kPrevStaleFrames) {
            st.prevSlot[k] = -1;   // nothing captured for a while (e.g. another world and no late capture possible): do not keep serving an old picture
        }
        if (st.regular[k]) st.noCapture[k] = 0; else ++st.noCapture[k];
        st.regular[k] = false;
        st.lastCaptureSlot[k] = -1;
    }
    if (st.data.created) {
        if (st.data.clearedFrame == st.frame) {
            st.data.write ^= 1;
            st.data.readValid = true;
            st.data.noWrite = 0;
        } else if (++st.data.noWrite >= kPrevStaleFrames) {
            st.data.readValid = false;   // nothing was redrawn for a while (another world, menus): do not show an old picture
        }
    }
    st.worldPrev[1] = st.worldPrev[0];
    st.worldPrev[0] = st.worldDraws;
    st.worldDraws = 0;
    st.lastWorld = st.lateDone = false;
    if (st.haveCurVP) {
        std::memcpy(st.prevVP, st.curVP, sizeof(st.prevVP));
        st.havePrevVP = true;
        st.haveCurVP = false;
    }
    for (int k = 0; k < kKinds; ++k) {
        bool failed = false;
        for (int i = 0; i < kSlots; ++i) failed = failed || st.slot[k][i].own.failed;
        if (failed) {
            if (++st.failedFrames[k] >= 300 && st.retries[k] < 20) {
                ++st.retries[k];
                st.failedFrames[k] = 0;
                for (int i = 0; i < kSlots; ++i) st.slot[k][i].own.failed = false;
            }
        } else {
            st.failedFrames[k] = 0;
        }
    }
    // finished shadow map becomes the one receivers read next frame
    if (st.sh.created && st.sh.clearedFrame == st.frame) {
        st.sh.allReadValid = st.sh.allCreated && st.sh.allFrame == st.frame;   // no transparent casters this frame: receivers get the white fallback
        st.sh.write ^= 1;
        st.sh.readValid = true;
    }
}

void onSwap() {
    if (!gActive.load(std::memory_order_relaxed)) return;
    gFrame.fetch_add(1, std::memory_order_relaxed);
    if (gSwaps.fetch_add(1, std::memory_order_relaxed) == 0) logf("first swap seen: frames are counted per eglSwapBuffers");
    State& st = state();
    if (hasContext(st)) syncFrame(st);
}

// A swap can be reached through several hooks at once (import table, eglGetProcAddress pointer, inline hook of libEGL),
// and one hooked swap can call another. The outermost one counts the frame, nested ones must not.
thread_local bool tInSwap = false;
struct SwapScope {
    bool outer;
    SwapScope() : outer(!tInSwap) {
        if (outer) {
            tInSwap = true;
            onSwap();
        }
    }
    ~SwapScope() {
        if (outer) tInSwap = false;
    }
};

using SwapFn = unsigned (*)(void*, void*);
unsigned eglSwapBuffersDetour(void* display, void* surface) {
    SwapScope scope;
    auto original = reinterpret_cast<SwapFn>(gSwapOrig.load(std::memory_order_acquire));
    return original ? original(display, surface) : 0;
}
using SwapDamageFn = unsigned (*)(void*, void*, void*, int);
std::atomic<void*> gSwapDamageKhrOrig{nullptr}, gSwapDamageExtOrig{nullptr};
unsigned eglSwapBuffersWithDamageKHRDetour(void* display, void* surface, void* rects, int n) {
    SwapScope scope;
    auto original = reinterpret_cast<SwapDamageFn>(gSwapDamageKhrOrig.load(std::memory_order_acquire));
    return original ? original(display, surface, rects, n) : 0;
}
unsigned eglSwapBuffersWithDamageEXTDetour(void* display, void* surface, void* rects, int n) {
    SwapScope scope;
    auto original = reinterpret_cast<SwapDamageFn>(gSwapDamageExtOrig.load(std::memory_order_acquire));
    return original ? original(display, surface, rects, n) : 0;
}
// inline hooks of libEGL itself: they have their own trampolines (the import table "original" is the hooked function)
std::atomic<void*> gSwapInlineOrig{nullptr}, gSwapDamageKhrInlineOrig{nullptr}, gSwapDamageExtInlineOrig{nullptr};
unsigned eglSwapBuffersInlineDetour(void* display, void* surface) {
    SwapScope scope;
    auto original = reinterpret_cast<SwapFn>(gSwapInlineOrig.load(std::memory_order_acquire));
    return original ? original(display, surface) : 0;
}
unsigned eglSwapBuffersWithDamageKHRInlineDetour(void* display, void* surface, void* rects, int n) {
    SwapScope scope;
    auto original = reinterpret_cast<SwapDamageFn>(gSwapDamageKhrInlineOrig.load(std::memory_order_acquire));
    return original ? original(display, surface, rects, n) : 0;
}
unsigned eglSwapBuffersWithDamageEXTInlineDetour(void* display, void* surface, void* rects, int n) {
    SwapScope scope;
    auto original = reinterpret_cast<SwapDamageFn>(gSwapDamageExtInlineOrig.load(std::memory_order_acquire));
    return original ? original(display, surface, rects, n) : 0;
}

struct HookName {
    const char* name;
    void* detour;
};
const HookName kHooks[kSlotCount] = {
    {"glDrawElements", reinterpret_cast<void*>(&drawElementsDetour)},
    {"glDrawArrays", reinterpret_cast<void*>(&drawArraysDetour)},
    {"glDrawElementsInstanced", reinterpret_cast<void*>(&drawElementsInstancedDetour)},
    {"glDrawArraysInstanced", reinterpret_cast<void*>(&drawArraysInstancedDetour)},
    {"glUseProgram", reinterpret_cast<void*>(&useProgramDetour)},
    {"glActiveTexture", reinterpret_cast<void*>(&activeTextureDetour)},
    {"glBindTexture", reinterpret_cast<void*>(&bindTextureDetour)},
    {"glLinkProgram", reinterpret_cast<void*>(&linkProgramDetour)},
    {"glDeleteProgram", reinterpret_cast<void*>(&deleteProgramDetour)},
    {"glProgramBinary", reinterpret_cast<void*>(&programBinaryDetour)},
    {"glDeleteFramebuffers", reinterpret_cast<void*>(&deleteFramebuffersDetour)},
    {"glDeleteRenderbuffers", reinterpret_cast<void*>(&deleteRenderbuffersDetour)},
    {"glDeleteTextures", reinterpret_cast<void*>(&deleteTexturesDetour)},
    {"glFramebufferTexture2D", reinterpret_cast<void*>(&framebufferTexture2DDetour)},
    {"glFramebufferTextureLayer", reinterpret_cast<void*>(&framebufferTextureLayerDetour)},
    {"glFramebufferRenderbuffer", reinterpret_cast<void*>(&framebufferRenderbufferDetour)},
    {"glTexStorage2D", reinterpret_cast<void*>(&texStorage2DDetour)},
    {"glTexImage2D", reinterpret_cast<void*>(&texImage2DDetour)},
    {"glRenderbufferStorage", reinterpret_cast<void*>(&renderbufferStorageDetour)},
    {"glRenderbufferStorageMultisample", reinterpret_cast<void*>(&renderbufferStorageMultisampleDetour)},
    {"glClear", reinterpret_cast<void*>(&clearDetour)},
};

using EglGetProcAddressFn = void* (*)(const char*);
void* eglGetProcAddressDetour(const char* name) {
    auto original = reinterpret_cast<EglGetProcAddressFn>(gEglOrig.load(std::memory_order_acquire));
    if (!original) return nullptr;
    void* address = original(name);
    if (!address || !name) return address;
    for (int i = 0; i < kSlotCount; ++i) {
        if (std::strcmp(name, kHooks[i].name) != 0) continue;
        void* expected = nullptr;
        gOrig[i].compare_exchange_strong(expected, address);
        return kHooks[i].detour;
    }
    if (!std::strcmp(name, "eglSwapBuffersWithDamageKHR")) {
        void* expected = nullptr;
        gSwapDamageKhrOrig.compare_exchange_strong(expected, address);
        return reinterpret_cast<void*>(&eglSwapBuffersWithDamageKHRDetour);
    }
    if (!std::strcmp(name, "eglSwapBuffersWithDamageEXT")) {
        void* expected = nullptr;
        gSwapDamageExtOrig.compare_exchange_strong(expected, address);
        return reinterpret_cast<void*>(&eglSwapBuffersWithDamageEXTDetour);
    }
    if (!std::strcmp(name, "eglSwapBuffers")) {
        void* expected = nullptr;
        gSwapOrig.compare_exchange_strong(expected, address);
        return reinterpret_cast<void*>(&eglSwapBuffersDetour);
    }
    return address;
}

struct SlotPatch {
    void** slot;
    void* original;
    void* detour;
};
std::vector<SlotPatch> gPatches;
void* gInlineTarget = nullptr;
void* gSwapInlineTarget = nullptr;
void* gSwapDamageKhrInlineTarget = nullptr;
void* gSwapDamageExtInlineTarget = nullptr;

int protectionAt(std::uintptr_t address) {
    std::FILE* f = std::fopen("/proc/self/maps", "r");
    if (!f) return PROT_READ;
    char line[4096];
    int prot = 0;
    while (std::fgets(line, sizeof(line), f)) {
        unsigned long long start = 0, end = 0;
        char perms[8] = {};
        if (std::sscanf(line, "%llx-%llx %7s", &start, &end, perms) != 3) continue;
        if (address >= start && address < end) {
            if (perms[0] == 'r') prot |= PROT_READ;
            if (perms[1] == 'w') prot |= PROT_WRITE;
            if (perms[2] == 'x') prot |= PROT_EXEC;
            break;
        }
    }
    std::fclose(f);
    return prot ? prot : PROT_READ;
}

bool writeSlot(void** slot, void* value) {
    const std::uintptr_t page = static_cast<std::uintptr_t>(::sysconf(_SC_PAGESIZE));
    const std::uintptr_t start = reinterpret_cast<std::uintptr_t>(slot) & ~(page - 1);
    const int oldProtection = protectionAt(reinterpret_cast<std::uintptr_t>(slot));
    if (::mprotect(reinterpret_cast<void*>(start), page, PROT_READ | PROT_WRITE) != 0) return false;
    __atomic_store_n(slot, value, __ATOMIC_RELEASE);
    ::mprotect(reinterpret_cast<void*>(start), page, oldProtection);
    return true;
}

std::uintptr_t findModuleBase(const char* soName) {
    std::FILE* f = std::fopen("/proc/self/maps", "r");
    if (!f) return 0;
    char line[4096];
    std::uintptr_t best = 0;
    while (std::fgets(line, sizeof(line), f)) {
        unsigned long long start = 0, end = 0, offset = 0;
        char perms[8] = {};
        if (std::sscanf(line, "%llx-%llx %7s %llx", &start, &end, perms, &offset) != 4) continue;
        char* path = std::strchr(line, '/');
        if (!path) continue;
        char* newline = std::strpbrk(path, "\r\n");
        if (newline) *newline = '\0';
        const char* slash = std::strrchr(path, '/');
        if (!slash || std::strcmp(slash + 1, soName) != 0) continue;
        if (offset == 0 && (best == 0 || start < best)) best = static_cast<std::uintptr_t>(start);
    }
    std::fclose(f);
    return best;
}

#if defined(__aarch64__)
constexpr unsigned kRelGlobDat = 1025;
constexpr unsigned kRelJumpSlot = 1026;
constexpr unsigned kMachine = EM_AARCH64;
#elif defined(__x86_64__)
constexpr unsigned kRelGlobDat = 6;
constexpr unsigned kRelJumpSlot = 7;
constexpr unsigned kMachine = EM_X86_64;
#else
#error "unsupported architecture"
#endif

int patchImport(std::uintptr_t base, const char* name, void* detour, std::atomic<void*>& originalOut) {
    const auto* eh = reinterpret_cast<const ElfW(Ehdr)*>(base);
    if (std::memcmp(eh->e_ident, ELFMAG, SELFMAG) != 0 || eh->e_ident[EI_CLASS] != ELFCLASS64 || eh->e_machine != kMachine) return 0;

    const auto* phdr = reinterpret_cast<const ElfW(Phdr)*>(base + eh->e_phoff);
    std::uintptr_t span = 0;
    const ElfW(Dyn)* dynamic = nullptr;
    for (unsigned i = 0; i < eh->e_phnum; ++i) {
        if (phdr[i].p_type == PT_LOAD) span = std::max<std::uintptr_t>(span, phdr[i].p_vaddr + phdr[i].p_memsz);
        if (phdr[i].p_type == PT_DYNAMIC) dynamic = reinterpret_cast<const ElfW(Dyn)*>(base + phdr[i].p_vaddr);
    }
    if (!dynamic) return 0;

    auto absolute = [&](std::uintptr_t v) { return (v >= base && v < base + span) ? v : base + v; };

    std::uintptr_t jmprel = 0, rela = 0, symtab = 0, strtab = 0;
    std::size_t jmprelSize = 0, relaSize = 0;
    for (const ElfW(Dyn)* d = dynamic; d->d_tag != DT_NULL; ++d) {
        switch (d->d_tag) {
            case DT_JMPREL: jmprel = absolute(d->d_un.d_ptr); break;
            case DT_PLTRELSZ: jmprelSize = d->d_un.d_val; break;
            case DT_RELA: rela = absolute(d->d_un.d_ptr); break;
            case DT_RELASZ: relaSize = d->d_un.d_val; break;
            case DT_SYMTAB: symtab = absolute(d->d_un.d_ptr); break;
            case DT_STRTAB: strtab = absolute(d->d_un.d_ptr); break;
            default: break;
        }
    }
    if (!symtab || !strtab) return 0;

    int patched = 0;
    auto scan = [&](std::uintptr_t table, std::size_t bytes) {
        if (!table || !bytes) return;
        const auto* entries = reinterpret_cast<const ElfW(Rela)*>(table);
        for (std::size_t i = 0; i < bytes / sizeof(ElfW(Rela)); ++i) {
            const unsigned type = ELF64_R_TYPE(entries[i].r_info);
            if (type != kRelGlobDat && type != kRelJumpSlot) continue;
            const auto* symbol = reinterpret_cast<const ElfW(Sym)*>(symtab) + ELF64_R_SYM(entries[i].r_info);
            const char* symbolName = reinterpret_cast<const char*>(strtab) + symbol->st_name;
            if (std::strcmp(symbolName, name) != 0) continue;

            void** slot = reinterpret_cast<void**>(base + entries[i].r_offset);
            void* current = *slot;
            if (current == detour) continue;
            void* expected = nullptr;
            originalOut.compare_exchange_strong(expected, current);
            if (writeSlot(slot, detour)) {
                gPatches.push_back({slot, current, detour});
                ++patched;
            }
        }
    };
    scan(jmprel, jmprelSize);
    scan(rela, relaSize);
    return patched;
}

}

bool installGlHooks() {
    if (gActive.load()) return true;

    void* gles = ::dlopen("libGLESv2.so", RTLD_NOW | RTLD_LOCAL);
    if (!gles) gles = ::dlopen("libGLESv3.so", RTLD_NOW | RTLD_LOCAL);
    if (!gles) {
        return false;
    }
    bool complete = true;
    auto load = [&](auto& fn, const char* name) {
        fn = reinterpret_cast<std::remove_reference_t<decltype(fn)>>(::dlsym(gles, name));
        if (!fn) {
            complete = false;
        }
    };
#define LOAD(n) load(real.n, "gl" #n)
    LOAD(BindFramebuffer); LOAD(FramebufferTexture2D); LOAD(DrawElements); LOAD(DrawArrays); LOAD(DrawElementsInstanced); LOAD(DrawArraysInstanced);
    LOAD(GenTextures); LOAD(DeleteTextures); LOAD(BindTexture); LOAD(TexParameteri); LOAD(TexStorage2D); LOAD(ActiveTexture);
    LOAD(GenFramebuffers); LOAD(BlitFramebuffer); LOAD(CheckFramebufferStatus); LOAD(GetUniformLocation); LOAD(GetUniformiv); LOAD(GetUniformfv);
    LOAD(GetIntegerv); LOAD(IsEnabled); LOAD(Enable); LOAD(Disable); LOAD(GetError);
    LOAD(GetTexLevelParameteriv); LOAD(GetRenderbufferParameteriv); LOAD(BindRenderbuffer); LOAD(GetFramebufferAttachmentParameteriv);
    LOAD(UseProgram); LOAD(LinkProgram); LOAD(DeleteProgram); LOAD(DeleteFramebuffers); LOAD(DeleteRenderbuffers);
    LOAD(FramebufferTextureLayer); LOAD(FramebufferRenderbuffer); LOAD(TexImage2D); LOAD(RenderbufferStorage); LOAD(RenderbufferStorageMultisample); LOAD(ReadBuffer);
    LOAD(Uniform4f); LOAD(Viewport); LOAD(Clear); LOAD(ClearDepthf); LOAD(DepthMask); LOAD(DepthFunc); LOAD(DrawBuffers); LOAD(PolygonOffset); LOAD(GetFloatv); LOAD(ClearColor); LOAD(ColorMask); LOAD(GetBooleanv);
#undef LOAD
    real.ProgramBinary = reinterpret_cast<decltype(real.ProgramBinary)>(::dlsym(gles, "glProgramBinary"));
    real.Scissor = reinterpret_cast<decltype(real.Scissor)>(::dlsym(gles, "glScissor"));
    real.UniformMatrix4fv = reinterpret_cast<decltype(real.UniformMatrix4fv)>(::dlsym(gles, "glUniformMatrix4fv"));
    real.ClearBufferfv = reinterpret_cast<decltype(real.ClearBufferfv)>(::dlsym(gles, "glClearBufferfv"));
    real.GetProgramiv = reinterpret_cast<decltype(real.GetProgramiv)>(::dlsym(gles, "glGetProgramiv"));
    real.GetActiveUniform = reinterpret_cast<decltype(real.GetActiveUniform)>(::dlsym(gles, "glGetActiveUniform"));
    real.GetProgramInterfaceiv = reinterpret_cast<decltype(real.GetProgramInterfaceiv)>(::dlsym(gles, "glGetProgramInterfaceiv"));
    real.Enablei = reinterpret_cast<decltype(real.Enablei)>(::dlsym(gles, "glEnablei"));
    real.Disablei = reinterpret_cast<decltype(real.Disablei)>(::dlsym(gles, "glDisablei"));
    real.IsEnabledi = reinterpret_cast<decltype(real.IsEnabledi)>(::dlsym(gles, "glIsEnabledi"));
    if (!real.Enablei) real.Enablei = reinterpret_cast<decltype(real.Enablei)>(::dlsym(gles, "glEnableiEXT"));
    if (!real.Disablei) real.Disablei = reinterpret_cast<decltype(real.Disablei)>(::dlsym(gles, "glDisableiEXT"));
    if (!real.IsEnabledi) real.IsEnabledi = reinterpret_cast<decltype(real.IsEnabledi)>(::dlsym(gles, "glIsEnablediEXT"));
    real.DepthRangef = reinterpret_cast<decltype(real.DepthRangef)>(::dlsym(gles, "glDepthRangef"));
    real.GenBuffers = reinterpret_cast<decltype(real.GenBuffers)>(::dlsym(gles, "glGenBuffers"));
    real.BindBuffer = reinterpret_cast<decltype(real.BindBuffer)>(::dlsym(gles, "glBindBuffer"));
    real.BufferData = reinterpret_cast<decltype(real.BufferData)>(::dlsym(gles, "glBufferData"));
    real.ReadPixels = reinterpret_cast<decltype(real.ReadPixels)>(::dlsym(gles, "glReadPixels"));
    real.MapBufferRange = reinterpret_cast<decltype(real.MapBufferRange)>(::dlsym(gles, "glMapBufferRange"));
    real.UnmapBuffer = reinterpret_cast<decltype(real.UnmapBuffer)>(::dlsym(gles, "glUnmapBuffer"));
    if (!complete) return false;

    gGetCurrentContext = reinterpret_cast<void* (*)()>(::dlsym(RTLD_DEFAULT, "eglGetCurrentContext"));
    gGetCurrentSurface = reinterpret_cast<void* (*)(int)>(::dlsym(RTLD_DEFAULT, "eglGetCurrentSurface"));
    int gotSlots = 0;
    bool eglViaGot = false, swapViaGot = false;
    const std::uintptr_t base = findModuleBase("libminecraftpe.so");
    if (base) {
        for (int i = 0; i < kSlotCount; ++i) {
            const int patched = patchImport(base, kHooks[i].name, kHooks[i].detour, gOrig[i]);
            if (i <= kDrawArraysInstanced) gotSlots += patched;
        }
        swapViaGot = patchImport(base, "eglSwapBuffers", reinterpret_cast<void*>(&eglSwapBuffersDetour), gSwapOrig) > 0;
        const int damageKhr = patchImport(base, "eglSwapBuffersWithDamageKHR", reinterpret_cast<void*>(&eglSwapBuffersWithDamageKHRDetour), gSwapDamageKhrOrig);
        const int damageExt = patchImport(base, "eglSwapBuffersWithDamageEXT", reinterpret_cast<void*>(&eglSwapBuffersWithDamageEXTDetour), gSwapDamageExtOrig);
        logf("install: GOT swap=%d damageKHR=%d damageEXT=%d draw slots=%d", swapViaGot ? 1 : 0, damageKhr, damageExt, gotSlots);
        eglViaGot = patchImport(base, "eglGetProcAddress", reinterpret_cast<void*>(&eglGetProcAddressDetour), gEglOrig) > 0;
    }

    bool eglInline = false;
    if (!eglViaGot) {
        void* egl = ::dlsym(RTLD_DEFAULT, "eglGetProcAddress");
        if (egl) {
            void* original = nullptr;
            if (pl::memory::hook(egl, reinterpret_cast<void*>(&eglGetProcAddressDetour), &original) == 0 && original) {
                gEglOrig.store(original);
                gInlineTarget = egl;
                eglInline = true;
            }
        }
    }
    // Always hook libEGL's swap functions too, not only when the import table patch failed: some launchers load the mod after
    // the game already resolved its swap pointers, and the game may present from Java (GLSurfaceView) where no import of
    // libminecraftpe.so is involved. Without a swap signal the shadow map was never cleared and piled up old occluders.
    bool swapInline = false, damageKhrInline = false, damageExtInline = false;
    {
        void* swap = ::dlsym(RTLD_DEFAULT, "eglSwapBuffers");
        void* original = nullptr;
        if (swap && pl::memory::hook(swap, reinterpret_cast<void*>(&eglSwapBuffersInlineDetour), &original) == 0 && original) {
            gSwapInlineOrig.store(original);
            gSwapInlineTarget = swap;
            swapInline = true;
        }
        void* khr = ::dlsym(RTLD_DEFAULT, "eglSwapBuffersWithDamageKHR");
        original = nullptr;
        if (khr && khr != swap && pl::memory::hook(khr, reinterpret_cast<void*>(&eglSwapBuffersWithDamageKHRInlineDetour), &original) == 0 && original) {
            gSwapDamageKhrInlineOrig.store(original);
            gSwapDamageKhrInlineTarget = khr;
            damageKhrInline = true;
        }
        void* ext = ::dlsym(RTLD_DEFAULT, "eglSwapBuffersWithDamageEXT");
        original = nullptr;
        if (ext && ext != swap && ext != khr && pl::memory::hook(ext, reinterpret_cast<void*>(&eglSwapBuffersWithDamageEXTInlineDetour), &original) == 0 && original) {
            gSwapDamageExtInlineOrig.store(original);
            gSwapDamageExtInlineTarget = ext;
            damageExtInline = true;
        }
        logf("install: inline swap=%d damageKHR=%d damageEXT=%d (libEGL eglSwapBuffers=%p)", swapInline ? 1 : 0, damageKhrInline ? 1 : 0, damageExtInline ? 1 : 0, swap);
    }

    if (!swapViaGot && !swapInline && !damageKhrInline && !damageExtInline) {
        return false;
    }
    if (gotSlots == 0 && !eglViaGot && !eglInline) {
        return false;
    }
    gActive.store(true);
    return true;
}

void removeGlHooks() {
    if (!gActive.exchange(false)) return;
    for (const SlotPatch& p : gPatches) {
        if (*p.slot == p.detour) (void)writeSlot(p.slot, p.original);
    }
    gPatches.clear();
    if (gInlineTarget) {
        (void)pl::memory::unhook(gInlineTarget, reinterpret_cast<void*>(&eglGetProcAddressDetour));
        gInlineTarget = nullptr;
    }
    if (gSwapInlineTarget) {
        (void)pl::memory::unhook(gSwapInlineTarget, reinterpret_cast<void*>(&eglSwapBuffersInlineDetour));
        gSwapInlineTarget = nullptr;
    }
    if (gSwapDamageKhrInlineTarget) {
        (void)pl::memory::unhook(gSwapDamageKhrInlineTarget, reinterpret_cast<void*>(&eglSwapBuffersWithDamageKHRInlineDetour));
        gSwapDamageKhrInlineTarget = nullptr;
    }
    if (gSwapDamageExtInlineTarget) {
        (void)pl::memory::unhook(gSwapDamageExtInlineTarget, reinterpret_cast<void*>(&eglSwapBuffersWithDamageEXTInlineDetour));
        gSwapDamageExtInlineTarget = nullptr;
    }
}

bool glHooksActive() { return gActive.load(); }

}
