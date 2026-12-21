/*
 * SharpPixelsUpscaler.h, part of VCMI engine
 *
 * Authors: listed in file AUTHORS in main folder
 *
 * License: GNU General Public License v2.0 or later
 * Full text of license available in license.txt file, in main folder
 *
 */
#pragma once

#include "ScreenUpscaler.h"

/// "Sharp bilinear" scaling for pixel art: the frame is first enlarged by the largest whole
/// factor that fits with nearest-neighbour sampling, so every source pixel becomes an exact block,
/// and only the remaining fractional step to the window size is filtered. Pixels stay crisp
/// without the uneven, jagged look of plain nearest-neighbour at non-integer scales.
///
/// Uses only SDL's built-in scale modes, so it works with every render driver.
class SharpPixelsUpscaler final : public ScreenUpscaler
{
	SDL_Texture * integerTexture = nullptr;
	Point integerSize;

	explicit SharpPixelsUpscaler(SDL_Renderer * renderer);

protected:
	bool upscale(SDL_Texture * source, const Point & sourceSize, SDL_Texture * target, const Point & targetSize) override;

public:
	~SharpPixelsUpscaler() override;

	const char * name() const override { return "sharp pixels"; }

	static std::unique_ptr<ScreenUpscaler> create(SDL_Renderer * renderer);
};
