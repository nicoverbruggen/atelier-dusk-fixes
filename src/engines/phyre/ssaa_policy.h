// SPDX-License-Identifier: MIT
#pragma once

#include <cstdint>

#include "../../core/supersample_policy.h"

// Ayesha's answers to the questions in supersample_policy.h.
//
// This engine pins several full-screen scene targets at 1920x1080 whatever
// resolution is selected, so supersampling here means enlarging them (highres.cpp
// does that) and owning the resolve: the mod box-filters the enlarged scene down
// and substitutes the result at the composite's sample. There is no swap-chain
// clamp on this route, and the two clamp entries are the inactive policy's
// no-ops rather than anything of Ayesha's own.
namespace atfix {

const SsaaPolicy& phyreSsaaPolicy();

// PeFrameCapture binds capTexture to the manager's frame capture target.
// The main menu and shop request a separate capture through Ipu. Ipu binds
// its own target to rttTexture, then samples it as colorMap. Both targets
// use the same allocator, which records the dimensions in the wrapper that supplies
// the copy rectangles. At 1080p, resizing only the D3D texture leaves a
// 1920x1080 copy in a 2880x1620 or 3840x2160 target. Sampling the whole
// target then shows the copy in the upper left.
//
// Give each capture the same dimensions at both layers. With unequal
// rectangles the engine samples the full source in normalized coordinates
// and draws across the destination. This also covers an offscreen source
// whose own wrapper still reports 1080p. The game's swap chain requests
// DXGI_USAGE_SHADER_INPUT, so the back buffer can supply that sample too.
void installPhyreCaptureSize(BYTE* base, uint8_t build);

}  // namespace atfix
