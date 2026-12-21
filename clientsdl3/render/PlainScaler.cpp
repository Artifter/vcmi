/*
 * PlainScaler.cpp, part of VCMI engine
 *
 * Authors: listed in file AUTHORS in main folder
 *
 * License: GNU General Public License v2.0 or later
 * Full text of license available in license.txt file, in main folder
 *
 */
#include "StdInc.h"
#include "PlainScaler.h"

#include <SDL3/SDL.h>

PlainScaler::PlainScaler(SDL_Renderer * renderer)
	: ScreenUpscaler(renderer)
{
}

bool PlainScaler::upscale(SDL_Texture * source, const Point &, SDL_Texture * target, const Point &)
{
	SDL_SetTextureScaleMode(source, SDL_SCALEMODE_LINEAR);
	SDL_SetRenderTarget(renderer, target);
	SDL_RenderTexture(renderer, source, nullptr, nullptr);
	SDL_SetTextureScaleMode(source, SDL_SCALEMODE_NEAREST);
	return true;
}
