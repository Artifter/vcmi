/*
 * mmpx.h, part of VCMI engine
 *
 * Authors: listed in file AUTHORS in main folder
 *
 * License: GNU General Public License v2.0 or later
 * Full text of license available in license.txt file, in main folder
 *
 * MMPX algorithm: Copyright 2020 Morgan McGuire & Mara Gagiu, MIT license.
 * https://casual-effects.com/research/McGuire2021PixelArt/index.html
 */

#pragma once

#include <cstdint>

/// MMPX style-preserving pixel art magnification (McGuire & Gagiu, JCGT 2021). Unlike xBRZ it
/// never blends colours: every output pixel is a copy of a nearby source pixel, chosen by rules
/// that keep outlines, thin lines and diagonal edges intact. The result keeps the original pixel
/// style with smoother edges, where xBRZ tends to look painted.
namespace mmpx
{
	/// Enlarges an ARGB8888 image 2x (0xAARRGGBB, same layout as xbrz). dst must hold
	/// (2 * width) x (2 * height) pixels and must not overlap src.
	///
	/// Each source row writes only its own two output rows and reads src alone, so
	/// [yFirst, yLast) slices may be processed by different threads.
	void scale2x(const uint32_t * src, uint32_t * dst, int width, int height, int yFirst = 0, int yLast = -1);
}
