/*
 * MetalFxBridge.h, part of VCMI engine
 *
 * Authors: listed in file AUTHORS in main folder
 *
 * License: GNU General Public License v2.0 or later
 * Full text of license available in license.txt file, in main folder
 *
 */
#pragma once

// Plain C++ interface to the Objective-C++ MetalFX code. It deliberately includes no VCMI
// headers: Apple's MacTypes.h declares its own 'Point', which clashes with VCMI's.

#include <memory>
#include <string>

namespace MetalFxBridge
{
/// Whether this OS and the system's default GPU support the MetalFX spatial scaler
bool isSupported();

/// MetalFX spatial scaler working on an existing MTLDevice / MTLCommandQueue
class SpatialScaler
{
	struct Impl;
	std::unique_ptr<Impl> impl;

public:
	/// device: id<MTLDevice>, queue: id<MTLCommandQueue>, both borrowed
	SpatialScaler(void * device, void * queue);
	~SpatialScaler();

	std::string deviceName() const;

	/// Encodes input (id<MTLTexture>) -> output (id<MTLTexture>) into a new command buffer and
	/// commits it to the queue. On failure returns false and fills error.
	bool encode(void * input, int inputWidth, int inputHeight, void * output, int outputWidth, int outputHeight, std::string & error);
};
}
