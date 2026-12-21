// fsr_rcas.frag, part of VCMI engine
//
// GLSL port of AMD FidelityFX Super Resolution 1.0 RCAS (Robust Contrast Adaptive Sharpening),
// following the public reference ffx_fsr1.h (MIT license, Copyright (c) 2021 Advanced Micro
// Devices, Inc., https://github.com/GPUOpen-Effects/FidelityFX-FSR). Same math as the CPU port
// in client/filters/FSR/fsr_rcas.cpp.
//
// Runs after fsr_easu.frag on its output, drawn 1:1 to the window. Compiled to SPIR-V and Metal
// Shading Language by build-shaders.sh - edit this file, not the headers.
#version 450

layout(location = 0) in vec4 v_color;
layout(location = 1) in vec2 v_uv;
layout(location = 0) out vec4 o_color;

layout(set = 2, binding = 0) uniform sampler2D u_texture;

layout(set = 3, binding = 0, std140) uniform Constants
{
	vec4 params; // xy: source texture size in pixels, z: sharpening amount exp2(-sharpness)
} u;

// AMD's own limit - the response curve is only well-conditioned within this range
const float RCAS_LIMIT = 0.25 - (1.0 / 16.0);

vec3 fetch(ivec2 p)
{
	ivec2 maxPos = ivec2(u.params.xy) - 1;
	return texelFetch(u_texture, clamp(p, ivec2(0), maxPos), 0).rgb;
}

void main()
{
	ivec2 sp = ivec2(floor(v_uv * u.params.xy));

	//    b
	//  d e f
	//    h
	vec3 b = fetch(sp + ivec2( 0, -1));
	vec3 d = fetch(sp + ivec2(-1,  0));
	vec3 e = fetch(sp);
	vec3 f = fetch(sp + ivec2( 1,  0));
	vec3 h = fetch(sp + ivec2( 0,  1));

	vec3 mn4 = min(min(b, d), min(f, h));
	vec3 mx4 = max(max(b, d), max(f, h));

	// limiters: how far the lobe may go before the result leaves the neighbourhood's range
	vec3 hitMin = min(mn4, e) / (4.0 * mx4 + 1.0e-6);
	vec3 hitMax = (1.0 - max(mx4, e)) / (4.0 * mn4 - 4.0 - 1.0e-6);
	vec3 lobeRGB = max(-hitMin, hitMax);
	float lobe = max(-RCAS_LIMIT, min(max(lobeRGB.r, max(lobeRGB.g, lobeRGB.b)), 0.0)) * u.params.z;

	vec3 pix = (lobe * (b + d + f + h) + e) / (4.0 * lobe + 1.0);

	o_color = vec4(clamp(pix, 0.0, 1.0), 1.0) * v_color;
}
