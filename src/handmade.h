#if !defined(HANDMADE_H)

/*
 * NOTE:(Dean): 
 *				SLOW_MODE: (asserts, etc)
 *				0 - Slow code disabled
 *				1 - Slow code enabled
 *				---
 *				DEVELOPMENT:
 *				0 - internal development build
 *				1 - public release build
 */

#if SLOW_MODE
#define Assert(Expression) \
	if(!(Expression)) { *(int *) 0 = 0; }
#else
#define Assert(Expression)
#endif

// TODO:(Dean): swap, min, max ... macros???

/*
 * TODO:(Dean): Services that the game provides to the platform layer.
*/

/*
 * NOTE:(Dean): Services that the platform player provides to the game
 * (this may expand in the future - sound on a separate thread, etc.)
*/

#define Kilobytes(Value) ((Value) * 1024LL)
#define Megabytes(Value) (Kilobytes(Value) * 1024LL)
#define Gigabytes(Value) (Megabytes(Value) * 1024LL)
#define Terabytes(Value) (Gigabytes(Value) * 1024LL)

#include <iostream>
#include <stdint.h>


#define ArrayCount(Array) (sizeof(Array) / sizeof((Array)[0]))

struct game_memory
{
	int32_t IsInitialized;
	uint64_t PermanentStorageSize;
	void *PermanentStorage; // NOTE:(Dean): REQUIRED to be cleared to zero at startup

	uint64_t TransientStorageSize;
	void *TransientStorage; // NOTE:(Dean): REQUIRED to be cleared to zero at startup
};

struct game_clocks
{
	// TODO:(Dean): What do we want to pass here?
	float SecondsElapsed;
};

struct game_state
{
  int BlueOffset;
  int GreenOffset;
  int ToneHz;
};

struct game_offscreen_buffer
{
	void *Memory;
	int Width;
	int Height;
	int Pitch;
};

struct game_sound_output_buffer
{
	int SamplesPerSecond;
	int SampleCount;
	int16_t *Samples;
};

struct game_button_state
{
	int StateTransitionCount; // NOTE:(Dean): Half Transitions (KeyDown to KeyUp or KeyUp to KeyDown)
	int32_t IsDown;	// NOTE:(Dean): EndedDown
};

struct game_controller_input
{
	int32_t IsAnalog;

	float StartX;
	float StartY;

	float EndX;
	float EndY;

	float MaxX;
	float MaxY;

	float MinX;
	float MinY;

	union
	{
		game_button_state Buttons[8];
		struct
		{
			game_button_state Start; // XBox: Start button | PlayStation: Start button
			game_button_state Back;  // XBox: Back button | PlayStation: Select button
			game_button_state North; // XBox: Y button | PlayStation: Triangle button
			game_button_state South; // XBox: A button | PlayStation: X button
			game_button_state West;  // XBox: X button | PlayStation: Square button
			game_button_state East;  // XBox: B button | PlayStation: Circle button
			game_button_state LeftShoulder;
			game_button_state RightShoulder;
		};
	};
};

struct game_input
{
	// TODO:(Dean): Insert clock value here
	game_controller_input Controllers[4];
};

// FOUR THINGS - timing, controller/keyboard input, bitmap buffer to use, sound buffer to use

// TODO:(Dean): In the future, rendering _specifically_ will become a three-tiered abstraction
static void GameOutputSound(game_sound_output_buffer *Buffer, int ToneHz);
static void GameUpdateAndRender(game_memory *Memory, game_input *Input, game_offscreen_buffer *Buffer, 
								game_sound_output_buffer *SoundBuffer);

#define HANDMADE_H
#endif
