// Metal renderer options Assassin's Creed III uses on every host.
#pragma once

#include <cstdlib>
#include <string>

namespace ac3 {

// Prebuild recorded pipelines in both modes. For unseen effects the default
// waits for an accurate draw. Background compilation may use a stand-in.
// Explicit developer options follow the saved preference.
inline constexpr bool kBackgroundByDefault = false;

inline void ConfigureShaders(bool background = kBackgroundByDefault) {
  // With the phone's default fast occlusion queries the engine culls by guessed counts: at the
  // temple entrance, whole frames lose the rock and ground and show the sky through them (35
  // still captures: up to 27,827 of 36,864 pixels change between frames; strict at most 982).
  std::string options = "--async_shader_compilation=";
  options += background ? "true" : "false";
  options += " --metal_prebuild_stored_pipelines=true --occlusion_query=strict";
  if (const char* given = std::getenv("REX_METAL_OPTIONS"); given && *given) {
    options += std::string(" ") + given;
  }
  setenv("REX_METAL_OPTIONS", options.c_str(), 1);
}

}  // namespace ac3
