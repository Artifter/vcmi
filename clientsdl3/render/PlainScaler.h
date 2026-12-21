/*
 * PlainScaler.h, part of VCMI engine
 *
 * Authors: listed in file AUTHORS in main folder
 *
 * License: GNU General Public License v2.0 or later
 * Full text of license available in license.txt file, in main folder
 *
 */
#pragma once

#include "ScreenUpscaler.h"

/// No upscaling of its own - plain filtered scaling. Used when the player picked no screen
/// upscaler but the frame must be shrunk a lot, so that it gets ScreenUpscaler's multi-step
/// downscaling.
class PlainScaler final : public ScreenUpscaler
{
protected:
	bool upscale(SDL_Texture * source, const Point & sourceSize, SDL_Texture * target, const Point & targetSize) override;

public:
	explicit PlainScaler(SDL_Renderer * renderer);

	const char * name() const override { return "bilinear"; }
};
