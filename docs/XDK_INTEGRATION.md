# Xbox 360 XDK integration

## NUI device setup

The Xbox 360 XDK's NuiInitialize takes two arguments: subsystem flags and a hardware-thread selector. This project requests color, skeleton, and depth/player-index support, and passes NUI_INITIALIZE_DEFAULT_HARDWARE_THREAD as the second argument. It then registers the NUI frame-end event, explicitly enables skeleton tracking, and opens color and depth/player-index streams.

Required runtime data: Xbox 360 NUI loads tracking databases from $(XEDK)\\Redist\\xbox\\NaturalInput\\Databases. The Visual Studio deployment mapping copies that directory's contents to the same remote root as default.xex. Omitting these files can make NuiInitialize fail with 0x8301000D (E_NUI_DATABASE_NOT_FOUND) even when the Kinect works in retail games. This deployment mapping follows the Microsoft XDK NaturalInput sample projects.

The RGB stream is opened with its own auto-reset color-frame event. PollColor waits for that event before calling NuiImageStreamGetNextFrame; the NUI frame-end event alone is not a reliable indication that a new RGB frame is ready. The frame is locked with D3DLOCKED_RECT, copied row-by-row using the source Pitch, unlocked, and released with NuiImageStreamReleaseFrame. Errors from GetNextFrame and LockRect are recorded in the Kinect status string. The D3D9 renderer uploads the buffer to a 640x480 linear-layout texture. RGB preview is live-only and is not embedded in the take file.

NUI_SKELETON_DATA.SkeletonPositions provides the camera-space X, Y, and Z positions for each Kinect v1 joint. These values are metres. The recorder copies all three floats, plus each joint's tracking state, into every timestamped frame.

## Renderer

src/ui.cpp creates a D3D9 device using the console's XGetVideoMode dimensions (capped at 1280x720) and the Xbox 360 presentation-parameter pattern. It intentionally leaves Windowed, FullScreen_RefreshRateInHz, and hDeviceWindow zeroed rather than assigning desktop-style fullscreen values. The XDK fxc.exe pre-build step compiles the HLSL source files in src/ to xvs_3_0/xps_3_0 shader microcode and writes generated C headers into the intermediate build directory. The title loads those precompiled shader arrays with CreateVertexShader/CreatePixelShader; it does not attempt runtime HLSL compilation on the console. The Xbox 360 GPU does not use the desktop D3D9 fixed-function pipeline, so this renderer does not call DrawPrimitiveUP or rely on fixed-function vertex formats. The font is an embedded 8x8 bitmap atlas (src/font8x8.h). The camera texture and font atlas use the Xenon linear texture format D3DFMT_LIN_A8R8G8B8; CPU updates use LockRect/UnlockRect.

The skeleton panel is a 2D screen projection for readability, but uses the captured Z coordinate for perspective scaling. The saved motion data is full XYZ, not a 2D projection.

## Visual Studio 2010 build and deploy

Open x360-mocap.sln with Visual Studio 2010 and the full Xbox 360 XDK installed, including the XDK's Xbox 360 C++ platform integration. Build Release | Xbox 360.

The project file uses the XDK 2010-01 platform toolset and declares a CopyToHardDrive deployment target. It deploys default.xex and the XDK NaturalInput database files from $(XEDK)\\Redist\\xbox\\NaturalInput\\Databases to the console's remote root. The post-build event runs:

    "%XEDK%\\bin\\win32\\xbreboot.exe" $(RemotePath)

This asks the XDK reboot/launch utility to start the deployed XEX on the configured default console. The target console must already be registered and selected as Default Console in Xbox 360 Neighborhood, and XBDM must be running. On an RGH/JTAG console, this normally means enabling xbdm.xex in DashLaunch and rebooting.

The build output is build\\Release\\bin\\default.xex. If compilation/linking succeeds but deployment fails, inspect the deployment/post-build error separately and launch the output manually through Neighborhood.

## Storage

The app saves first to game:\\Mocap\\TAKE000.MOC. The Xbox 360 Game: root is a shortcut to the currently loaded application's directory, i.e. the directory containing its XEX. This makes game:\\Mocap the preferred app-local storage location. If creation or writing there fails, the app tries Hdd1:\\Mocap, Usb0:\\Mocap, and Usb1:\\Mocap in that order. Startup scanning and take loading check all four locations.

The save routine stops recording once and retains the take in memory while attempting fallback locations. The status line reports per-location CreateDirectory errors and the final C runtime file error if every write fails.

## Capture format

Version 2 files begin with the eight-byte X36MOCAP signature, version, frame count, joint count, coordinate-system ID, units ID, joint-layout ID, and a reserved word. The coordinate-system ID identifies Kinect v1 camera space, the units ID identifies metres, and the joint-layout ID identifies the project's 20-joint Kinect v1 ordering. Each frame then contains elapsed milliseconds relative to the start of the take, tracking ID, and XYZ coordinates plus tracking flags for all 20 joints.

The loader also accepts version 1 files, whose frame records already contain XYZ floats but have no coordinate-system metadata. This preserves compatibility with existing takes and makes the v2 format self-describing for a future converter.

## Live UDP streaming to Windows

The title initializes XNet/Winsock and sends one UDP datagram for each tracked skeleton frame to the built-in destination **10.10.20.113:27960**. No config file is read or required. To change the destination, edit STREAM_PC_IP in src/streaming.cpp and rebuild.

The wire format is network byte order, protocol version 1:
- 20-byte header: ASCII X3LS, uint32 version, uint32 elapsed milliseconds, uint32 Kinect tracking ID, uint32 joint count (20).
- 20 joint records in the project's Kinect v1 joint order. Each record is float32 X metres, float32 Y metres, float32 Z metres, and one byte tracking flag.
- Datagram length is 280 bytes. All numeric fields, including IEEE-754 float bit patterns, are serialized big-endian.

The Windows receiver is tools/windows_receiver.py and uses only Python's standard library (Tkinter + UDP sockets). Run tools/run_windows_receiver.bat or py -3 tools\\windows_receiver.py. It listens on UDP 27960, draws the 3D points using a perspective projection, and shows packet source and status. Windows Firewall must allow inbound UDP on the chosen port. The PC and Xbox must be reachable on the same LAN. The stream contains skeleton data only, not RGB camera video.

## Important verification note

The source and Visual Studio deployment settings have not been compiled or run with the user's exact Xbox 360 XDK. The D3DPOOL_DEFAULT correction and UDP/XNet imports also require confirmation against the exact installed XDK library set. In particular, verify game:\\ write access on the target launch location and test the RGB event stream on the physical console. Do not treat this source milestone as a verified XEX or successful hardware launch.
