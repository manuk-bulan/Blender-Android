// Rewrites the engine's "#version 320 es" shaders for OpenGL ES 3.1 GPUs that have the 3.2
// features as extensions. No Android dependencies, so it can be tested on a PC.
#pragma once
#include <stddef.h>
#include <string.h>

constexpr char kOldVersion[] = "#version 320 es";
// "enable" only warns when an extension is missing.
constexpr char kNewVersion[] =
    "#version 310 es\n"
    "#extension GL_ANDROID_extension_pack_es31a : enable\n"
    "#extension GL_EXT_geometry_shader : enable\n"
    "#extension GL_OES_geometry_shader : enable\n"
    "#extension GL_EXT_gpu_shader5 : enable\n"
    "#extension GL_OES_gpu_shader5 : enable\n"
    "#extension GL_EXT_shader_io_blocks : enable\n"
    "#extension GL_OES_shader_io_blocks : enable\n"
    "#extension GL_EXT_texture_buffer : enable\n"
    "#extension GL_OES_texture_buffer : enable\n"
    "#extension GL_EXT_texture_cube_map_array : enable\n"
    "#extension GL_OES_texture_cube_map_array : enable\n"
    "#extension GL_OES_shader_image_atomic : enable\n"
    "#extension GL_OES_sample_variables : enable\n"
    "#extension GL_OES_shader_multisample_interpolation : enable\n"
    "#extension GL_OES_texture_storage_multisample_2d_array : enable\n";

constexpr size_t kShaderGrowth = sizeof(kNewVersion);

inline void blankLine(char *text, const char *line) {
  for (char *p = text; (p = strstr(p, line)) != nullptr;) {
    for (size_t i = 0; line[i]; i++) {
      *p++ = ' ';
    }
  }
}

// `out` must hold strlen(in) + kShaderGrowth bytes. Returns false, leaving `out` alone, if the
// source does not start with the expected version line.
inline bool downgradeShader(const char *in, char *out, bool textureBuffer, bool cubeArray) {
  const size_t oldLength = sizeof(kOldVersion) - 1, newLength = sizeof(kNewVersion) - 1;
  if (strncmp(in, kOldVersion, oldLength) != 0) {
    return false;
  }
  in += oldLength;
  if (*in == '\n') {
    in++;
  }
  memcpy(out, kNewVersion, newLength);
  memcpy(out + newLength, in, strlen(in) + 1);
  // These declarations alone would break every shader on a GPU without the type.
  if (!textureBuffer) {
    blankLine(out, "precision highp samplerBuffer;");
    blankLine(out, "precision highp usamplerBuffer;");
    blankLine(out, "precision highp isamplerBuffer;");
  }
  if (!cubeArray) {
    blankLine(out, "precision highp samplerCubeArray;");
  }
  return true;
}
