/*
 * MetalFxBridge.mm, part of VCMI engine
 *
 * Authors: listed in file AUTHORS in main folder
 *
 * License: GNU General Public License v2.0 or later
 * Full text of license available in license.txt file, in main folder
 *
 */
// No StdInc.h / VCMI headers here on purpose - see MetalFxBridge.h
#include "MetalFxBridge.h"

#import <Metal/Metal.h>

#if __has_include(<MetalFX/MetalFX.h>)
#	import <MetalFX/MetalFX.h>
#	define VCMI_HAS_METALFX 1
#else
#	define VCMI_HAS_METALFX 0 // SDK older than Xcode 14
#endif

#if !__has_feature(objc_arc)
#	error "MetalFxBridge.mm must be compiled with ARC (-fobjc-arc)"
#endif

bool MetalFxBridge::isSupported()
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

struct MetalFxBridge::SpatialScaler::Impl
{
	id<MTLDevice> device = nil;
	id<MTLCommandQueue> queue = nil;

	/// id<MTLFXSpatialScaler>, typed loosely so that the member needs no availability guard
	id scaler = nil;
	int inputWidth = 0;
	int inputHeight = 0;
	int outputWidth = 0;
	int outputHeight = 0;
	MTLPixelFormat inputFormat = MTLPixelFormatInvalid;
	MTLPixelFormat outputFormat = MTLPixelFormatInvalid;
};

MetalFxBridge::SpatialScaler::SpatialScaler(void * device, void * queue)
	: impl(std::make_unique<Impl>())
{
	impl->device = (__bridge id<MTLDevice>)device;
	impl->queue = (__bridge id<MTLCommandQueue>)queue;
}

MetalFxBridge::SpatialScaler::~SpatialScaler() = default;

std::string MetalFxBridge::SpatialScaler::deviceName() const
{
	return impl->device ? std::string([impl->device.name UTF8String]) : std::string();
}

bool MetalFxBridge::SpatialScaler::encode(void * inputPtr, int inputWidth, int inputHeight, void * outputPtr, int outputWidth, int outputHeight, std::string & error)
{
#if VCMI_HAS_METALFX
	if(@available(macOS 13.0, iOS 16.0, tvOS 16.0, *))
	{
		@autoreleasepool
		{
			id<MTLTexture> input = (__bridge id<MTLTexture>)inputPtr;
			id<MTLTexture> output = (__bridge id<MTLTexture>)outputPtr;

			if(input == nil || output == nil || impl->queue == nil)
			{
				error = "missing Metal texture or command queue";
				return false;
			}

			// a scaler is fixed to its sizes and formats - rebuilt when the window or resolution changes
			if(impl->scaler == nil
				|| impl->inputWidth != inputWidth || impl->inputHeight != inputHeight
				|| impl->outputWidth != outputWidth || impl->outputHeight != outputHeight
				|| impl->inputFormat != input.pixelFormat || impl->outputFormat != output.pixelFormat)
			{
				MTLFXSpatialScalerDescriptor * descriptor = [[MTLFXSpatialScalerDescriptor alloc] init];
				descriptor.inputWidth = inputWidth;
				descriptor.inputHeight = inputHeight;
				descriptor.outputWidth = outputWidth;
				descriptor.outputHeight = outputHeight;
				descriptor.colorTextureFormat = input.pixelFormat;
				descriptor.outputTextureFormat = output.pixelFormat;
				// 8-bit sRGB-encoded game art, not linear HDR values
				descriptor.colorProcessingMode = MTLFXSpatialScalerColorProcessingModePerceptual;

				impl->scaler = [descriptor newSpatialScalerWithDevice:impl->device];
				impl->inputWidth = inputWidth;
				impl->inputHeight = inputHeight;
				impl->outputWidth = outputWidth;
				impl->outputHeight = outputHeight;
				impl->inputFormat = input.pixelFormat;
				impl->outputFormat = output.pixelFormat;

				if(impl->scaler == nil)
				{
					error = "failed to create a " + std::to_string(inputWidth) + "x" + std::to_string(inputHeight)
						+ " -> " + std::to_string(outputWidth) + "x" + std::to_string(outputHeight) + " spatial scaler";
					return false;
				}
			}

			id<MTLFXSpatialScaler> scaler = impl->scaler;
			scaler.colorTexture = input;
			scaler.outputTexture = output;
			scaler.inputContentWidth = inputWidth;
			scaler.inputContentHeight = inputHeight;

			id<MTLCommandBuffer> commandBuffer = [impl->queue commandBuffer];
			commandBuffer.label = @"VCMI MetalFX upscale";
			[scaler encodeToCommandBuffer:commandBuffer];
			[commandBuffer commit];
			return true;
		}
	}
#endif
	error = "MetalFX is not available";
	return false;
}
