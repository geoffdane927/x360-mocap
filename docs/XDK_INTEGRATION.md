# Xbox 360 XDK integration

## NUI device setup

The title initializes Kinect color and skeleton subsystems together:

- `NuiInitialize(NUI_INITIALIZE_FLAG_USES_COLOR | NUI_INITIALIZE_FLAG_USES_SKELETON)`
- `NuiSkeletonTrackingEnable`
- `NuiImageStreamOpen(NUI_IMAGE_TYPE_COLOR, NUI_IMAGE_RESOLUTION_640x480, ...)`

The game loop polls `NuiSkeletonGetNextFrame` and `NuiImageStreamGetNextFrame`. Every acquired image frame is locked, copied to a CPU staging buffer, unlocked, and released with `NuiImageStreamReleaseFrame`. The D3D9 renderer uploads that buffer to a dynamic 640x480 texture. This is a live preview only; the .MOC take stores skeleton data, not video.

The API call pattern follows the Kinect NUI image-stream model documented in the Microsoft Kinect NUI API references and samples. Use the headers and import libraries shipped with the target Xbox 360 XDK, not Kinect for Windows DLLs.

## Renderer

`src/ui.cpp` creates a 1280x720 D3D9 device, draws the camera texture, projects the 20 joint positions into the skeleton panel, connects tracked bones, and draws the controller/status overlay. It uses D3DX9 font support for text. If the installed XDK's D3DX9 package exposes a different font helper or library variant, adapt that call to the matching XDK library.

## Build dependencies

Compile all files under `src/` and link the Xbox 360 XDK versions of D3D9, D3DX9, XInput, and NUI. The NUI sample link set commonly includes `nuiapi`, `nuihandles`, and `st`; verify the actual library names and configuration suffixes in the installed XDK.

## Storage

The app creates `Hdd1:\\Mocap\\` and `Usb0:\\Mocap\\`, writes numbered files, and scans numbered takes at startup. It loads a selected take from HDD first and then USB. File access uses the XDK C runtime path mapping; confirm the device aliases on the target dashboard/storage setup.

## Capture format

Version 1 begins with an `X36MOCAP` header followed by frame count and joint count. Each frame contains elapsed milliseconds relative to the start of that take, tracking ID, and XYZ coordinates plus tracking flags for the 20 Kinect v1 joints.

## Important verification note

The code is committed but has not been compiled or run with the user's exact Xbox 360 XDK. The Xbox 360 SDK's NUI and D3DX headers/import libraries must be checked by the actual compiler. Do not treat this source milestone as a verified XEX.
