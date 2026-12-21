/*
 * SharpPixelsUpscaler.cpp, part of VCMI engine
 *
 * Authors: listed in file AUTHORS in main folder
 *
 * License: GNU General Public License v2.0 or later
 * Full text of license available in license.txt file, in main folder
 *
 */
#include "StdInc.h"
#include "SharpPixelsUpscaler.h"

#include <SDL3/SDL.h>

SharpPixelsUpscaler::SharpPixelsUpscaler(SDL_Renderer * renderer)
	: ScreenUpscaler(renderer)
{
}

SharpPixelsUpscaler::~SharpPixelsUpscaler()
{
	if(integerTexture)
		SDL_DestroyTexture(integerTexture);
}

std::unique_ptr<ScreenUpscaler> SharpPixelsUpscaler::create(SDL_Renderer * renderer)
{
	logGlobal->info("Sharp pixels upscaling enabled");
	return std::unique_ptr<ScreenUpscaler>(new SharpPixelsUpscaler(renderer));
}

bool SharpPixelsUpscaler::upscale(SDL_Texture * source, const Point & sourceSize, SDL_Texture * target, const Point & targetSize)
{
	// largest whole factor that does not exceed the window in either direction
	const int factor = std::max(1, std::min(targetSize.x / sourceSize.x, targetSize.y / sourceSize.y));
	const Point requiredSize(sourceSize.x * factor, sourceSize.y * factor);

	if(!integerTexture || integerSize != requiredSize)
	{
		if(integerTexture)
			SDL_DestroyTexture(integerTexture);

		integerSize = requiredSize;
		integerTexture = SDL_CreateTexture(renderer, SDL_PIXELFORMAT_ARGB8888, SDL_TEXTUREACCESS_TARGET, requiredSize.x, requiredSize.y);
		if(!integerTexture)
		{
			logGlobal->error("Failed to create %dx%d sharp pixels target: %s", requiredSize.x, requiredSize.y, SDL_GetError());
			integerSize = Point();
			return false;
		}
		SDL_SetTextureBlendMode(integerTexture, SDL_BLENDMODE_NONE);
		SDL_SetTextureScaleMode(integerTexture, SDL_SCALEMODE_LINEAR);
	}

	// whole-factor enlargement: each source pixel becomes an exact factor x factor block
	SDL_SetTextureScaleMode(source, SDL_SCALEMODE_NEAREST);
	SDL_SetRenderTarget(renderer, integerTexture);
	SDL_RenderTexture(renderer, source, nullptr, nullptr);

	// the remaining step (less than 2x) is filtered, which only softens the block edges
	SDL_SetRenderTarget(renderer, target);
	SDL_RenderTexture(renderer, integerTexture, nullptr, nullptr);
	return true;
}
