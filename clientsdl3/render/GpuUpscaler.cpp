/*
 * GpuUpscaler.cpp, part of VCMI engine
 *
 * Authors: listed in file AUTHORS in main folder
 *
 * License: GNU General Public License v2.0 or later
 * Full text of license available in license.txt file, in main folder
 *
 */
#include "StdInc.h"
#include "GpuUpscaler.h"

#include <SDL3/SDL.h>

#if SDL_VERSION_ATLEAST(3, 4, 0)
#	include "shaders/fsr_easu_frag_spv.h"
#	include "shaders/fsr_easu_frag_msl.h"
#	include "shaders/fsr_rcas_frag_spv.h"
#	include "shaders/fsr_rcas_frag_msl.h"
#endif

GpuUpscaler::~GpuUpscaler()
{
	destroy();
}

#if SDL_VERSION_ATLEAST(3, 4, 0)

namespace
{
/// Must match the std140 uniform blocks of the shaders - a single vec4 each
struct ShaderConstants
{
	float x, y, z, w;
};

SDL_GPUShader * createFragmentShader(SDL_GPUDevice * device,
	const unsigned char * spirv, size_t spirvSize,
	const unsigned char * msl, size_t mslSize)
{
	SDL_GPUShaderFormat formats = SDL_GetGPUShaderFormats(device);

	SDL_GPUShaderCreateInfo info;
	SDL_zero(info);
	info.stage = SDL_GPU_SHADERSTAGE_FRAGMENT;
	info.num_samplers = 1;
	info.num_uniform_buffers = 1;

	if(formats & SDL_GPU_SHADERFORMAT_MSL)
	{
		info.format = SDL_GPU_SHADERFORMAT_MSL;
		info.code = msl;
		info.code_size = mslSize;
		info.entrypoint = "main0";
	}
	else if(formats & SDL_GPU_SHADERFORMAT_SPIRV)
	{
		info.format = SDL_GPU_SHADERFORMAT_SPIRV;
		info.code = spirv;
		info.code_size = spirvSize;
		info.entrypoint = "main";
	}
	else
	{
		// e.g. Direct3D 12, which needs DXIL - not shipped
		SDL_SetError("no supported shader format (GPU driver %s)", SDL_GetGPUDeviceDriver(device));
		return nullptr;
	}

	return SDL_CreateGPUShader(device, &info);
}

SDL_GPURenderState * createRenderState(SDL_Renderer * renderer, SDL_GPUShader * shader)
{
	SDL_GPURenderStateCreateInfo info;
	SDL_zero(info);
	info.fragment_shader = shader;
	return SDL_CreateGPURenderState(renderer, &info);
}
}

bool GpuUpscaler::initialize(SDL_Renderer * newRenderer, float newSharpness)
{
	destroy();

	SDL_GPUDevice * device = SDL_GetGPURendererDevice(newRenderer);
	if(!device)
	{
		logGlobal->info("FSR upscaling unavailable: renderer '%s' is not the GPU renderer", SDL_GetRendererName(newRenderer));
		return false;
	}

	renderer = newRenderer;
	sharpness = newSharpness;

	easuShader = createFragmentShader(device, fsr_easu_frag_spv, sizeof(fsr_easu_frag_spv), fsr_easu_frag_msl, sizeof(fsr_easu_frag_msl));
	rcasShader = createFragmentShader(device, fsr_rcas_frag_spv, sizeof(fsr_rcas_frag_spv), fsr_rcas_frag_msl, sizeof(fsr_rcas_frag_msl));

	if(easuShader && rcasShader)
	{
		easuState = createRenderState(renderer, easuShader);
		rcasState = createRenderState(renderer, rcasShader);

		if(easuState && rcasState)
		{
			logGlobal->info("FSR 1.0 upscaling enabled (GPU driver: %s, sharpness %.2f)", SDL_GetGPUDeviceDriver(device), sharpness);
			return true;
		}
	}

	logGlobal->warn("FSR upscaling unavailable: %s", SDL_GetError());
	destroy();
	return false;
}

void GpuUpscaler::destroy()
{
	destroyTextures();

	if(easuState)
		SDL_DestroyGPURenderState(easuState);
	if(rcasState)
		SDL_DestroyGPURenderState(rcasState);
	easuState = nullptr;
	rcasState = nullptr;

	SDL_GPUDevice * device = renderer ? SDL_GetGPURendererDevice(renderer) : nullptr;
	if(device)
	{
		if(easuShader)
			SDL_ReleaseGPUShader(device, easuShader);
		if(rcasShader)
			SDL_ReleaseGPUShader(device, rcasShader);
	}
	easuShader = nullptr;
	rcasShader = nullptr;
	renderer = nullptr;
}

bool GpuUpscaler::ensureTexture(SDL_Texture *& texture, Point & currentSize, const Point & requiredSize)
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

	// the shaders read exact texels, and the passes must not be blended with stale content
	SDL_SetTextureBlendMode(texture, SDL_BLENDMODE_NONE);
	SDL_SetTextureScaleMode(texture, SDL_SCALEMODE_NEAREST);
	return true;
}

void GpuUpscaler::destroyTextures()
{
	if(frameTexture)
		SDL_DestroyTexture(frameTexture);
	if(upscaledTexture)
		SDL_DestroyTexture(upscaledTexture);
	frameTexture = nullptr;
	upscaledTexture = nullptr;
	frameSize = Point();
	upscaledSize = Point();
}

SDL_Texture * GpuUpscaler::beginFrame(const Point & internalResolution)
{
	if(!isActive() || !ensureTexture(frameTexture, frameSize, internalResolution))
		return nullptr;
	return frameTexture;
}

bool GpuUpscaler::present()
{
	if(!isActive() || !frameTexture)
		return false;

	// letterboxed area of the window that the frame maps to, in output pixels -
	// only defined while the window itself is the render target
	SDL_SetRenderTarget(renderer, nullptr);
	SDL_FRect area;
	SDL_GetRenderLogicalPresentationRect(renderer, &area);
	const Point outputSize(static_cast<int>(std::lround(area.w)), static_cast<int>(std::lround(area.h)));

	if(outputSize.x <= 0 || outputSize.y <= 0)
		return false;

	// FSR is an upscaler - when not enlarging (or shrinking), plain filtering is just as good
	if(outputSize.x <= frameSize.x && outputSize.y <= frameSize.y)
	{
		SDL_RenderTexture(renderer, frameTexture, nullptr, nullptr);
		return true;
	}

	if(!ensureTexture(upscaledTexture, upscaledSize, outputSize))
		return false;

	// pass 1: EASU, frame -> window-sized target
	const ShaderConstants easuConstants = {
		static_cast<float>(frameSize.x), static_cast<float>(frameSize.y),
		1.0f / frameSize.x, 1.0f / frameSize.y
	};
	SDL_SetGPURenderStateFragmentUniforms(easuState, 0, &easuConstants, sizeof(easuConstants));

	SDL_SetRenderTarget(renderer, upscaledTexture);
	SDL_SetGPURenderState(renderer, easuState);
	SDL_RenderTexture(renderer, frameTexture, nullptr, nullptr);

	// pass 2: RCAS, window-sized target -> window, 1:1 within the letterbox area
	const ShaderConstants rcasConstants = {
		static_cast<float>(upscaledSize.x), static_cast<float>(upscaledSize.y),
		std::exp2(-sharpness), 0.0f
	};
	SDL_SetGPURenderStateFragmentUniforms(rcasState, 0, &rcasConstants, sizeof(rcasConstants));

	SDL_SetRenderTarget(renderer, nullptr);
	SDL_SetGPURenderState(renderer, rcasState);
	SDL_RenderTexture(renderer, upscaledTexture, nullptr, nullptr);

	SDL_SetGPURenderState(renderer, nullptr);
	return true;
}

#else // SDL < 3.4: no custom shaders in SDL_Renderer

bool GpuUpscaler::initialize(SDL_Renderer *, float)
{
	logGlobal->info("FSR upscaling unavailable: VCMI was built against SDL older than 3.4");
	return false;
}

void GpuUpscaler::destroy()
{
}

bool GpuUpscaler::ensureTexture(SDL_Texture *&, Point &, const Point &)
{
	return false;
}

void GpuUpscaler::destroyTextures()
{
}

SDL_Texture * GpuUpscaler::beginFrame(const Point &)
{
	return nullptr;
}

bool GpuUpscaler::present()
{
	return false;
}

#endif
