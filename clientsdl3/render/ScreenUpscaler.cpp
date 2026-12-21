/*
 * ScreenUpscaler.cpp, part of VCMI engine
 *
 * Authors: listed in file AUTHORS in main folder
 *
 * License: GNU General Public License v2.0 or later
 * Full text of license available in license.txt file, in main folder
 *
 */
#include "StdInc.h"
#include "ScreenUpscaler.h"

#include <SDL3/SDL.h>

ScreenUpscaler::ScreenUpscaler(SDL_Renderer * renderer)
	: renderer(renderer)
{
}

ScreenUpscaler::~ScreenUpscaler()
{
	// owners destroy the upscaler before the renderer, which would otherwise free these itself
	if(frameTexture)
		SDL_DestroyTexture(frameTexture);
	if(upscaledTexture)
		SDL_DestroyTexture(upscaledTexture);
	for(auto & step : halvingChain)
		SDL_DestroyTexture(step.first);
}

bool ScreenUpscaler::ensureTexture(SDL_Texture *& texture, Point & currentSize, const Point & requiredSize)
{
	if(texture && currentSize == requiredSize)
		return true;

	if(texture)
		SDL_DestroyTexture(texture);

	currentSize = requiredSize;
	texture = SDL_CreateTexture(renderer, SDL_PIXELFORMAT_ARGB8888, SDL_TEXTUREACCESS_TARGET, requiredSize.x, requiredSize.y);
	if(!texture)
	{
		logGlobal->error("Failed to create %dx%d upscaling target: %s", requiredSize.x, requiredSize.y, SDL_GetError());
		currentSize = Point();
		return false;
	}

	// the passes read exact texels and must not be blended with stale content
	SDL_SetTextureBlendMode(texture, SDL_BLENDMODE_NONE);
	SDL_SetTextureScaleMode(texture, SDL_SCALEMODE_NEAREST);
	return true;
}

SDL_Texture * ScreenUpscaler::beginFrame(const Point & internalResolution)
{
	if(!ensureTexture(frameTexture, frameSize, internalResolution))
		return nullptr;
	return frameTexture;
}

void ScreenUpscaler::downscaleToWindow(const Point & outputSize)
{
	SDL_Texture * current = frameTexture;
	Point currentSize = frameSize;

	if(progressiveDownscaling)
	{
		// Halve while more than 2x remains. Linear sampling at the centre of a half-size target's
		// pixel lands on the corner of a 2x2 source block, so each step is an exact box average.
		size_t step = 0;
		while(currentSize.x > outputSize.x * 2 || currentSize.y > outputSize.y * 2)
		{
			const Point half(std::max(outputSize.x, (currentSize.x + 1) / 2), std::max(outputSize.y, (currentSize.y + 1) / 2));

			if(step == halvingChain.size())
				halvingChain.emplace_back(nullptr, Point());

			auto & [texture, size] = halvingChain[step];
			if(!ensureTexture(texture, size, half))
				break;
			SDL_SetTextureScaleMode(texture, SDL_SCALEMODE_LINEAR);

			SDL_SetTextureScaleMode(current, SDL_SCALEMODE_LINEAR);
			SDL_SetRenderTarget(renderer, texture);
			SDL_RenderTexture(renderer, current, nullptr, nullptr);

			current = texture;
			currentSize = half;
			++step;
		}
		SDL_SetRenderTarget(renderer, nullptr);
	}

	// the final (or only) step uses the player's downscaling filter, the renderer's default
	SDL_ScaleMode downscaleMode = SDL_SCALEMODE_LINEAR;
	SDL_GetDefaultTextureScaleMode(renderer, &downscaleMode);
	SDL_SetTextureScaleMode(current, downscaleMode);
	SDL_RenderTexture(renderer, current, nullptr, nullptr);
	SDL_SetTextureScaleMode(frameTexture, SDL_SCALEMODE_NEAREST);
}

void ScreenUpscaler::drawToWindow(SDL_Texture * upscaled, const Point &)
{
	SDL_RenderTexture(renderer, upscaled, nullptr, nullptr);
}

bool ScreenUpscaler::present()
{
	if(!frameTexture)
		return false;

	// Switching to the window also submits everything drawn into the frame so far to the GPU,
	// which implementations that encode their own GPU work (MetalFX) rely on.
	// The letterboxed area the frame maps to is only defined while the window is the target.
	SDL_SetRenderTarget(renderer, nullptr);
	SDL_FRect area;
	SDL_GetRenderLogicalPresentationRect(renderer, &area);
	const Point outputSize(static_cast<int>(std::lround(area.w)), static_cast<int>(std::lround(area.h)));

	if(outputSize.x <= 0 || outputSize.y <= 0)
		return false;

	// these are upscalers - the frame may be shrunk instead (e.g. xBRZ enlarged it past the window)
	if(outputSize.x <= frameSize.x && outputSize.y <= frameSize.y)
	{
		downscaleToWindow(outputSize);
		return true;
	}

	if(!ensureTexture(upscaledTexture, upscaledSize, outputSize))
		return false;

	if(!upscale(frameTexture, frameSize, upscaledTexture, upscaledSize))
		return false;

	SDL_SetRenderTarget(renderer, nullptr);
	drawToWindow(upscaledTexture, upscaledSize);
	return true;
}
