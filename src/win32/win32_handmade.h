#ifndef WIN32_HANDMADE_H


struct offscreen_buffer
{
	// NOTE:(Dean): Pixels are always 32-bits wide, memory order: BB GG RR XX
	BITMAPINFO Info;
	void *Memory;
	int Width;
	int Height;
	int Pitch;
};

struct sound_output
{
	int SamplesPerSecond;
	uint32_t RunningSampleIndex;
	int BytesPerSample;
	int SecondaryBufferSize;
	float tSine;
	int LatencySampleCount;
};

struct window_dimension
{
	int Width;
	int Height;
};

#define WIN32_HANDMADE_H
#endif
