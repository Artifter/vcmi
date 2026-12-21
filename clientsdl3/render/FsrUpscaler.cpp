/*
 * FsrUpscaler.cpp, part of VCMI engine
 *
 * Authors: listed in file AUTHORS in main folder
 *
 * License: GNU General Public License v2.0 or later
 * Full text of license available in license.txt file, in main folder
 *
 */
#include "StdInc.h"
#include "FsrUpscaler.h"

#include <SDL3/SDL.h>

#if SDL_VERSION_ATLEAST(3, 4, 0)
#	include "shaders/fsr_easu_frag_spv.h"
#	include "shaders/fsr_easu_frag_msl.h"
#	include "shaders/fsr_rcas_frag_spv.h"
#	include "shaders/fsr_rcas_frag_msl.h"
#endif

FsrUpscaler::FsrUpscaler(SDL_Renderer * renderer, float sharpness)
	: ScreenUpscaler(renderer)
	, sharpness(sharpness)
{
}

std::unique_ptr<ScreenUpscaler> FsrUpscaler::create(SDL_Renderer * renderer, float sharpness)
{
	std::unique_ptr<FsrUpscaler> result(new FsrUpscaler(renderer, sharpness));
	if(!result->initialize())
		return nullptr;
	return result;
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

bool FsrUpscaler::initialize()
{
	SDL_GPUDevice * device = SDL_GetGPURendererDevice(renderer);
	if(!device)
	{
		logGlobal->info("FSR upscaling unavailable: renderer '%s' is not the GPU renderer", SDL_GetRendererName(renderer));
		return false;
	}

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
	return false;
}

FsrUpscaler::~FsrUpscaler()
{
	if(easuState)
		SDL_DestroyGPURenderState(easuState);
	if(rcasState)
		SDL_DestroyGPURenderState(rcasState);

	SDL_GPUDevice * device = SDL_GetGPURendererDevice(renderer);
	if(device)
	{
		if(easuShader)
			SDL_ReleaseGPUShader(device, easuShader);
		if(rcasShader)
			SDL_ReleaseGPUShader(device, rcasShader);
	}
}

bool FsrUpscaler::upscale(SDL_Texture * source, const Point & sourceSize, SDL_Texture * target, const Point &)
{
	const ShaderConstants constants = {
		static_cast<float>(sourceSize.x), static_cast<float>(sourceSize.y),
		1.0f / sourceSize.x, 1.0f / sourceSize.y
	};
	SDL_SetGPURenderStateFragmentUniforms(easuState, 0, &constants, sizeof(constants));

	SDL_SetRenderTarget(renderer, target);
	SDL_SetGPURenderState(renderer, easuState);
	SDL_RenderTexture(renderer, source, nullptr, nullptr);
	SDL_SetGPURenderState(renderer, nullptr);
	return true;
}

void FsrUpscaler::drawToWindow(SDL_Texture * upscaled, const Point & size)
{
	const ShaderConstants constants = {
		static_cast<float>(size.x), static_cast<float>(size.y),
		std::exp2(-sharpness), 0.0f
	};
	SDL_SetGPURenderStateFragmentUniforms(rcasState, 0, &constants, sizeof(constants));

	SDL_SetGPURenderState(renderer, rcasState);
	SDL_RenderTexture(renderer, upscaled, nullptr, nullptr);
	SDL_SetGPURenderState(renderer, nullptr);
}

#else // SDL < 3.4: no custom shaders in SDL_Renderer

bool FsrUpscaler::initialize()
{
	logGlobal->info("FSR upscaling unavailable: VCMI was built against SDL older than 3.4");
	return false;
}

FsrUpscaler::~FsrUpscaler() = default;

bool FsrUpscaler::upscale(SDL_Texture *, const Point &, SDL_Texture *, const Point &)
{
	return false;
}

void FsrUpscaler::drawToWindow(SDL_Texture *, const Point &)
{
}

#endif
