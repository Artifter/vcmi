/*
 * GpuUpscaler.h, part of VCMI engine
 *
 * Authors: listed in file AUTHORS in main folder
 *
 * License: GNU General Public License v2.0 or later
 * Full text of license available in license.txt file, in main folder
 *
 */
#pragma once

#include "lib/Point.h"

struct SDL_Renderer;
struct SDL_Texture;
struct SDL_GPUShader;
struct SDL_GPURenderState;

/// Final presentation pass that scales the composed frame to the window with AMD FidelityFX
/// Super Resolution 1.0: EASU (edge-adaptive upscale) into a window-sized target, then RCAS
/// (contrast-adaptive sharpening) onto the window. Replaces the plain bilinear stretch SDL's
/// logical presentation would otherwise do.
///
/// Requires SDL >= 3.4 and the "gpu" render driver (SDL_GPU: Metal on macOS / iOS, Vulkan
/// elsewhere), since only that driver accepts custom fragment shaders. On anything else
/// initialize() fails and the caller keeps using SDL's own scaling.
class GpuUpscaler
{
	SDL_Renderer * renderer = nullptr;

	SDL_GPUShader * easuShader = nullptr;
	SDL_GPUShader * rcasShader = nullptr;
	SDL_GPURenderState * easuState = nullptr;
	SDL_GPURenderState * rcasState = nullptr;

	/// The composed frame, at the game's internal resolution
	SDL_Texture * frameTexture = nullptr;
	Point frameSize;

	/// EASU output, at the size the frame occupies in the window
	SDL_Texture * upscaledTexture = nullptr;
	Point upscaledSize;

	float sharpness = 0.2f;

	bool ensureTexture(SDL_Texture *& texture, Point & currentSize, const Point & requiredSize);
	void destroyTextures();

public:
	~GpuUpscaler();

	/// Creates shaders & render states. Returns false (leaving the object inert) when the
	/// renderer cannot run custom shaders.
	bool initialize(SDL_Renderer * renderer, float sharpness);
	void destroy();

	bool isActive() const { return easuState != nullptr; }

	/// Render target to compose the frame into, of the given size. Null on failure.
	SDL_Texture * beginFrame(const Point & internalResolution);

	/// Upscales the frame composed into beginFrame()'s target to the window, which must have
	/// logical presentation set to the internal resolution. Leaves the window as render target.
	/// Returns false if the frame was not drawn, in which case the caller should fall back.
	bool present();
};
