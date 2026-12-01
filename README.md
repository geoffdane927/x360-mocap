# x360-mocap

Native Xbox 360 Kinect motion-capture recorder and skeleton viewer.

## Controls
- **A**: Start recording / stop and save.
- **D-pad left/right**: Select a saved take.
- **A** while a take is selected: Play / pause.
- **B**: Return to live skeleton view.
- **Back**: Toggle camera/skeleton layout.

## Build target
This is an Xbox 360 XDK title. It is not a Windows Kinect SDK application. Build with an XDK installation that provides the Xbox 360 platform, NUI headers/libraries, and Direct3D 9.

The NUI link set for Xbox 360 samples includes `nuiapi`, `nuihandles`, and `st`. The project must be built with the Xbox 360 platform and the matching XDK toolset.

## Capture format
Takes are written to `Hdd1:\\Mocap\\TAKE000.MOC` (with a USB fallback) using a versioned binary format. A take stores timestamps and all tracked joint positions; it does not store a video file.

## Current implementation status
- Recording state machine and A-button edge detection.
- Versioned take serialization and playback cursor.
- Live skeleton data acquisition and timestamped recording.
- Kinect NUI initialization and skeleton polling.
- Camera panel currently reports stream status; RGB texture acquisition/display is isolated as the next hardware integration step because the Xbox 360 XDK's NUI image-frame interface differs between XDK drops. No fake camera image is generated.

See [docs/XDK_INTEGRATION.md](docs/XDK_INTEGRATION.md) before building.


**Important:** this repository is currently a capture/backend foundation. It is not yet the complete visual mocap application requested: a D3D9/XUI screen, live RGB image stream, on-screen skeleton renderer, take browser, and user-accessible playback controls still need to be implemented and tested on an Xbox 360 with the matching XDK.
