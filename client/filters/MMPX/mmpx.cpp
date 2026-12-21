/*
 * mmpx.cpp, part of VCMI engine
 *
 * Authors: listed in file AUTHORS in main folder
 *
 * License: GNU General Public License v2.0 or later
 * Full text of license available in license.txt file, in main folder
 *
 * MMPX algorithm: Copyright 2020 Morgan McGuire & Mara Gagiu, MIT license.
 * https://casual-effects.com/research/McGuire2021PixelArt/index.html
 * Port of the authors' reference implementation; the rules below are kept as in the original.
 */

#include "mmpx.h"

#include <algorithm>

namespace
{
	// brightness weighted by opacity - fully transparent pixels count as darkest
	uint32_t luma(uint32_t color)
	{
		const uint32_t alpha = (color & 0xFF000000) >> 24;
		return (((color & 0x00FF0000) >> 16) + ((color & 0x0000FF00) >> 8) + (color & 0x000000FF) + 1) * (256 - alpha);
	}

	bool allEq2(uint32_t b, uint32_t a0, uint32_t a1)
	{
		return ((b ^ a0) | (b ^ a1)) == 0;
	}

	bool allEq3(uint32_t b, uint32_t a0, uint32_t a1, uint32_t a2)
	{
		return ((b ^ a0) | (b ^ a1) | (b ^ a2)) == 0;
	}

	bool allEq4(uint32_t b, uint32_t a0, uint32_t a1, uint32_t a2, uint32_t a3)
	{
		return ((b ^ a0) | (b ^ a1) | (b ^ a2) | (b ^ a3)) == 0;
	}

	bool anyEq3(uint32_t b, uint32_t a0, uint32_t a1, uint32_t a2)
	{
		return b == a0 || b == a1 || b == a2;
	}

	bool noneEq2(uint32_t b, uint32_t a0, uint32_t a1)
	{
		return b != a0 && b != a1;
	}

	bool noneEq4(uint32_t b, uint32_t a0, uint32_t a1, uint32_t a2, uint32_t a3)
	{
		return b != a0 && b != a1 && b != a2 && b != a3;
	}

	struct Source
	{
		const uint32_t * pixels;
		int width;
		int height;

		// reads outside the image repeat its border
		uint32_t operator()(int x, int y) const
		{
			x = std::clamp(x, 0, width - 1);
			y = std::clamp(y, 0, height - 1);
			return pixels[static_cast<size_t>(y) * width + x];
		}
	};
}

void mmpx::scale2x(const uint32_t * srcPixels, uint32_t * dst, int width, int height, int yFirst, int yLast)
{
	if(width <= 0 || height <= 0)
		return;

	if(yLast < 0 || yLast > height)
		yLast = height;

	const Source src{srcPixels, width, height};
	const size_t dstWidth = static_cast<size_t>(width) * 2;

	for(int srcY = std::max(0, yFirst); srcY < yLast; ++srcY)
	{
		int srcX = 0;

		// 3x3 neighbourhood plus the pixels two steps left and right, carried along the row
		uint32_t A = src(srcX - 1, srcY - 1), B = src(srcX, srcY - 1), C = src(srcX + 1, srcY - 1);
		uint32_t D = src(srcX - 1, srcY), E = src(srcX, srcY), F = src(srcX + 1, srcY);
		uint32_t G = src(srcX - 1, srcY + 1), H = src(srcX, srcY + 1), I = src(srcX + 1, srcY + 1);
		uint32_t Q = src(srcX - 2, srcY), R = src(srcX + 2, srcY);

		for(srcX = 0; srcX < width; ++srcX)
		{
			// the 2x2 output block: J K / L M
			uint32_t J = E, K = E, L = E, M = E;

			if(((A ^ E) | (B ^ E) | (C ^ E) | (D ^ E) | (F ^ E) | (G ^ E) | (H ^ E) | (I ^ E)) != 0)
			{
				const uint32_t P = src(srcX, srcY - 2), S = src(srcX, srcY + 2);
				const uint32_t Bl = luma(B), Dl = luma(D), El = luma(E), Fl = luma(F), Hl = luma(H);

				// 1:1 slope rules
				if((D == B && D != H && D != F) && (El >= Dl || E == A) && anyEq3(E, A, C, G) && ((El < Dl) || A != D || E != P || E != Q)) J = D;
				if((B == F && B != D && B != H) && (El >= Bl || E == C) && anyEq3(E, A, C, I) && ((El < Bl) || C != B || E != P || E != R)) K = B;
				if((H == D && H != F && H != B) && (El >= Hl || E == G) && anyEq3(E, A, G, I) && ((El < Hl) || G != H || E != S || E != Q)) L = H;
				if((F == H && F != B && F != D) && (El >= Fl || E == I) && anyEq3(E, C, G, I) && ((El < Fl) || I != H || E != R || E != S)) M = F;

				// intersection rules
				if((E != F && allEq4(E, C, I, D, Q) && allEq2(F, B, H)) && (F != src(srcX + 3, srcY))) K = M = F;
				if((E != D && allEq4(E, A, G, F, R) && allEq2(D, B, H)) && (D != src(srcX - 3, srcY))) J = L = D;
				if((E != H && allEq4(E, G, I, B, P) && allEq2(H, D, F)) && (H != src(srcX, srcY + 3))) L = M = H;
				if((E != B && allEq4(E, A, C, H, S) && allEq2(B, D, F)) && (B != src(srcX, srcY - 3))) J = K = B;
				if(Bl < El && allEq4(E, G, H, I, S) && noneEq4(E, A, D, C, F)) J = K = B;
				if(Hl < El && allEq4(E, A, B, C, P) && noneEq4(E, D, G, I, F)) L = M = H;
				if(Fl < El && allEq4(E, A, D, G, Q) && noneEq4(E, B, C, I, H)) K = M = F;
				if(Dl < El && allEq4(E, C, F, I, R) && noneEq4(E, B, A, G, H)) J = L = D;

				// 2:1 slope rules
				if(H != B)
				{
					if(H != A && H != E && H != C)
					{
						if(allEq3(H, G, F, R) && noneEq2(H, D, src(srcX + 2, srcY - 1))) L = M;
						if(allEq3(H, I, D, Q) && noneEq2(H, F, src(srcX - 2, srcY - 1))) M = L;
					}

					if(B != I && B != G && B != E)
					{
						if(allEq3(B, A, F, R) && noneEq2(B, D, src(srcX + 2, srcY + 1))) J = K;
						if(allEq3(B, C, D, Q) && noneEq2(B, F, src(srcX - 2, srcY + 1))) K = J;
					}
				}

				if(F != D)
				{
					if(D != I && D != E && D != C)
					{
						if(allEq3(D, A, H, S) && noneEq2(D, B, src(srcX + 1, srcY + 2))) J = L;
						if(allEq3(D, G, B, P) && noneEq2(D, H, src(srcX + 1, srcY - 2))) L = J;
					}

					if(F != E && F != A && F != G)
					{
						if(allEq3(F, C, H, S) && noneEq2(F, B, src(srcX - 1, srcY + 2))) K = M;
						if(allEq3(F, I, B, P) && noneEq2(F, H, src(srcX - 1, srcY - 2))) M = K;
					}
				}
			}

			uint32_t * top = dst + static_cast<size_t>(srcY) * 2 * dstWidth + static_cast<size_t>(srcX) * 2;
			uint32_t * bottom = top + dstWidth;
			top[0] = J;
			top[1] = K;
			bottom[0] = L;
			bottom[1] = M;

			A = B; B = C; C = src(srcX + 2, srcY - 1);
			Q = D; D = E; E = F; F = R; R = src(srcX + 3, srcY);
			G = H; H = I; I = src(srcX + 2, srcY + 1);
		}
	}
}
