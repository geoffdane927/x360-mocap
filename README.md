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

## Visual Studio 2010 build and automatic launch

Open **`x360-mocap.sln`** in **Visual Studio 2010** with the full Microsoft Xbox 360 XDK and its Visual C++ Xbox 360 platform integration installed. Select **Release | Xbox 360**, then use **Build Solution**.

The project is configured to:
1. Compile and package `default.xex` using the XDK's Xbox 360 toolset.
2. Deploy `default.xex` **and the required NaturalInput tracking database files** from `%XEDK%\\Redist\\xbox\\NaturalInput\\Databases` to the console's remote root.
3. Run `%XEDK%\\bin\\win32\\xbreboot.exe $(RemotePath)` after deployment, which tells the default Neighborhood console to launch the deployed title.

The NaturalInput database deployment is essential: without those files, `NuiInitialize` can return `0x8301000D` (`E_NUI_DATABASE_NOT_FOUND`) even though the Kinect itself works in retail games.

### One-time console setup

- Install and enable the `xbdm.xex` plugin on the console (DashLaunch on an RGH/JTAG console), then reboot.
- Open Xbox 360 Neighborhood and add your console.
- Set that console as the **Default Console** in Neighborhood.
- Confirm the console is reachable from the PC before building. The XDK deploy and launch steps require the Neighborhood/XBDM connection; they cannot select an arbitrary console by themselves.

If deployment or launch fails, the XEX should still be present in `build\\Release\\bin\\default.xex` when compilation succeeded. Check the XDK build output for the deployment or `xbreboot.exe` error. You can also manually locate and launch the XEX from Neighborhood.

For a command-line compile without automatic console deployment, run `build.bat` from a Windows command prompt (or pass the XDK folder as its first argument). It compiles all `src/*.cpp` files with the XDK Xenon compiler, links the NUI/D3D libraries, and packages `build/Release/bin/default.xex`.

Required headers/libraries are the XDK NUI API, Xbox 360 XInput (provided by the XDK title libraries), D3D9, and D3DX9 shader compiler. The renderer is Xenon-specific: shader-based (no fixed-function pipeline), uses a vertex buffer, and creates CPU-updated textures in `D3DFMT_LIN_A8R8G8B8`.

See [docs/XDK_INTEGRATION.md](docs/XDK_INTEGRATION.md).

## Implementation / verification

The repository contains the D3D9 two-panel interface, RGB stream upload, live skeleton drawing, controller navigation, take scanning/loading, playback rendering, and save workflow. **It has not yet been compiled with an Xbox 360 XDK or tested on a physical console/Kinect.** The Visual Studio deployment/launch steps are configured but remain unverified on the user's exact XDK installation.
