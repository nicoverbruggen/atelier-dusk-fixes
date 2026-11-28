// SPDX-License-Identifier: MIT
#include "ssaa_policy.h"

#include <array>

#include "../../core/highres.h"
#include "../../core/hook_util.h"
#include "../../core/log.h"
#include "../../core/supersample.h"
#include "../../core/util.h"

namespace atfix {
extern Log log;

namespace {

using CreateTarget = void* (STDMETHODCALLTYPE*)(void*, UINT, UINT, UINT,
                                                UINT, UINT, UINT);
CreateTarget originalCreateTarget = nullptr;
const BYTE* captureCaller = nullptr;

void* STDMETHODCALLTYPE createTarget(void* owner, UINT width, UINT height,
                                     UINT levels, UINT format, UINT sampleMode,
                                     UINT formatVariant) {
  const bool resized = duskReturnAddress() == captureCaller &&
                       highResFullTargetSize(width, height);
  void* target = originalCreateTarget(owner, width, height, levels, format,
                                      sampleMode, formatVariant);
  if (resized && target)
    log("SSAA: frame capture allocated at ", std::dec, width, "x", height);
  return target;
}

// The main render size, which is what this engine composites into. highres.cpp
// is its sole owner.
bool substitutionDestSize(unsigned int* width, unsigned int* height) {
  return highResMainSize(width, height);
}

// ASK THE TARGET THAT IS ACTUALLY BOUND, every time. A size cached when the swap
// chain was created is wrong the moment anything resizes the buffers, and
// reading it once is what put Ayesha's gameplay in the top-left corner of its own
// window: the composite was clamped to the size the back buffer had at startup
// while the buffer itself had since grown.
bool compositeViewportSize(ID3D11DeviceContext* context, unsigned int* width,
                           unsigned int* height) {
  return ssaaBoundColorTargetSize(context, width, height);
}

}  // namespace

void installPhyreCaptureSize(BYTE* base, uint8_t build) {
  // The manager stores this allocator's result at +0x268. Other calls to
  // the same allocator build the scene and blur targets.
  const bool english = build == BuildEnglish;
  BYTE* allocator = base + (english ? 0x55c380 : 0x57e880);
  // The thunk jumps to the allocator with the manager's return address (call + 5).
  const BYTE* call = base + (english ? 0x512f2 : 0x51a02);
  constexpr std::array<BYTE, 16> prologue = {
    0x48, 0x83, 0xec, 0x58, 0x8b, 0x84, 0x24, 0x90,
    0x00, 0x00, 0x00, 0xc6, 0x44, 0x24, 0x48, 0x00,
  };
  constexpr std::array<BYTE, 13> englishCall = {
    0xe8, 0xee, 0xd5, 0xfb, 0xff, 0x49, 0x89, 0x84,
    0x24, 0x68, 0x02, 0x00, 0x00,
  };
  constexpr std::array<BYTE, 13> multilingualCall = {
    0xe8, 0x3a, 0xa5, 0xfb, 0xff, 0x49, 0x89, 0x84,
    0x24, 0x68, 0x02, 0x00, 0x00,
  };
  if (!matches(allocator, prologue) ||
      !matches(call, english ? englishCall : multilingualCall)) {
    log("SSAA: frame capture allocator or call site differs; skipping capture fix");
    return;
  }
  captureCaller = call + 5;
  if (!installMinHookDetour(allocator, reinterpret_cast<void*>(&createTarget),
                            reinterpret_cast<void**>(&originalCreateTarget)))
    log("SSAA: could not install the frame capture size fix");
}

const SsaaPolicy& phyreSsaaPolicy() {
  static const SsaaPolicy policy = {
    ssaaConfigured,
    substitutionDestSize,
    compositeViewportSize,
    ssaaNoPolicy().clampPresentSize,   // no swap-chain clamp on this route
    ssaaNoPolicy().fitOutputWindow,
    false,  // no swap-chain clamp, so no DXGI resize hooks
    true,   // the scene test tags the host, and the tag is required
    true,   // without the high-resolution fix nothing is ever enlarged
  };
  return policy;
}

}  // namespace atfix
