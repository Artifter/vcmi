/*
 * MetalFxUpscaler.h, part of VCMI engine
 *
 * Authors: listed in file AUTHORS in main folder
 *
 * License: GNU General Public License v2.0 or later
 * Full text of license available in license.txt file, in main folder
 *
 */
#pragma once

#include "ScreenUpscaler.h"

namespace MetalFxBridge
{
class SpatialScaler;
}

/// Apple MetalFX spatial scaler - Apple's own single-frame upscaler, tuned for Apple GPUs.
///
/// Works with SDL's native "metal" render driver (the default on macOS / iOS), which exposes the
/// MTLCommandQueue and the MTLTexture behind every SDL_Texture - SDL newer than 3.4 is needed for
/// that, otherwise this upscaler is compiled out and reports itself as unsupported. The upscale is
/// encoded into its own command buffer on SDL's queue, which runs in commit order between SDL's
/// frame composition and its final draw to the window.
///
/// The Metal code itself lives in MetalFxBridge.mm.
class MetalFxUpscaler final : public ScreenUpscaler
{
	std::unique_ptr<MetalFxBridge::SpatialScaler> scaler;

	explicit MetalFxUpscaler(SDL_Renderer * renderer);
	bool initialize();

protected:
	bool upscale(SDL_Texture * source, const Point & sourceSize, SDL_Texture * target, const Point & targetSize) override;

public:
	~MetalFxUpscaler() override;

	const char * name() const override { return "MetalFX spatial"; }

	/// Whether this build, OS and the system's GPU support MetalFX. Usable before creating a renderer.
	static bool isSupported();

	/// Null when the renderer is not the Metal renderer or MetalFX is unavailable
	static std::unique_ptr<ScreenUpscaler> create(SDL_Renderer * renderer);
};
