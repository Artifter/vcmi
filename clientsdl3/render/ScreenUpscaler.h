/*
 * ScreenUpscaler.h, part of VCMI engine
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

/// Final presentation pass that scales the composed frame to the window with something better
/// than the bilinear stretch SDL's logical presentation would otherwise do.
///
/// The frame is composed into beginFrame()'s target at the game's internal resolution, then
/// present() has the implementation upscale it into a target the size of the frame's area in the
/// window, and draws that onto the window 1:1.
class ScreenUpscaler
{
	SDL_Texture * frameTexture = nullptr;
	Point frameSize;

	SDL_Texture * upscaledTexture = nullptr;
	Point upscaledSize;

	bool ensureTexture(SDL_Texture *& texture, Point & currentSize, const Point & requiredSize);

protected:
	SDL_Renderer * renderer = nullptr;

	explicit ScreenUpscaler(SDL_Renderer * renderer);

	/// Upscales source into target, both render targets. Called with the window as render target.
	virtual bool upscale(SDL_Texture * source, const Point & sourceSize, SDL_Texture * target, const Point & targetSize) = 0;

	/// Draws the upscaled frame onto the window, which is the current render target and has
	/// logical presentation set to the internal resolution. By default a plain 1:1 copy.
	virtual void drawToWindow(SDL_Texture * upscaled, const Point & size);

public:
	virtual ~ScreenUpscaler();

	/// Short human-readable name for logs
	virtual const char * name() const = 0;

	/// Render target to compose the frame into, of the given size. Null on failure.
	SDL_Texture * beginFrame(const Point & internalResolution);

	/// Upscales the frame composed into beginFrame()'s target to the window. Leaves the window as
	/// render target. Returns false if the frame was not drawn, in which case the caller should
	/// compose it to the window itself.
	bool present();
};
