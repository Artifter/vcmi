/*
 * FsrUpscaler.h, part of VCMI engine
 *
 * Authors: listed in file AUTHORS in main folder
 *
 * License: GNU General Public License v2.0 or later
 * Full text of license available in license.txt file, in main folder
 *
 */
#pragma once

#include "ScreenUpscaler.h"

struct SDL_GPUShader;
struct SDL_GPURenderState;

/// AMD FidelityFX Super Resolution 1.0: EASU (edge-adaptive upscale), then RCAS
/// (contrast-adaptive sharpening) while drawing onto the window.
///
/// Requires SDL >= 3.4 and the "gpu" render driver (SDL_GPU: Metal on macOS / iOS, Vulkan
/// elsewhere), since only that driver accepts custom fragment shaders.
class FsrUpscaler final : public ScreenUpscaler
{
	SDL_GPUShader * easuShader = nullptr;
	SDL_GPUShader * rcasShader = nullptr;
	SDL_GPURenderState * easuState = nullptr;
	SDL_GPURenderState * rcasState = nullptr;
	float sharpness;

	FsrUpscaler(SDL_Renderer * renderer, float sharpness);
	bool initialize();

protected:
	bool upscale(SDL_Texture * source, const Point & sourceSize, SDL_Texture * target, const Point & targetSize) override;
	void drawToWindow(SDL_Texture * upscaled, const Point & size) override;

public:
	~FsrUpscaler() override;

	const char * name() const override { return "FSR 1.0"; }

	/// Null when the renderer cannot run custom shaders
	static std::unique_ptr<ScreenUpscaler> create(SDL_Renderer * renderer, float sharpness);
};
