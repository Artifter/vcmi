/*
 * MetalFxUpscaler.cpp, part of VCMI engine
 *
 * Authors: listed in file AUTHORS in main folder
 *
 * License: GNU General Public License v2.0 or later
 * Full text of license available in license.txt file, in main folder
 *
 */
#include "StdInc.h"
#include "MetalFxUpscaler.h"
#include "MetalFxBridge.h"

#include <SDL3/SDL.h>

// The Metal device / queue / texture properties of SDL's Metal renderer arrived after SDL 3.4
#if defined(SDL_PROP_RENDERER_METAL_COMMAND_QUEUE_POINTER) && defined(SDL_PROP_TEXTURE_METAL_TEXTURE_POINTER)
#	define VCMI_SDL_EXPOSES_METAL 1
#else
#	define VCMI_SDL_EXPOSES_METAL 0
#endif

MetalFxUpscaler::MetalFxUpscaler(SDL_Renderer * renderer)
	: ScreenUpscaler(renderer)
{
}

MetalFxUpscaler::~MetalFxUpscaler() = default;

bool MetalFxUpscaler::isSupported()
{
#if VCMI_SDL_EXPOSES_METAL
	return MetalFxBridge::isSupported();
#else
	return false;
#endif
}

std::unique_ptr<ScreenUpscaler> MetalFxUpscaler::create(SDL_Renderer * renderer)
{
	std::unique_ptr<MetalFxUpscaler> result(new MetalFxUpscaler(renderer));
	if(!result->initialize())
		return nullptr;
	return result;
}

bool MetalFxUpscaler::initialize()
{
#if VCMI_SDL_EXPOSES_METAL
	if(!MetalFxBridge::isSupported())
	{
		logGlobal->info("MetalFX upscaling unavailable: needs macOS 13 / iOS 16 and a supported GPU");
		return false;
	}

	SDL_PropertiesID properties = SDL_GetRendererProperties(renderer);
	void * device = SDL_GetPointerProperty(properties, SDL_PROP_RENDERER_METAL_DEVICE_POINTER, nullptr);
	void * queue = SDL_GetPointerProperty(properties, SDL_PROP_RENDERER_METAL_COMMAND_QUEUE_POINTER, nullptr);

	if(device == nullptr || queue == nullptr)
	{
		logGlobal->info("MetalFX upscaling unavailable: renderer '%s' is not the Metal renderer", SDL_GetRendererName(renderer));
		return false;
	}

	scaler = std::make_unique<MetalFxBridge::SpatialScaler>(device, queue);
	logGlobal->info("MetalFX spatial upscaling enabled (GPU: %s)", scaler->deviceName());
	return true;
#else
	logGlobal->info("MetalFX upscaling unavailable: VCMI was built against SDL 3.4 or older, which does not expose its Metal textures");
	return false;
#endif
}

bool MetalFxUpscaler::upscale(SDL_Texture * source, const Point & sourceSize, SDL_Texture * target, const Point & targetSize)
{
#if VCMI_SDL_EXPOSES_METAL
	void * input = SDL_GetPointerProperty(SDL_GetTextureProperties(source), SDL_PROP_TEXTURE_METAL_TEXTURE_POINTER, nullptr);
	void * output = SDL_GetPointerProperty(SDL_GetTextureProperties(target), SDL_PROP_TEXTURE_METAL_TEXTURE_POINTER, nullptr);

	// SDL committed the frame's draws when the window became the render target (see
	// ScreenUpscaler::present) and commits the draw to the window later still, so the bridge
	// committing on the same queue orders this pass between the two
	std::string error;
	if(!scaler->encode(input, sourceSize.x, sourceSize.y, output, targetSize.x, targetSize.y, error))
	{
		logGlobal->error("MetalFX: %s", error);
		return false;
	}
	return true;
#else
	return false;
#endif
}
