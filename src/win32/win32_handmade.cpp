/*
 * TODO:(Dean): This is not the final platform layer - here are some things that need to happen still
 *			- Saved game location
 *			- Getting a handle to our own executable file
 *			- Asset loading path
 *			- Threading (launch a thread)
 *			- Raw Input (Support for multiple keyboard)
 *			- Sleep/timeBeginPeriod
 *			- ClipCursor() (multi-monitor support)
 *			- Fullscreen support
 *			- WM_SETCURSOR (control cursor visibility
 *			- QueryCancelAutoplay
 *			- WM_ACTIVATEAPP (for whhen we are not the active app
 *			- Blit speed improvements (Bitblt)
 *			- Hardware Acceleration (OpenGL or Direct32 or both)
 *			- GetKeyboardLayout (for French keyboards, international WASD support)
 *
 *		# This is not an exhaustive check list
 */


#define Pi32 3.14159265359f
#include <math.h> // TODO:(Dean): Implement Sine ourselves

#include "../handmade.h"
#include "../handmade.cpp"

#include <windows.h>
#include <Xinput.h>
#include <dsound.h>
#include <winerror.h>

#include "win32_handmade.h"


static bool Running;
static offscreen_buffer GlobalBackBuffer;
static LPDIRECTSOUNDBUFFER GlobalSecondaryBuffer;


// NOTE:(Dean): XInputGetState
typedef DWORD WINAPI x_input_get_state(DWORD dwUserIndex, XINPUT_STATE *pState);
typedef DWORD WINAPI x_input_set_state(DWORD dwUserIndex, XINPUT_VIBRATION *pVibration);

#define X_INPUT_GET_STATE(name) DWORD WINAPI name(DWORD dwUserIndex, XINPUT_STATE *pState)
typedef X_INPUT_GET_STATE(x_input_get_state);
X_INPUT_GET_STATE(XInputGetStateStub)
{
	return(ERROR_DEVICE_NOT_CONNECTED);
}
static x_input_get_state *XInputGetState_Ptr = XInputGetStateStub;

// NOTE:(Dean): XInputSetState
#define X_INPUT_SET_STATE(name) DWORD WINAPI name(DWORD dwUserIndex, XINPUT_VIBRATION *pVibration)
typedef X_INPUT_SET_STATE(x_input_set_state);
X_INPUT_SET_STATE(XInputSetStateStub)
{
	return(ERROR_DEVICE_NOT_CONNECTED);
}
static x_input_set_state *XInputSetState_Ptr = XInputSetStateStub;

// NOTE:(Dean): DirectSoundCreate
#define DIRECT_SOUND_CREATE(name) HRESULT WINAPI name(LPCGUID pcGuidDevice, LPDIRECTSOUND *ppDs, LPUNKNOWN pUnkOuter)
typedef DIRECT_SOUND_CREATE(direct_sound_create);

static void
Win32_LoadXInput(void)
{
	// TODO:(Dean): Test this on Windows 8
	HMODULE XInputLibrary = LoadLibraryA("xinput1_4.dll");
	if(!XInputLibrary)
	{
		XInputLibrary = LoadLibraryA("xinput1_3.dll");
	}

	if(!XInputLibrary)
	{
		XInputLibrary = LoadLibraryA("xinput9_1_0.dll");
	}

	if(XInputLibrary)
	{
		XInputGetState_Ptr = (x_input_get_state *)GetProcAddress(XInputLibrary, "XInputGetState");
		if(!XInputGetState_Ptr) { XInputGetState_Ptr = XInputGetStateStub; }

		XInputSetState_Ptr = (x_input_set_state *)GetProcAddress(XInputLibrary, "XInputSetState");
		if(!XInputSetState_Ptr) { XInputSetState_Ptr = XInputSetStateStub; }

		// TODO:(Dean): Diagnostic

	}
	else
	{
		// TODO:(Dean): Diagnostic
	}
}

static void
Win32_InitDSound(HWND Window, int32_t SamplesPerSecond, int32_t BufferSize)
{
	// NOTE:(Dean): Load the library
	HMODULE DSoundLibrary = LoadLibraryA("dsound.dll");

	if(DSoundLibrary)
	{
		// NOTE:(Dean): Get a DirectSound object
		direct_sound_create *DirectSoundCreate = (direct_sound_create *)GetProcAddress(DSoundLibrary, "DirectSoundCreate");

		// TODO:(Dean): Double-check that this works on XP - DirectSound8 or 7??
		LPDIRECTSOUND DirectSound;
		if(DirectSoundCreate && SUCCEEDED(DirectSoundCreate(0, &DirectSound, 0)))
		{
			WAVEFORMATEX WaveFormat {};
			WaveFormat.cbSize = 0;
			WaveFormat.nChannels = 2;
			WaveFormat.wBitsPerSample = 16;
			WaveFormat.wFormatTag = WAVE_FORMAT_PCM;
			WaveFormat.nSamplesPerSec = SamplesPerSecond;
			WaveFormat.nBlockAlign = (WaveFormat.nChannels * WaveFormat.wBitsPerSample) / 8;
			WaveFormat.nAvgBytesPerSec = WaveFormat.nSamplesPerSec * WaveFormat.nBlockAlign;

			if(SUCCEEDED(DirectSound->SetCooperativeLevel(Window, DSSCL_PRIORITY)))
			{
				DSBUFFERDESC BufferDescription = {};
				BufferDescription.dwSize = sizeof(BufferDescription);
				BufferDescription.dwFlags = DSBCAPS_PRIMARYBUFFER; // TODO:(Dean): DSBCAPS_GLOBALFOCUS?
				
				// NOTE:(Dean): "Create" a primary buffer
				LPDIRECTSOUNDBUFFER PrimaryBuffer;
				if(SUCCEEDED(DirectSound->CreateSoundBuffer(&BufferDescription, &PrimaryBuffer, 0)))
				{
					if(SUCCEEDED(PrimaryBuffer->SetFormat(&WaveFormat)))
					{
						// NOTE:(Dean): We have finally set the format!
					}
					else
					{
						// TODO:(Dean): Diagnostic
					}
				}
				else
				{
					// TODO:(Dean): Diagnostic
				}
				// NOTE:(Dean): "Create" a secondary buffer
				// TODO:(Dean): DSBCAPS_GETCURRENTPOSITION2 ?
				DSBUFFERDESC SecondaryBufferDescription = {};
				SecondaryBufferDescription.dwFlags = 0;
				SecondaryBufferDescription.dwSize = sizeof(SecondaryBufferDescription);
				SecondaryBufferDescription.dwBufferBytes = BufferSize;
				SecondaryBufferDescription.lpwfxFormat = &WaveFormat;
				if(SUCCEEDED(DirectSound->CreateSoundBuffer(&SecondaryBufferDescription, &GlobalSecondaryBuffer, 0)))
				{
					if(SUCCEEDED(GlobalSecondaryBuffer->SetFormat(&WaveFormat)))
					{
					}
					else
					{
						// TODO:(Dean): Diagnostic
					}
				}
				else
				{
					// TODO:(Dean): Diagnostic
				}
			}
			else
			{
				// TODO:(Dean): Diagnostic
			}
		}
		else
		{
			// TODO:(Dean): Diagnostic
		}
	}
	else
	{
		// TODO:(Dean): Diagnostic
	}
}


static window_dimension
Win32_GetWindowDimension(HWND Window)
{
	window_dimension Result;

	RECT ClientRect;
	GetClientRect(Window, &ClientRect);
	Result.Width = ClientRect.right - ClientRect.left;
	Result.Height = ClientRect.bottom - ClientRect.top;

	return (Result);
}

static void
Win32_ResizeDIBSection(offscreen_buffer *Buffer, int Width, int Height) // Resize Device Independent Bitmap Section
{
	// TODO:(Dean): Bulletproof this
	// maybe don't free first, free after then free first if that fails ?
	
	if(Buffer->Memory)
	{
		VirtualFree(Buffer->Memory, 0, MEM_RELEASE);
	}

	int BytesPerPixel = 4;

	Buffer->Width = Width;
	Buffer->Height = Height;

	Buffer->Info.bmiHeader.biSize = sizeof(Buffer->Info.bmiHeader);
	Buffer->Info.bmiHeader.biWidth = Buffer->Width;
	Buffer->Info.bmiHeader.biHeight = -Buffer->Height; // NOTE: biHeight is set to negative so that the origin is top left corner. It would be bottom left corner if biHeight was positive
	Buffer->Info.bmiHeader.biPlanes = 1;
	Buffer->Info.bmiHeader.biBitCount = 32;
	Buffer->Info.bmiHeader.biCompression = BI_RGB;

	int BitmapMemorySize = (Buffer->Width * Buffer->Height) * BytesPerPixel;
	Buffer->Memory = VirtualAlloc(0, BitmapMemorySize, MEM_RESERVE | MEM_COMMIT, PAGE_READWRITE);

	// TODO:(Dean): Probably want to clear this to black

	Buffer->Pitch = Buffer->Width * BytesPerPixel;
}

static void
Win32_CopyBufferToWindow(HDC DeviceContext, int WindowWidth, int WindowHeight, offscreen_buffer Buffer)
{
	// TODO:(Dean): Aspect Ratio Correction
	StretchDIBits(DeviceContext,
		0, 0, WindowWidth, WindowHeight,
		0, 0, Buffer.Width, Buffer.Height,
		Buffer.Memory, &Buffer.Info, DIB_RGB_COLORS, SRCCOPY);
}

LRESULT CALLBACK
Win32_MainWindowCallback(HWND Window, UINT Message, WPARAM WParam, LPARAM LParam)
{
	LRESULT Result = 0;

	switch(Message) {
		case WM_SIZE:
		{
		} break;
		
		case WM_ACTIVATEAPP:
		{
			OutputDebugStringA("WM_ACTIVATEAPP\n");
		} break;

		case WM_CLOSE:
		{
			// TODO:(Dean): Handle this with a message to the user?
			Running = false;
		} break;

		case WM_DESTROY:
		{
			// TODO:(Dean): Handle this as an error - recreate window?
			Running = false;
		} break;

		case WM_KEYUP:
		case WM_KEYDOWN:
		case WM_SYSKEYUP:
		case WM_SYSKEYDOWN:
		{
			uint32_t VKCode = WParam;
			uint32_t AltKeyDown = ((LParam & (1 << 29))); // source: ms-docs -> 29th bit is 1 when Alt key is down
			bool WasDown = ((LParam & (1 << 30)) != 0);    // source: WM_KEYUP ms-docs -> 30th bit is previous state
			bool IsDown = ((LParam & (1 << 31)) == 0);     // source: WM_KEYUP ms-docs -> 31th bit is current state

			if(IsDown != WasDown)
			{
				if(VKCode == 'W')
				{

				}
				else if(VKCode == 'A')
				{

				}
				else if(VKCode == 'S')
				{

				}
				else if(VKCode == 'D')
				{

				}
				else if(VKCode == 'Q')
				{

				}
				else if(VKCode == 'E')
				{

				}
				else if(VKCode == VK_UP)
				{

				}
				else if(VKCode == VK_DOWN)
				{

				}
				else if(VKCode == VK_LEFT)
				{

				}
				else if(VKCode == VK_RIGHT)
				{

				}
				else if(VKCode == VK_SPACE)
				{

				}
				else if(VKCode == VK_ESCAPE)
				{

				}
				else if(VKCode == VK_F4 && AltKeyDown)
				{
					Running = false;
				}
			}
		} break;

		case WM_PAINT:
		{
			PAINTSTRUCT Paint;
			HDC DeviceContext = BeginPaint(Window, &Paint);
			window_dimension Dimension = Win32_GetWindowDimension(Window);

			Win32_CopyBufferToWindow(DeviceContext, Dimension.Width, Dimension.Height, GlobalBackBuffer);
			EndPaint(Window, &Paint);
		} break;

		default:
		{
			Result = DefWindowProcA(Window, Message, WParam, LParam);
		} break;
	}
	return Result;
}


static void
Win32_ClearSoundBuffer(sound_output *SoundOutput)
{
	VOID *Region1;
	DWORD Region1Size;
	VOID *Region2;
	DWORD Region2Size;

	if(SUCCEEDED(GlobalSecondaryBuffer->Lock(0, SoundOutput->SecondaryBufferSize, &Region1, &Region1Size, &Region2, &Region2Size, 0)))
	{
		// TODO:(Dean): assert that Region1Size/Region2Size is valid
		uint8_t *DestSample = (uint8_t *)Region1;
		for(DWORD ByteIndex = 0; ByteIndex < Region1Size; ++ByteIndex)
		{
			*DestSample++ = 0;
		}
		
		DestSample = (uint8_t *)Region2;
		for(DWORD ByteIndex = 0; ByteIndex < Region2Size; ++ByteIndex)
		{
			*DestSample++ = 0;
		}

		GlobalSecondaryBuffer->Unlock(Region1, Region1Size, Region2, Region2Size);
	}
}

static void
Win32_FillSoundBuffer(sound_output *SoundOutput, DWORD ByteToLock, DWORD BytesToWrite, game_sound_output_buffer *SourceBuffer)
{
	// TODO:(Dean): More strenuous test
	VOID *Region1;
	DWORD Region1Size;
	VOID *Region2;
	DWORD Region2Size;

	if(SUCCEEDED(GlobalSecondaryBuffer->Lock(ByteToLock, BytesToWrite, &Region1, &Region1Size, &Region2, &Region2Size, 0)))
	{

		// TODO:(Dean): assert that Region1Size/Region2Size is valid

		// TODO:(Dean): Collapse these two loops
		DWORD Region1SampleCount = Region1Size/SoundOutput->BytesPerSample;
		int16_t *DestSample = (int16_t *)Region1;
		int16_t *SourceSample = SourceBuffer->Samples;


		for(DWORD SampleIndex = 0; SampleIndex < Region1SampleCount; ++SampleIndex)
		{
			*DestSample++ = *SourceSample++;
			*DestSample++ = *SourceSample++;

			++SoundOutput->RunningSampleIndex;
		}
		

		DWORD Region2SampleCount = Region2Size/SoundOutput->BytesPerSample;
		DestSample = (int16_t *)Region2;


		for(DWORD SampleIndex = 0; SampleIndex < Region2SampleCount; ++SampleIndex)
		{
			*DestSample++ = *SourceSample++;
			*DestSample++ = *SourceSample++;

			++SoundOutput->RunningSampleIndex;
		}


		GlobalSecondaryBuffer->Unlock(Region1, Region1Size, Region2, Region2Size);
	}
	else
	{
			// TODO:(Dean): Logging
	}

}

static void
Win32_XInput_ProcessDigitalButton(game_button_state *PreviousState, game_button_state *NewState,
									DWORD XInputButtonState, DWORD ButtonBit)
{
	NewState->IsDown = ((XInputButtonState & ButtonBit) == ButtonBit);
	NewState->StateTransitionCount = (PreviousState->IsDown != NewState->IsDown) ? 1 : 0;
}

int CALLBACK
WinMain(HINSTANCE Instance, HINSTANCE PrevInstance, LPSTR CommandLine, int ShowCode)
{
	LARGE_INTEGER PerfCountFrequency;
	QueryPerformanceFrequency(&PerfCountFrequency);
	uint64_t PerformanceFrequency = PerfCountFrequency.QuadPart;

	Win32_LoadXInput(); // Attempt to load XInput (Gamepad support)
	WNDCLASSA WindowClass = {};

	Win32_ResizeDIBSection(&GlobalBackBuffer, 1280, 720);

	WindowClass.style = CS_HREDRAW|CS_VREDRAW;
	WindowClass.lpfnWndProc = Win32_MainWindowCallback;
	WindowClass.hInstance = Instance;
	//WindowClass.hIcon = ;
	WindowClass.lpszClassName = "HandmadeHeroWindowClass";


	if(RegisterClassA(&WindowClass))
	{
		HWND WindowHandle = CreateWindowExA(0, WindowClass.lpszClassName, "Handmade Hero", 
				WS_OVERLAPPEDWINDOW | WS_VISIBLE, CW_USEDEFAULT, CW_USEDEFAULT, CW_USEDEFAULT, CW_USEDEFAULT, 0, 0, Instance, 0);

		if(WindowHandle)
		{
			HDC DeviceContext = GetDC(WindowHandle);

			sound_output SoundOutput = {};

			// TODO:(Dean): Make this like 60 seconds?
			SoundOutput.SamplesPerSecond = 48000;
			SoundOutput.BytesPerSample =  sizeof(int16_t) * 2;
			SoundOutput.SecondaryBufferSize = SoundOutput.SamplesPerSecond * SoundOutput.BytesPerSample;
			SoundOutput.LatencySampleCount = SoundOutput.SamplesPerSecond / 15;

			Win32_InitDSound(WindowHandle, SoundOutput.SamplesPerSecond, SoundOutput.SecondaryBufferSize);
			Win32_ClearSoundBuffer(&SoundOutput);
			GlobalSecondaryBuffer->Play(0, 0, DSBPLAY_LOOPING);

			Running = true;

			// TODO:(Dean): Pool with Rendering VirtualAlloc
			int16_t *Samples = (int16_t *)VirtualAlloc(0, SoundOutput.SecondaryBufferSize,
											  MEM_RESERVE|MEM_COMMIT, PAGE_READWRITE);

#if DEVELOPMENT
			LPVOID BaseAddress = (LPVOID)Terabytes((uint64_t)2);
#else
			LPVOID BaseAddress = 0;
#endif

			game_memory GameMemory = {};
			GameMemory.PermanentStorageSize = Megabytes(64);
			GameMemory.TransientStorageSize = Gigabytes((uint64_t)4);
			uint64_t TotalSize = GameMemory.PermanentStorageSize + GameMemory.TransientStorageSize;

			GameMemory.PermanentStorage = VirtualAlloc(0, TotalSize,
											  MEM_RESERVE | MEM_COMMIT, PAGE_READWRITE);

			GameMemory.TransientStorage = ((uint8_t *)GameMemory.PermanentStorage + GameMemory.PermanentStorageSize);

			if(Samples && GameMemory.PermanentStorage && GameMemory.TransientStorage)
			{
				game_input Input[2] = {};
				game_input *NewInput = &Input[0];
				game_input *OldInput = &Input[1];

				LARGE_INTEGER LastCounter;
				QueryPerformanceCounter(&LastCounter);

				int64_t LastCycleCount = __rdtsc();

				while(Running)
				{
					MSG Message;
					while(PeekMessage(&Message, 0, 0, 0, PM_REMOVE))
					{
						if(Message.message == WM_QUIT)
						{
							Running = false;
						}

						TranslateMessage(&Message);
						DispatchMessage(&Message);
					}


					int MaxControllerCount = XUSER_MAX_COUNT;
					if(MaxControllerCount > ArrayCount(NewInput->Controllers))
					{
						MaxControllerCount = ArrayCount(NewInput->Controllers);
					}

					// TODO:(Dean): Should we pull this more frequently?
					for (DWORD ControllerIndex = 0; ControllerIndex < XUSER_MAX_COUNT; ++ControllerIndex)
					{
						game_controller_input *OldController = &OldInput->Controllers[ControllerIndex];
						game_controller_input *NewController = &NewInput->Controllers[ControllerIndex];

						XINPUT_STATE ControllerState;
						if(XInputGetState_Ptr(ControllerIndex, &ControllerState) == ERROR_SUCCESS)
						{
							// NOTE:(Dean): This controller is plugged in
							// TODO:(Dean): See if ControllerState.dwPacketNumber increments too rapidly

							XINPUT_GAMEPAD *Pad = &ControllerState.Gamepad;

							// TODO:(Dean): DPad
							int32_t DPadUp = (Pad->wButtons & XINPUT_GAMEPAD_DPAD_UP);
							int32_t DPadDown = (Pad->wButtons & XINPUT_GAMEPAD_DPAD_DOWN);
							int32_t DPadLeft = (Pad->wButtons & XINPUT_GAMEPAD_DPAD_LEFT);
							int32_t DPadRight = (Pad->wButtons & XINPUT_GAMEPAD_DPAD_RIGHT);

							NewController->IsAnalog = true;
							NewController->StartX = OldController->EndX;
							NewController->StartY = OldController->EndY;

							// TODO:(Dean): We will handle the thumbstick deadzone properly later
							// TODO:(Dean): Min/Max macros
							// TODO:(Dean): Collapse to single function
							float X;
							if(Pad->sThumbLX < 0)
							{
								X = (float)Pad->sThumbLX / 32768.0f;
							}
							else
							{
								X = (float)Pad->sThumbLX / 32767.0f;
							}

							float Y;
							if(Pad->sThumbLY < 0)
							{
								Y = (float)Pad->sThumbLY / 32768.0f;
							}
							else
							{
								X = (float)Pad->sThumbLY / 32767.0f;
							}

							NewController->MinX = NewController->MaxX = NewController->EndX = X;
							NewController->MinY = NewController->MaxY = NewController->EndY = Y;

							Win32_XInput_ProcessDigitalButton(&OldController->Start, &NewController->Start,
											Pad->wButtons, XINPUT_GAMEPAD_START);
							Win32_XInput_ProcessDigitalButton(&OldController->Back, &NewController->Back,
											Pad->wButtons, XINPUT_GAMEPAD_BACK);
							Win32_XInput_ProcessDigitalButton(&OldController->LeftShoulder, &NewController->LeftShoulder,
											Pad->wButtons, XINPUT_GAMEPAD_LEFT_SHOULDER);
							Win32_XInput_ProcessDigitalButton(&OldController->RightShoulder, &NewController->RightShoulder,
											Pad->wButtons, XINPUT_GAMEPAD_RIGHT_SHOULDER);
							Win32_XInput_ProcessDigitalButton(&OldController->South, &NewController->South,
											Pad->wButtons, XINPUT_GAMEPAD_A);
							Win32_XInput_ProcessDigitalButton(&OldController->East, &NewController->East,
											Pad->wButtons, XINPUT_GAMEPAD_B);
							Win32_XInput_ProcessDigitalButton(&OldController->West, &NewController->West,
											Pad->wButtons, XINPUT_GAMEPAD_X);
							Win32_XInput_ProcessDigitalButton(&OldController->North, &NewController->North,
											Pad->wButtons, XINPUT_GAMEPAD_Y);
						}
						else
						{
							// NOTE:(Dean): This controller is not available
						}
					}

					DWORD ByteToLock;
					DWORD TargetCursor;
					DWORD BytesToWrite;
					DWORD PlayCursor;
					DWORD WriteCursor;
					int32_t SoundIsValid = false; 

					// TODO:(Dean): Tighten up the sound logic so that we know where we should be writing to
					//				and can anticipate the time spent in the game update.
					if(SUCCEEDED(GlobalSecondaryBuffer->GetCurrentPosition(&PlayCursor, &WriteCursor)))
					{
						ByteToLock = ((SoundOutput.RunningSampleIndex * SoundOutput.BytesPerSample) % SoundOutput.SecondaryBufferSize);

						TargetCursor = ((PlayCursor + (SoundOutput.LatencySampleCount * SoundOutput.BytesPerSample)) % SoundOutput.SecondaryBufferSize);

						if(ByteToLock > TargetCursor)
						{
							BytesToWrite = (SoundOutput.SecondaryBufferSize - ByteToLock);
							BytesToWrite += TargetCursor;
						}
						else
						{
							BytesToWrite = TargetCursor - ByteToLock;
						}

						SoundIsValid = true;
					}

					game_sound_output_buffer SoundBuffer = {};
					SoundBuffer.SamplesPerSecond = SoundOutput.SamplesPerSecond;
					SoundBuffer.SampleCount = BytesToWrite / SoundOutput.BytesPerSample;
					SoundBuffer.Samples = Samples;

					game_offscreen_buffer Buffer = {};
					Buffer.Memory = GlobalBackBuffer.Memory;
					Buffer.Width = GlobalBackBuffer.Width;
					Buffer.Height = GlobalBackBuffer.Height;
					Buffer.Pitch = GlobalBackBuffer.Pitch;

					GameUpdateAndRender(&GameMemory, NewInput, &Buffer, &SoundBuffer);

					// NOTE:(Dean): DirectSound output test


					if(SoundIsValid)
					{
						Win32_FillSoundBuffer(&SoundOutput, ByteToLock, BytesToWrite, &SoundBuffer);
					}

					window_dimension Dimension = Win32_GetWindowDimension(WindowHandle);
					Win32_CopyBufferToWindow(DeviceContext, Dimension.Width, Dimension.Height, GlobalBackBuffer);
					//ReleaseDC(WindowHandle, DeviceContext);

					LARGE_INTEGER EndCounter;
					QueryPerformanceCounter(&EndCounter);

					uint64_t EndCycleCount = __rdtsc();

					/*
					uint64_t CyclesDelta = EndCycleCount - LastCycleCount;
					uint64_t CounterDelta = EndCounter.QuadPart - LastCounter.QuadPart;
					uint32_t MSPerFrame = (1000 * CounterDelta) / PerformanceFrequency;
					uint32_t FramesPerSec = PerformanceFrequency / CounterDelta;
					uint32_t MegaCyclesPerFrame = (int32_t)(CyclesDelta / (1000 * 1000));
					*/

					// NOTE:(Dean): Profiling code like this can cause bugs if you don't bounds check the buffer
				
					//char PerfBuffer[256];
					//wsprintf(PerfBuffer, "%d ms/f, %d f/s, %d mc/f\n", MSPerFrame, FramesPerSec, MegaCyclesPerFrame);

					//std::cout << PerfBuffer;

					LastCounter = EndCounter;
					LastCycleCount = EndCycleCount;

					// TODO:(Dean): Should I clear these?
					game_input *Temp = NewInput;
					NewInput = OldInput;
					OldInput = Temp;
				}
			}
			else
			{
		// TODO:(Dean): Logging
			}
		}
	}
	else
	{
		// TODO:(Dean): Logging
	}

	return 0;
}
