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

/// Apple MetalFX spatial scaler - Apple's own single-frame upscaler, tuned for Apple GPUs.
///
/// Works with SDL's native "metal" render driver (the default on macOS / iOS), which exposes the
/// MTLCommandQueue and the MTLTexture behind every SDL_Texture. The upscale is encoded into its
/// own command buffer on that same queue, which runs in commit order between SDL's frame
/// composition and its final draw to the window.
///
/// Needs macOS 13 / iOS 16 or newer; only compiled on Apple platforms.
class MetalFxUpscaler final : public ScreenUpscaler
{
	struct Impl;
	std::unique_ptr<Impl> impl;

	explicit MetalFxUpscaler(SDL_Renderer * renderer);
	bool initialize();

protected:
	bool upscale(SDL_Texture * source, const Point & sourceSize, SDL_Texture * target, const Point & targetSize) override;

public:
	~MetalFxUpscaler() override;

	const char * name() const override { return "MetalFX spatial"; }

	/// Whether this OS and the system's default GPU support MetalFX. Usable before creating a renderer.
	static bool isSupported();

	/// Null when the renderer is not the Metal renderer or MetalFX is unavailable
	static std::unique_ptr<ScreenUpscaler> create(SDL_Renderer * renderer);
};
