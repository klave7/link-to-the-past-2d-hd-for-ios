#pragma once
// Shader-source bridge. Graphics calls and shader effects remain unchanged.
// ES 3.2 provides indexed blend/color masks used by the HD-2D renderer.
// This conversion alone does not make the renderer GLES-compatible.
#include <string>
#include <string_view>

namespace hd2d {
inline std::string ShaderSourceForApi(std::string_view source, bool gles) {
  constexpr std::string_view desktop = "#version 330 core";
  if (!gles || source.compare(0, desktop.size(), desktop) != 0)
    return std::string(source);
  const auto newline = source.find('\n');
  if (newline == std::string_view::npos)
    return std::string(source);
  std::string converted =
      "#version 300 es\n"
      "precision highp float;\n"
      "precision highp int;\n"
      "precision highp sampler2D;\n"
      "precision highp sampler2DShadow;\n"
      "precision highp sampler2DArrayShadow;\n";
  converted.append(source.substr(newline + 1));
  // GLES does not allow uniform initializers; the effects pass always sets
  // uTint explicitly before drawing. Integer literals in mixed vector
  // arithmetic require explicit float types in GLES.
  auto replace_exact = [&](std::string_view from, std::string_view to) {
    if (const auto pos = converted.find(from); pos != std::string::npos)
      converted.replace(pos, from.size(), to);
  };
  replace_exact("uniform vec3 uTint = vec3(1);", "uniform vec3 uTint;");
  replace_exact("f = f * f * (3 - 2 * f);", "f = f * f * (3.0 - 2.0 * f);");
  return converted;
}
} // namespace hd2d
