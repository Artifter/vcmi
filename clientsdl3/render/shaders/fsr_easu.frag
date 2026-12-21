// fsr_easu.frag, part of VCMI engine
//
// GLSL port of AMD FidelityFX Super Resolution 1.0 EASU (Edge Adaptive Spatial Upsampling),
// following the public reference ffx_fsr1.h (MIT license, Copyright (c) 2021 Advanced Micro
// Devices, Inc., https://github.com/GPUOpen-Effects/FidelityFX-FSR).
//
// Used as an SDL_GPURenderState fragment shader: SDL's GPU renderer supplies the vertex stage,
// the source texture in sampler slot 0 and the interpolated texture coordinate. Compiled to
// SPIR-V and Metal Shading Language by build-shaders.sh - edit this file, not the headers.
#version 450

layout(location = 0) in vec4 v_color;
layout(location = 1) in vec2 v_uv;
layout(location = 0) out vec4 o_color;

layout(set = 2, binding = 0) uniform sampler2D u_texture;

layout(set = 3, binding = 0, std140) uniform Constants
{
	vec4 inputSize; // xy: source texture size in pixels, zw: its reciprocal
} u;

vec3 fetch(ivec2 p)
{
	ivec2 maxPos = ivec2(u.inputSize.xy) - 1;
	return texelFetch(u_texture, clamp(p, ivec2(0), maxPos), 0).rgb;
}

// Luma times 2, as in the reference
float luma(vec3 c)
{
	return c.b * 0.5 + (c.r * 0.5 + c.g);
}

// Accumulates direction and length for one quadrant of the 2x2 bilinear footprint
void easuSet(inout vec2 dir, inout float len, float w, float lA, float lB, float lC, float lD, float lE)
{
	float dc = lD - lC;
	float cb = lC - lB;
	float lenX = max(abs(dc), abs(cb));
	lenX = 1.0 / max(lenX, 1.0 / 65536.0);
	float dirX = lD - lB;
	dir.x += dirX * w;
	lenX = clamp(abs(dirX) * lenX, 0.0, 1.0);
	lenX *= lenX;
	len += lenX * w;

	float ec = lE - lC;
	float ca = lC - lA;
	float lenY = max(abs(ec), abs(ca));
	lenY = 1.0 / max(lenY, 1.0 / 65536.0);
	float dirY = lE - lA;
	dir.y += dirY * w;
	lenY = clamp(abs(dirY) * lenY, 0.0, 1.0);
	lenY *= lenY;
	len += lenY * w;
}

// Filtering for one tap of the 12-tap kernel
void easuTap(inout vec3 aC, inout float aW, vec2 off, vec2 dir, vec2 len, float lob, float clp, vec3 c)
{
	vec2 v;
	v.x = (off.x * dir.x) + (off.y * dir.y);
	v.y = (off.x * (-dir.y)) + (off.y * dir.x);
	v *= len;
	float d2 = v.x * v.x + v.y * v.y;
	d2 = min(d2, clp);
	// approximation of lanczos2 without sin() or rcp(), or sqrt() to get x
	float wB = (2.0 / 5.0) * d2 - 1.0;
	float wA = lob * d2 - 1.0;
	wB *= wB;
	wA *= wA;
	wB = (25.0 / 16.0) * wB - (25.0 / 16.0 - 1.0);
	float w = wB * wA;
	aC += c * w;
	aW += w;
}

void main()
{
	// position of the output pixel in source pixel space, relative to the top-left texel
	// of the 2x2 footprint ('f' below)
	vec2 pp = v_uv * u.inputSize.xy - vec2(0.5);
	vec2 fp = floor(pp);
	pp -= fp;
	ivec2 p = ivec2(fp);

	//      b c
	//    e f g h
	//    i j k l
	//      n o
	vec3 b = fetch(p + ivec2( 0, -1));
	vec3 c = fetch(p + ivec2( 1, -1));
	vec3 e = fetch(p + ivec2(-1,  0));
	vec3 f = fetch(p + ivec2( 0,  0));
	vec3 g = fetch(p + ivec2( 1,  0));
	vec3 h = fetch(p + ivec2( 2,  0));
	vec3 i = fetch(p + ivec2(-1,  1));
	vec3 j = fetch(p + ivec2( 0,  1));
	vec3 k = fetch(p + ivec2( 1,  1));
	vec3 l = fetch(p + ivec2( 2,  1));
	vec3 n = fetch(p + ivec2( 0,  2));
	vec3 o = fetch(p + ivec2( 1,  2));

	float bL = luma(b);
	float cL = luma(c);
	float eL = luma(e);
	float fL = luma(f);
	float gL = luma(g);
	float hL = luma(h);
	float iL = luma(i);
	float jL = luma(j);
	float kL = luma(k);
	float lL = luma(l);
	float nL = luma(n);
	float oL = luma(o);

	vec2 dir = vec2(0.0);
	float len = 0.0;
	easuSet(dir, len, (1.0 - pp.x) * (1.0 - pp.y), bL, eL, fL, gL, jL);
	easuSet(dir, len, pp.x * (1.0 - pp.y),         cL, fL, gL, hL, kL);
	easuSet(dir, len, (1.0 - pp.x) * pp.y,         fL, iL, jL, kL, nL);
	easuSet(dir, len, pp.x * pp.y,                 gL, jL, kL, lL, oL);

	// normalize with approximation, and cleanup close to zero
	vec2 dir2 = dir * dir;
	float dirR = dir2.x + dir2.y;
	bool zro = dirR < (1.0 / 32768.0);
	dirR = zro ? 1.0 : inversesqrt(dirR);
	dir.x = zro ? 1.0 : dir.x;
	dir *= vec2(dirR);

	// transform from {0 to 2} to {0 to 1} range, and shape with square
	len = len * 0.5;
	len *= len;

	// stretch kernel {1.0 vert|horz, to sqrt(2.0) on diagonal}
	float stretch = (dir.x * dir.x + dir.y * dir.y) / max(abs(dir.x), abs(dir.y));
	// anisotropic length after rotation: x = stretch, y = 1 at no edge, 0.5 at strong edge
	vec2 len2 = vec2(1.0 + (stretch - 1.0) * len, 1.0 - 0.5 * len);
	// lobe: 0.5 = sharper, 0.25 = softer - based on edge strength
	float lob = 0.5 + ((1.0 / 4.0 - 0.04) - 0.5) * len;
	float clp = 1.0 / lob;

	// accumulate the 12 taps
	vec3 aC = vec3(0.0);
	float aW = 0.0;
	easuTap(aC, aW, vec2( 0.0, -1.0) - pp, dir, len2, lob, clp, b);
	easuTap(aC, aW, vec2( 1.0, -1.0) - pp, dir, len2, lob, clp, c);
	easuTap(aC, aW, vec2(-1.0,  1.0) - pp, dir, len2, lob, clp, i);
	easuTap(aC, aW, vec2( 0.0,  1.0) - pp, dir, len2, lob, clp, j);
	easuTap(aC, aW, vec2( 0.0,  0.0) - pp, dir, len2, lob, clp, f);
	easuTap(aC, aW, vec2(-1.0,  0.0) - pp, dir, len2, lob, clp, e);
	easuTap(aC, aW, vec2( 1.0,  1.0) - pp, dir, len2, lob, clp, k);
	easuTap(aC, aW, vec2( 2.0,  1.0) - pp, dir, len2, lob, clp, l);
	easuTap(aC, aW, vec2( 2.0,  0.0) - pp, dir, len2, lob, clp, h);
	easuTap(aC, aW, vec2( 1.0,  0.0) - pp, dir, len2, lob, clp, g);
	easuTap(aC, aW, vec2( 1.0,  2.0) - pp, dir, len2, lob, clp, o);
	easuTap(aC, aW, vec2( 0.0,  2.0) - pp, dir, len2, lob, clp, n);

	// deringing: clamp to the min/max of the inner 2x2
	vec3 min4 = min(min(f, g), min(j, k));
	vec3 max4 = max(max(f, g), max(j, k));
	vec3 pix = min(max4, max(min4, aC / aW));

	o_color = vec4(pix, 1.0) * v_color;
}
