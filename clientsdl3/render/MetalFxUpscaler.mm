/*
 * MetalFxUpscaler.mm, part of VCMI engine
 *
 * Authors: listed in file AUTHORS in main folder
 *
 * License: GNU General Public License v2.0 or later
 * Full text of license available in license.txt file, in main folder
 *
 */
#include "StdInc.h"
#include "MetalFxUpscaler.h"

#include <SDL3/SDL.h>

#import <Metal/Metal.h>

#if __has_include(<MetalFX/MetalFX.h>)
#	import <MetalFX/MetalFX.h>
#	define VCMI_HAS_METALFX 1
#else
#	define VCMI_HAS_METALFX 0 // SDK older than Xcode 14
#endif

#if !__has_feature(objc_arc)
#	error "MetalFxUpscaler.mm must be compiled with ARC (-fobjc-arc)"
#endif

struct MetalFxUpscaler::Impl
{
	id<MTLDevice> device = nil;
	id<MTLCommandQueue> queue = nil;

	/// id<MTLFXSpatialScaler>, typed loosely so that the member needs no availability guard
	id scaler = nil;
	Point scalerInput;
	Point scalerOutput;
	MTLPixelFormat scalerInputFormat = MTLPixelFormatInvalid;
	MTLPixelFormat scalerOutputFormat = MTLPixelFormatInvalid;
};

MetalFxUpscaler::MetalFxUpscaler(SDL_Renderer * renderer)
	: ScreenUpscaler(renderer)
	, impl(std::make_unique<Impl>())
{
}

MetalFxUpscaler::~MetalFxUpscaler() = default;

bool MetalFxUpscaler::isSupported()
{
#if VCMI_HAS_METALFX
	if(@available(macOS 13.0, iOS 16.0, tvOS 16.0, *))
	{
		@autoreleasepool
		{
			id<MTLDevice> device = MTLCreateSystemDefaultDevice();
			if(device == nil)
				return false;

			if(@available(macOS 14.0, iOS 17.0, tvOS 17.0, *))
				return [MTLFXSpatialScalerDescriptor supportsDevice:device];

			// before the query existed, MetalFX shipped for every GPU the OS supported
			return true;
		}
	}
#endif
	return false;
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
	if(!isSupported())
	{
		logGlobal->info("MetalFX upscaling unavailable: needs macOS 13 / iOS 16 and a supported GPU");
		return false;
	}

	SDL_PropertiesID properties = SDL_GetRendererProperties(renderer);
	impl->device = (__bridge id<MTLDevice>)SDL_GetPointerProperty(properties, SDL_PROP_RENDERER_METAL_DEVICE_POINTER, nullptr);
	impl->queue = (__bridge id<MTLCommandQueue>)SDL_GetPointerProperty(properties, SDL_PROP_RENDERER_METAL_COMMAND_QUEUE_POINTER, nullptr);

	if(impl->device == nil || impl->queue == nil)
	{
		logGlobal->info("MetalFX upscaling unavailable: renderer '%s' is not the Metal renderer", SDL_GetRendererName(renderer));
		return false;
	}

	logGlobal->info("MetalFX spatial upscaling enabled (GPU: %s)", [impl->device.name UTF8String]);
	return true;
}

bool MetalFxUpscaler::upscale(SDL_Texture * source, const Point & sourceSize, SDL_Texture * target, const Point & targetSize)
{
#if VCMI_HAS_METALFX
	if(@available(macOS 13.0, iOS 16.0, tvOS 16.0, *))
	{
		@autoreleasepool
		{
			id<MTLTexture> input = (__bridge id<MTLTexture>)SDL_GetPointerProperty(SDL_GetTextureProperties(source), SDL_PROP_TEXTURE_METAL_TEXTURE_POINTER, nullptr);
			id<MTLTexture> output = (__bridge id<MTLTexture>)SDL_GetPointerProperty(SDL_GetTextureProperties(target), SDL_PROP_TEXTURE_METAL_TEXTURE_POINTER, nullptr);

			if(input == nil || output == nil)
			{
				logGlobal->error("MetalFX: no Metal texture behind an SDL texture");
				return false;
			}

			// a scaler is fixed to its sizes and formats - rebuilt when the window or resolution changes
			if(impl->scaler == nil || impl->scalerInput != sourceSize || impl->scalerOutput != targetSize
				|| impl->scalerInputFormat != input.pixelFormat || impl->scalerOutputFormat != output.pixelFormat)
			{
				MTLFXSpatialScalerDescriptor * descriptor = [[MTLFXSpatialScalerDescriptor alloc] init];
				descriptor.inputWidth = sourceSize.x;
				descriptor.inputHeight = sourceSize.y;
				descriptor.outputWidth = targetSize.x;
				descriptor.outputHeight = targetSize.y;
				descriptor.colorTextureFormat = input.pixelFormat;
				descriptor.outputTextureFormat = output.pixelFormat;
				// 8-bit sRGB-encoded game art, not linear HDR values
				descriptor.colorProcessingMode = MTLFXSpatialScalerColorProcessingModePerceptual;

				impl->scaler = [descriptor newSpatialScalerWithDevice:impl->device];
				impl->scalerInput = sourceSize;
				impl->scalerOutput = targetSize;
				impl->scalerInputFormat = input.pixelFormat;
				impl->scalerOutputFormat = output.pixelFormat;

				if(impl->scaler == nil)
				{
					logGlobal->error("MetalFX: failed to create a %dx%d -> %dx%d spatial scaler", sourceSize.x, sourceSize.y, targetSize.x, targetSize.y);
					return false;
				}
			}

			id<MTLFXSpatialScaler> scaler = impl->scaler;
			scaler.colorTexture = input;
			scaler.outputTexture = output;
			scaler.inputContentWidth = sourceSize.x;
			scaler.inputContentHeight = sourceSize.y;

			// SDL committed the frame's draws when the window became the render target (see
			// ScreenUpscaler::present), and commits the draw to the window later still, so
			// committing here on the same queue orders this pass between the two
			id<MTLCommandBuffer> commandBuffer = [impl->queue commandBuffer];
			commandBuffer.label = @"VCMI MetalFX upscale";
			[scaler encodeToCommandBuffer:commandBuffer];
			[commandBuffer commit];
			return true;
		}
	}
#endif
	return false;
}
