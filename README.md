# x360-mocap

Native Xbox 360 Kinect v1 motion-capture recorder, live monitor, and skeleton playback viewer.

## Interface

The 1280x720 D3D9 interface displays the Kinect RGB camera feed on the left and a tracked 20-joint skeleton on the right. The lower status bar shows recording/playback state, selected take, and recorded frame count.

## Controller

- **A** — Start recording; press A again to stop and save.
- **D-pad left/right** — Select a saved take.
- **X** — Play the selected take; press again to stop playback.
- **B** — Stop playback and return to live tracking.

## Storage

The application scans `Hdd1:\\Mocap\\TAKE000.MOC` onward, then checks `Usb0:\\Mocap\\TAKE000.MOC` as a fallback. New recordings are saved to HDD first and USB if HDD writing fails. The binary `.MOC` file contains timestamped 20-joint skeleton frames; it does not contain recorded camera video.

## Build

This is an Xbox 360 XDK title, not a Windows Kinect SDK application. Open `x360-mocap.sln` in Visual Studio 2010 with the Xbox 360 XDK platform installed, or run `build.bat` from a Windows command prompt (or pass the XDK folder as its first argument). It compiles all `src/*.cpp` files with the XDK Xenon compiler, links the NUI/D3D libraries, and packages `build/Release/bin/default.xex`. Required headers/libraries are the XDK NUI API, Xbox 360 XInput (provided by the XDK title libraries), D3D9, and D3DX9 shader compiler. The renderer is Xenon-specific: shader-based (no fixed-function pipeline), uses a vertex buffer, and creates CPU-updated textures in `D3DFMT_LIN_A8R8G8B8`. The NUI code uses `NuiInitialize`, `NuiImageStreamOpen`, `NuiImageStreamGetNextFrame`, `NuiImageStreamReleaseFrame`, `NuiSkeletonTrackingEnable`, and `NuiSkeletonGetNextFrame`.

See [docs/XDK_INTEGRATION.md](docs/XDK_INTEGRATION.md).

## Implementation / verification

The repository now contains the D3D9 two-panel interface, RGB stream upload, live skeleton drawing, controller navigation, take scanning/loading, playback rendering, and save workflow. **It has not yet been compiled with an Xbox 360 XDK or tested on a physical console/Kinect.** The exact XDK drop matters for NUI header/library and D3DX compatibility; a successful GitHub commit is not a hardware build test.
