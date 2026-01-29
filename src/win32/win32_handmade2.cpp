#include <combaseapi.h>
#include <iostream>
#include <objbase.h>
#include <windows.h>
#include <stdint.h>
#include <Xinput.h>
#include <xaudio2.h>
#include <winerror.h>

// TODO:(Dean): Implement Sine ourselves
#include <math.h>

// NOTE:(Dean): These are for indicating intent / searchability
#define internal static
#define local_persist static
#define global_variable static

#define Pi32 3.14159265359f

struct offscreen_buffer
{
	// NOTE:(Dean): Pixels are always 32-bits wide, memory order: BB GG RR XX
	BITMAPINFO Info;
	void *Memory;
	int Width;
	int Height;
	int Pitch;
};

global_variable bool Running;
global_variable offscreen_buffer GlobalBackBuffer;

struct window_dimension
{
	int Width;
	int Height;
};

// NOTE:(Dean): XInputGetState
typedef DWORD WINAPI x_input_get_state(DWORD dwUserIndex, XINPUT_STATE *pState);
typedef DWORD WINAPI x_input_set_state(DWORD dwUserIndex, XINPUT_VIBRATION *pVibration);

#define X_INPUT_GET_STATE(name) DWORD WINAPI name(DWORD dwUserIndex, XINPUT_STATE *pState)
typedef X_INPUT_GET_STATE(x_input_get_state);
X_INPUT_GET_STATE(XInputGetStateStub)
{
	std::cout << "XInputGetState Stub" << std::endl;
	return(ERROR_DEVICE_NOT_CONNECTED);
}
global_variable x_input_get_state *XInputGetState_Ptr = XInputGetStateStub;

// NOTE:(Dean): XInputSetState
#define X_INPUT_SET_STATE(name) DWORD WINAPI name(DWORD dwUserIndex, XINPUT_VIBRATION *pVibration)
typedef X_INPUT_SET_STATE(x_input_set_state);
X_INPUT_SET_STATE(XInputSetStateStub)
{
	std::cout << "XInputSetState Stub" << std::endl;
	return(ERROR_DEVICE_NOT_CONNECTED);
}
global_variable x_input_set_state *XInputSetState_Ptr = XInputSetStateStub;

// NOTE:(Dean): XAudio2Create
#define X_AUDIO_2_CREATE(name) HRESULT WINAPI name(IXAudio2 **ppXAudio2, UINT32 Flags, XAUDIO2_PROCESSOR XAudio2Processor)
typedef X_AUDIO_2_CREATE(x_audio_2_create);
X_AUDIO_2_CREATE(XAudio2CreateStub)
{
	std::cout << "XAudio2Create Stub" << std::endl;
	return(XAUDIO2_E_DEVICE_INVALIDATED);
}
global_variable x_audio_2_create *XAudio2Create_Ptr = XAudio2CreateStub;

internal void
LoadXAudio2(void)
{
	HMODULE XAudio2Library = LoadLibraryA("xaudio2_9.dll");
	if(XAudio2Library)
	{
		XAudio2Create_Ptr = (x_audio_2_create *)GetProcAddress(XAudio2Library, "XAudio2Create");
		if(!XAudio2Create_Ptr) { XAudio2Create_Ptr = XAudio2CreateStub; }
	} else {
		std::cout << "XAudio2 Library failed to load" << std::endl;
	}
}

internal void
LoadXInput(void)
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

internal window_dimension
GetWindowDimension(HWND Window)
{
	window_dimension Result;

	RECT ClientRect;
	GetClientRect(Window, &ClientRect);
	Result.Width = ClientRect.right - ClientRect.left;
	Result.Height = ClientRect.bottom - ClientRect.top;

	return (Result);
}

internal void
RenderWeirdGradient(offscreen_buffer *Buffer, int XOffset, int YOffset)
{
	uint8_t *Row = (uint8_t *)Buffer->Memory;

	for(int Y = 0; Y < Buffer->Height; ++Y)
	{
		uint32_t *Pixel = (uint32_t *)Row;
		for(int X = 0; X < Buffer->Width; ++X)
		{
			uint8_t Blue = X + XOffset;
			uint8_t Green = Y + YOffset;

			/* NOTE:(Dean): Microsoft uses Little Endian Architecture
			 * Engineers there wanted RGB to appear in order so they defined
			 * rgb encoding to be reverse-order so that it shows up nicely in the registers
			 * - - - -
			 * Memory: BB GG RR xx
			 * Register: xx RR GG BB
			 */

			*Pixel++ = ((Green << 8) | Blue);
		}

		Row += Buffer->Pitch;
	}
}

internal void
ResizeDIBSection(offscreen_buffer *Buffer, int Width, int Height) // Resize Device Independent Bitmap Section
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
	Buffer->Info.bmiHeader.biHeight = -Buffer->Height; // NOTE:(Dean): biHeight is set to negative so that the origin is top left corner. It would be bottom left corner if biHeight was positive
	Buffer->Info.bmiHeader.biPlanes = 1;
	Buffer->Info.bmiHeader.biBitCount = 32;
	Buffer->Info.bmiHeader.biCompression = BI_RGB;

	int BitmapMemorySize = (Buffer->Width * Buffer->Height) * BytesPerPixel;
	Buffer->Memory = VirtualAlloc(0, BitmapMemorySize, MEM_RESERVE | MEM_COMMIT, PAGE_READWRITE);

	// TODO:(Dean): Probably want to clear this to black

	Buffer->Pitch = Buffer->Width * BytesPerPixel;
}

internal void
CopyBufferToWindow(HDC DeviceContext, int WindowWidth, int WindowHeight, offscreen_buffer Buffer)
{
	// TODO:(Dean): Aspect Ratio Correction
	StretchDIBits(DeviceContext,
					0, 0, WindowWidth, WindowHeight,
					0, 0, Buffer.Width, Buffer.Height,
					Buffer.Memory, &Buffer.Info, DIB_RGB_COLORS, SRCCOPY);
}

LRESULT CALLBACK
MainWindowCallback(HWND Window, UINT Message, WPARAM WParam, LPARAM LParam)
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
			window_dimension Dimension = GetWindowDimension(Window);

			CopyBufferToWindow(DeviceContext, Dimension.Width, Dimension.Height, GlobalBackBuffer);
			EndPaint(Window, &Paint);
		} break;

		default:
		{
			Result = DefWindowProcA(Window, Message, WParam, LParam);
		} break;
	}
	return Result;
}

int CALLBACK
WinMain(HINSTANCE Instance, HINSTANCE PrevInstance, LPSTR CommandLine, int ShowCode) {

	LoadXInput(); // Attempt to load XInput (Gamepad support)
	LoadXAudio2(); // Attempt to load XAudio2 (Audio support)

	WNDCLASSA WindowClass = {};

	ResizeDIBSection(&GlobalBackBuffer, 1280, 720);

	WindowClass.style = CS_HREDRAW|CS_VREDRAW;
	WindowClass.lpfnWndProc = MainWindowCallback;
	WindowClass.hInstance = Instance;
	//WindowClass.hIcon = ;
	WindowClass.lpszClassName = "HandmadeHeroWindowClass";

	if(RegisterClassA(&WindowClass))
	{
		HWND WindowHandle = CreateWindowExA(0, WindowClass.lpszClassName, "Handmade Hero", WS_OVERLAPPEDWINDOW | WS_VISIBLE, CW_USEDEFAULT, CW_USEDEFAULT, CW_USEDEFAULT, CW_USEDEFAULT, 0, 0, Instance, 0);
		if(WindowHandle)
		{
			HDC DeviceContext = GetDC(WindowHandle);

			// NOTE:(Dean): Graphics Test
			int XOffset = 0;
			int YOffset = 0;

			// NOTE:(Dean): Sound Test

			IXAudio2 *XAudio2;
			IXAudio2MasteringVoice *MasteringVoice;
			IXAudio2SourceVoice *SourceVoice;

			const int32_t ToneHz = 256;
			const int32_t SamplesPerSecond = 48000;
			const uint32_t BytesPerSample = sizeof(int16_t) * 2;
			const uint32_t BufferSize = SamplesPerSecond * BytesPerSample;
			const float Volume = 0.25f;

			uint32_t RunningSampleIndex = 0;

			byte Buffer[BufferSize];

			if(FAILED(CoInitializeEx(nullptr, COINIT_MULTITHREADED)))
			{
				std::cout << "CoInitializeEx failed!" << std::endl;
			}

			if(SUCCEEDED(XAudio2Create_Ptr(&XAudio2, 0, XAUDIO2_DEFAULT_PROCESSOR)))
			{
				if(SUCCEEDED(XAudio2->CreateMasteringVoice(&MasteringVoice)))
				{
					const int32_t ToneHz = 256;
					const int32_t SamplesPerSecond = 48000;
					const int32_t WavePeriod = SamplesPerSecond / ToneHz;
					const uint32_t BytesPerSample = sizeof(int16_t) * 2;

					WAVEFORMATEX WaveFormat{};
					WaveFormat.cbSize = 0;
					WaveFormat.nChannels = 2;
					WaveFormat.wBitsPerSample = 16;
					WaveFormat.wFormatTag = WAVE_FORMAT_PCM;
					WaveFormat.nSamplesPerSec = SamplesPerSecond;
					WaveFormat.nBlockAlign = (WaveFormat.nChannels * WaveFormat.wBitsPerSample) / 8;
					WaveFormat.nAvgBytesPerSec = WaveFormat.nSamplesPerSec * WaveFormat.nBlockAlign;

					if(SUCCEEDED(XAudio2->CreateSourceVoice(&SourceVoice, &WaveFormat)))
					{
						// NOTE:(Dean): Fill the buffer
						
						//float Phase{};
						uint32_t BufferIndex = 0;

						while(BufferIndex < BufferSize)
						{
							//Phase += (2.0f * Pi32) / (float)WavePeriod;
							//int16_t SampleValue = (int16_t)(sinf(Phase) * INT16_MAX * Volume);

							float t = 2.0f * Pi32 * (float)RunningSampleIndex / (float)WavePeriod;
							int16_t SampleValue = (int16_t)(sinf(t) * INT16_MAX * Volume);
							Buffer[BufferIndex++] = (byte)SampleValue; // NOTE:(Dean): Values are little-endian
							Buffer[BufferIndex++] = (byte)(SampleValue >> 8);

							Buffer[BufferIndex++] = (byte)SampleValue; // NOTE:(Dean): Values are little-endian
							Buffer[BufferIndex++] = (byte)(SampleValue >> 8);
							RunningSampleIndex++;
						}

						XAUDIO2_BUFFER XAudio2Buffer{};
						XAudio2Buffer.Flags = XAUDIO2_END_OF_STREAM;
						XAudio2Buffer.AudioBytes = BufferSize;
						XAudio2Buffer.pAudioData = Buffer;
						XAudio2Buffer.PlayBegin = 0;
						XAudio2Buffer.PlayLength = 0;
						XAudio2Buffer.LoopBegin = 0;
						XAudio2Buffer.LoopLength = 0;
						XAudio2Buffer.LoopCount = XAUDIO2_LOOP_INFINITE;

						if(SUCCEEDED(SourceVoice->SubmitSourceBuffer(&XAudio2Buffer)))
						{
							SourceVoice->Start(0);
						}
					}
				}
			}

			Running = true;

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

				// TODO:(Dean): Should we pull this more frequently?
				for (DWORD ControllerIndex = 0; ControllerIndex < XUSER_MAX_COUNT; ++ControllerIndex)
				{
					XINPUT_STATE ControllerState;
					if(XInputGetState_Ptr(ControllerIndex, &ControllerState) == ERROR_SUCCESS)
					{
						// NOTE:(Dean): This controller is plugged in
						// TODO:(Dean): See if ControllerState.dwPacketNumber increments too rapidly
						
						XINPUT_GAMEPAD *Pad = &ControllerState.Gamepad;
						
						BOOL DPadUp = (Pad->wButtons & XINPUT_GAMEPAD_DPAD_UP);
						BOOL DPadDown = (Pad->wButtons & XINPUT_GAMEPAD_DPAD_DOWN);
						BOOL DPadLeft = (Pad->wButtons & XINPUT_GAMEPAD_DPAD_LEFT);
						BOOL DPadRight = (Pad->wButtons & XINPUT_GAMEPAD_DPAD_RIGHT);
						BOOL Start = (Pad->wButtons & XINPUT_GAMEPAD_START);
						BOOL Back = (Pad->wButtons & XINPUT_GAMEPAD_BACK);
						BOOL LeftShoulder = (Pad->wButtons & XINPUT_GAMEPAD_LEFT_SHOULDER);
						BOOL RightShoulder = (Pad->wButtons & XINPUT_GAMEPAD_RIGHT_SHOULDER);
						BOOL ButtonA = (Pad->wButtons & XINPUT_GAMEPAD_A);
						BOOL ButtonB = (Pad->wButtons & XINPUT_GAMEPAD_B);
						BOOL ButtonX = (Pad->wButtons & XINPUT_GAMEPAD_X);
						BOOL ButtonY = (Pad->wButtons & XINPUT_GAMEPAD_Y);

						// TODO:(Dean): We will handle the thumbstick deadzone properly later
						int16_t LStickHorizontal = (Pad->sThumbLX);
						int16_t LStickVertical = (Pad->sThumbLY);

						XOffset += LStickHorizontal / 4096;
						YOffset += LStickVertical / 4096;
					}
					else
					{
						// NOTE:(Dean): This controller is not available
					}
				}

				RenderWeirdGradient(&GlobalBackBuffer, XOffset, YOffset);

				window_dimension Dimension = GetWindowDimension(WindowHandle);
				CopyBufferToWindow(DeviceContext, Dimension.Width, Dimension.Height, GlobalBackBuffer);
				ReleaseDC(WindowHandle, DeviceContext);
			}
		}
	}
	else
	{
		// TODO:(Dean): Logging
	}

	return 0;
}
