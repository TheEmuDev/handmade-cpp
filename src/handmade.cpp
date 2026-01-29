#include "handmade.h"

#ifndef Pi32
#define Pi32 3.14159265359f
#endif

static void
GameOutputSound(game_sound_output_buffer *SoundBuffer, int ToneHz)
{
  static float tSine;
  float Volume = 0.25f;
  int WavePeriod = SoundBuffer->SamplesPerSecond / ToneHz;
  int16_t *SampleOut = SoundBuffer->Samples;

  for (int SampleIndex = 0; SampleIndex < SoundBuffer->SampleCount; ++SampleIndex)
  {
    float SineValue = sinf(tSine);
    int16_t SampleValue = (int16_t)(SineValue * INT16_MAX * Volume);
    *SampleOut++ = SampleValue;
    *SampleOut++ = SampleValue;

    tSine += 2.0f * Pi32 * 1.0f / (float)WavePeriod;
  }
}

static void
RenderWeirdGradient(game_offscreen_buffer *Buffer, int XOffset, int YOffset)
{
  uint8_t *Row = (uint8_t *)Buffer->Memory;

  for (int Y = 0; Y < Buffer->Height; ++Y) {
    uint32_t *Pixel = (uint32_t *)Row;
    for (int X = 0; X < Buffer->Width; ++X) {
      uint8_t Blue = X + XOffset;
      uint8_t Green = Y + YOffset;

      /* NOTE: Microsoft uses Little Endian Architecture
       * Engineers there wanted RGB to appear in order so they defined
       * rgb encoding to be reverse-order so that it shows up nicely in the
       * registers
       * - - - -
       * Memory: BB GG RR xx
       * Register: xx RR GG BB
       */

      *Pixel++ = ((Green << 8) | Blue);
    }

    Row += Buffer->Pitch;
  }
}

static void
GameUpdateAndRender(game_memory *Memory, game_input *Input, game_offscreen_buffer *Buffer,
                    game_sound_output_buffer *SoundBuffer) 
{
  Assert(sizeof(game_state) <= Memory->PermanentStorageSize);

  game_state *GameState = (game_state *)Memory->PermanentStorage;
  if(!Memory->IsInitialized)
  {
    GameState->ToneHz = 256;

    // TODO:(Dean): This may be more appropriate for the platform layer
    Memory->IsInitialized = true;
  }

  game_controller_input *Input0 = &Input->Controllers[0];
  if(Input0->IsAnalog)
  {
    // NOTE:(Dean): Use analog tuning
    GameState->ToneHz = 256 + (int)(128.0f * (Input0->EndY));
    GameState->BlueOffset += (int)4.0f * (Input0->EndX);
  }
  else
  {
    // NOTE:(Dean): Use digital tuning
  }

  // Input.AButtonEndedDown           // NOTE:(Dean): KeyUp/KeyDown ?
  // Input.AButtonHalfTransitionCount;
  if(Input0->South.IsDown)
  {
    GameState->GreenOffset += 1;
  }
  else if(Input0->North.IsDown)
  {
    GameState->GreenOffset -= 1;
  }

  // TODO:(Dean): Allow sample offsets here for more robust platform options
  GameOutputSound(SoundBuffer, GameState->ToneHz);
  RenderWeirdGradient(Buffer, GameState->BlueOffset, GameState->GreenOffset);
}
