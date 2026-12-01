# Xbox 360 XDK integration

## NUI device setup

The Xbox 360 XDK's `NuiInitialize` takes **two** arguments: subsystem flags and a hardware-thread selector. This project requests color, skeleton, and depth/player-index support, and passes `NUI_INITIALIZE_DEFAULT_HARDWARE_THREAD` as the second argument. It then registers the NUI frame-end event, explicitly enables skeleton tracking, and opens color and depth/player-index streams. Do not use the desktop Kinect SDK's one-argument form.

**Required runtime data:** Xbox 360 NUI also loads its tracking databases from `$(XEDK)\\Redist\\xbox\\NaturalInput\\Databases`. The Visual Studio deployment mapping copies that directory's contents to the same remote root as `default.xex`. Omitting these files can make `NuiInitialize` fail with `0x8301000D` (`E_NUI_DATABASE_NOT_FOUND`) even when the Kinect hardware works in other games. This deployment mapping follows the Microsoft XDK NaturalInput sample projects.
- `NuiSkeletonTrackingEnable`
- `NuiImageStreamOpen(NUI_IMAGE_TYPE_COLOR, NUI_IMAGE_RESOLUTION_640x480, ...)`

The game loop polls `NuiSkeletonGetNextFrame` and `NuiImageStreamGetNextFrame`. The XDK declaration returns the image frame through a `const NUI_IMAGE_FRAME**`, so the caller must keep a pointer to the returned frame and pass that same pointer to `NuiImageStreamReleaseFrame`. Every acquired image frame is locked, copied to a CPU staging buffer, unlocked, and released with `NuiImageStreamReleaseFrame`. The NUI texture's `LockRect` call uses the Direct3D `D3DLOCKED_RECT` structure (with `Pitch` and `pBits`); do not substitute a separately declared NUI compatibility structure, because the Xbox texture method requires the exact D3D type. The D3D9 renderer uploads that buffer to a 640x480 linear-layout texture. This is a live preview only; the .MOC take stores skeleton data, not video.

The API call pattern follows the Kinect NUI image-stream model documented in the Microsoft Kinect NUI API references and samples. Use the headers and import libraries shipped with the target Xbox 360 XDK, not Kinect for Windows DLLs.

## Renderer

`src/ui.cpp` creates a 1280x720 D3D9 device and uses shader-model-3 vertex/pixel shaders plus a vertex buffer. The Xbox 360 GPU does not use the desktop D3D9 fixed-function pipeline, so this renderer does not call `DrawPrimitiveUP` or rely on fixed-function vertex formats. The font is an embedded 8x8 bitmap atlas (`src/font8x8.h`, public-domain source attribution in the header). The camera texture and font atlas use the Xenon linear texture format `D3DFMT_LIN_A8R8G8B8`; CPU updates use ordinary `LockRect`/`UnlockRect`, not desktop-only dynamic-texture flags.

## Visual Studio 2010 build and deploy

Open the root `x360-mocap.sln` with Visual Studio 2010 and the full Xbox 360 XDK installed, including the XDK's **Xbox 360** C++ platform integration. Build the `Release | Xbox 360` configuration.

The project file uses the XDK `2010-01` platform toolset and declares a `CopyToHardDrive` deployment target. It deploys both `default.xex` and the XDK NaturalInput database files from `$(XEDK)\\Redist\\xbox\\NaturalInput\\Databases` to the console's remote root. The post-build event runs:

```bat
"%XEDK%\\bin\\win32\\xbreboot.exe" $(RemotePath)
```

This asks the XDK's reboot/launch utility to start the deployed XEX on the configured default console. It is not a general-purpose network deployer: the target console must already be registered and selected as **Default Console** in Xbox 360 Neighborhood, and XBDM must be running on the console. On an RGH/JTAG retail console, this normally means enabling `xbdm.xex` in DashLaunch and rebooting. Neighborhood uses XBDM to browse and remotely execute XEX files.

The build output is `build\\Release\\bin\\default.xex`. If the compiler/link succeeds but deployment fails, the XEX may still be usable; inspect the deployment/post-build error separately and launch the output manually through Neighborhood.

## Command-line build

Run `build.bat` from a Windows command prompt. It expects `XEDK` to point to the installed SDK (default: `C:\\Program Files (x86)\\Microsoft Xbox 360 SDK`) and uses `bin\\win32\\cl.exe`, `link.exe`, and `imagexex.exe`. This standalone script only compiles and packages the XEX; automatic Neighborhood deployment and launch are configured in the Visual Studio project. It links `d3d9`, `d3dx9`, `xgraphics`, `nuiapi`, `nuihandles`, `st`, `xapilib`, and `xboxkrnl`. If your XDK uses a different directory layout or library suffix, adjust the script to match that installation.

## Storage

The app creates `Hdd1:\\Mocap\\` and `Usb0:\\Mocap\\`, writes numbered files, and scans numbered takes at startup. It loads a selected take from HDD first and then USB. File access uses the XDK C runtime path mapping; confirm the device aliases on the target dashboard/storage setup.

## Capture format

Version 1 begins with an `X36MOCAP` header followed by frame count and joint count. Each frame contains elapsed milliseconds relative to the start of that take, tracking ID, and XYZ coordinates plus tracking flags for the 20 Kinect v1 joints.

## Important verification note

The code and Visual Studio deployment settings are committed but have not been compiled or run with the user's exact Xbox 360 XDK. The Xbox 360 SDK's NUI and D3DX headers/import libraries, project deployment target, and Neighborhood auto-launch must be verified with the actual toolchain and console. Do not treat this source milestone as a verified XEX or successful hardware launch.
