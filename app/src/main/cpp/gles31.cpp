#include "gles31.h"

#include <EGL/egl.h>
#include <GLES3/gl31.h>
#include <android/log.h>
#include <dlfcn.h>
#include <stdio.h>
#include <stdlib.h>

#include "shader_compat.h"
#include "slots.h"

#define LOG(...) __android_log_print(ANDROID_LOG_INFO, "BlenderGles", __VA_ARGS__)

namespace {

// The engine calls OpenGL through libepoxy's exported function pointers.
void *engineLib;
bool active = false, checked = false, textureBuffer = false, cubeArray = false;

// Functions that are core in ES 3.2 but extensions in 3.1.
const char *const kNewFunctions[] = {
    "BlendBarrier", "BlendEquationSeparatei", "BlendEquationi", "BlendFuncSeparatei", "BlendFunci",
    "ColorMaski", "CopyImageSubData", "DebugMessageCallback", "DebugMessageControl", "DebugMessageInsert",
    "Disablei", "DrawElementsBaseVertex", "DrawElementsInstancedBaseVertex", "DrawRangeElementsBaseVertex",
    "Enablei", "FramebufferTexture", "GetDebugMessageLog", "GetGraphicsResetStatus", "GetObjectLabel",
    "GetObjectPtrLabel", "GetPointerv", "GetSamplerParameterIiv", "GetSamplerParameterIuiv",
    "GetTexParameterIiv", "GetTexParameterIuiv", "GetnUniformfv", "GetnUniformiv", "GetnUniformuiv",
    "IsEnabledi", "MinSampleShading", "ObjectLabel", "ObjectPtrLabel", "PatchParameteri", "PopDebugGroup",
    "PrimitiveBoundingBox", "PushDebugGroup", "ReadnPixels", "SamplerParameterIiv", "SamplerParameterIuiv",
    "TexBuffer", "TexBufferRange", "TexParameterIiv", "TexParameterIuiv", "TexStorage3DMultisample"};

intptr_t missingFunction() { return 0; }

void setPointer(const char *name, void *function) { setEpoxy(engineLib, name, function); }

bool hasExtension(const char *name) {
  GLint count = 0;
  glGetIntegerv(GL_NUM_EXTENSIONS, &count);
  for (GLint i = 0; i < count; i++) {
    const char *extension = reinterpret_cast<const char *>(glGetStringi(GL_EXTENSIONS, i));
    if (extension && strcmp(extension, name) == 0) {
      return true;
    }
  }
  return false;
}

void shaderSource(GLuint shader, GLsizei count, const GLchar *const *strings, const GLint *lengths) {
  if (!checked) {
    checked = true;
    textureBuffer = hasExtension("GL_EXT_texture_buffer") || hasExtension("GL_OES_texture_buffer");
    cubeArray = hasExtension("GL_EXT_texture_cube_map_array") || hasExtension("GL_OES_texture_cube_map_array");
    LOG("%s, texture buffer %d, cube array %d", glGetString(GL_VERSION), textureBuffer, cubeArray);
  }
  size_t size = 1;
  for (GLsizei i = 0; i < count; i++) {
    size += lengths && lengths[i] >= 0 ? size_t(lengths[i]) : strlen(strings[i]);
  }
  char *joined = static_cast<char *>(malloc(size));
  char *result = static_cast<char *>(malloc(size + kShaderGrowth));
  if (joined && result) {
    char *p = joined;
    for (GLsizei i = 0; i < count; i++) {
      const size_t n = lengths && lengths[i] >= 0 ? size_t(lengths[i]) : strlen(strings[i]);
      memcpy(p, strings[i], n);
      p += n;
    }
    *p = '\0';
    const GLchar *source = downgradeShader(joined, result, textureBuffer, cubeArray) ? result : joined;
    glShaderSource(shader, 1, &source, nullptr);
  }
  else {
    glShaderSource(shader, count, strings, lengths);
  }
  free(joined);
  free(result);
}

void activate() {
  active = true;
  LOG("no OpenGL ES 3.2, using 3.1 with extensions");
  static const char *const suffixes[] = {"EXT", "OES", "KHR"};
  for (const char *function : kNewFunctions) {
    void *address = nullptr;
    char name[96];
    for (const char *suffix : suffixes) {
      snprintf(name, sizeof(name), "gl%s%s", function, suffix);
      address = address ? address : reinterpret_cast<void *>(eglGetProcAddress(name));
    }
    snprintf(name, sizeof(name), "gl%s", function);
    // Without an entry libepoxy would abort the app.
    setPointer(name, address ? address : reinterpret_cast<void *>(missingFunction));
  }
  setPointer("glShaderSource", reinterpret_cast<void *>(shaderSource));
}

EGLContext createContext(EGLDisplay display, EGLConfig config, EGLContext share, const EGLint *attributes) {
  if (!active) {
    EGLContext context = eglCreateContext(display, config, share, attributes);
    if (context != EGL_NO_CONTEXT) {
      return context;
    }
    LOG("OpenGL ES 3.2 context refused: 0x%x", eglGetError());
  }
  const EGLint es31[] = {EGL_CONTEXT_MAJOR_VERSION, 3, EGL_CONTEXT_MINOR_VERSION, 1, EGL_NONE};
  EGLContext context = eglCreateContext(display, config, share, es31);
  if (context != EGL_NO_CONTEXT && !active) {
    activate();
  }
  return context;
}

}  // namespace

void installGles31Fallback(void *lib) {
  engineLib = lib;
  setPointer("eglCreateContext", reinterpret_cast<void *>(createContext));
}
