
// Lanczos2 (a = 2) resampling for the final upscale of the scene render target
// to the back buffer. 4x4 taps fetched with Load(), so no sampler state is needed.
// Only meant for upscaling (destination >= source); mainloop.cpp falls back to
// bilinear filtering otherwise.

Texture2D mainTexture : register(t0);

struct PS_INPUT
{
	float4 pos : SV_POSITION;
	float4 diffuse : COLOR0;
	float2 uv : TEXCOORD0;
};

float lanczos2(float x)
{
	x = abs(x);
	if (x < 1e-5f) {
		return 1.0f;
	}
	if (x >= 2.0f) {
		return 0.0f;
	}
	float px = 3.14159265f * x;
	return 2.0f * sin(px) * sin(px * 0.5f) / (px * px);
}

float4 main(PS_INPUT input) : SV_TARGET
{
	uint texW, texH;
	mainTexture.GetDimensions(texW, texH);
	int2 maxCoord = int2(texW, texH) - 1;

	// Position in texel space where texel centers sit at integer coordinates
	float2 pos = input.uv * float2(texW, texH) - 0.5f;
	float2 base = floor(pos);
	float2 t = pos - base;

	// Taps are base-1 .. base+2
	float wx[4], wy[4];
	float sumX = 0.0f, sumY = 0.0f;
	[unroll] for (int i = 0; i < 4; i++) {
		wx[i] = lanczos2((float)(i - 1) - t.x);
		wy[i] = lanczos2((float)(i - 1) - t.y);
		sumX += wx[i];
		sumY += wy[i];
	}

	float4 color = 0.0f;
	[unroll] for (int j = 0; j < 4; j++) {
		[unroll] for (int k = 0; k < 4; k++) {
			int2 coord = clamp(int2(base) + int2(k - 1, j - 1), int2(0, 0), maxCoord);
			color += mainTexture.Load(int3(coord, 0)) * (wx[k] * wy[j]);
		}
	}
	color /= (sumX * sumY);

	// Lanczos can overshoot, so clamp to the displayable range
	return saturate(color) * input.diffuse;
}
