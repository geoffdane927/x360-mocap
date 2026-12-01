# x360-mocap

Native Xbox 360 Kinect v1 motion-capture recorder, RGB monitor, and 3D skeleton playback viewer.

## Interface

The 1280x720 D3D9 interface displays the Kinect RGB camera feed on the left and a 20-joint skeleton projection on the right. The skeleton is captured and stored as camera-space XYZ coordinates in metres; depth (Z) also affects the live skeleton projection. The lower status bar shows recording/playback state, selected take, and recorded frame count.

## Controller

- **A** — Start recording; press A again to stop and save.
- **D-pad left/right** — Select a saved take.
- **X** — Play the selected take; press again to stop playback.
- **B** — Stop playback and return to live tracking.
- **Back + Start** — Exit.

## Storage

New takes are saved first to game:\\Mocap\\TAKE000.MOC. On Xbox 360, game:\\ aliases the currently running application's directory, so this keeps the Mocap folder beside the launched XEX without requiring a separately mounted HDD or USB device. If that location cannot be written, the app falls back to Hdd1:\\Mocap, Usb0:\\Mocap, then Usb1:\\Mocap. Existing takes are scanned/loaded from those same locations.

The .MOC file contains timestamped 20-joint XYZ skeleton frames and tracking flags. It does not contain recorded camera video. Version 2 explicitly marks coordinates as Kinect v1 camera-space metres and records the joint layout; the loader remains backward-compatible with version 1 takes.

## Live streaming to Windows

The console can send each tracked skeleton frame to a Windows PC over your local network using UDP. This is skeleton-only streaming (timestamp, tracking ID, and 20 XYZ joints in metres); the RGB camera image is not sent.

1. On Windows, run `tools\\run_windows_receiver.bat` (Python 3 required), or run `py -3 tools\\windows_receiver.py`. The receiver listens on UDP port **27960** and displays the live 3D skeleton.
2. The Xbox app is hardcoded to send to **10.10.20.113:27960**; no `stream.cfg` file is needed.
3. Allow Python (or the receiver script) to receive UDP traffic on port **27960** in Windows Firewall. Start the receiver before launching the Xbox app.

The Xbox UI reports the destination as `UDP stream -> 10.10.20.113:27960`. To change the destination later, edit `STREAM_PC_IP` in `src/streaming.cpp` and rebuild. The wire protocol is documented in [docs/XDK_INTEGRATION.md](docs/XDK_INTEGRATION.md).


## Minecraft 1.20.1 (Fabric) full-body companion

A Fabric 1.20.1 companion mod is in [minecraft-fabric](minecraft-fabric/README.md). It consumes the existing Xbox UDP stream without changing the console destination: the Windows receiver now forwards each valid skeleton datagram to localhost UDP **27961**, where the mod listens. The mod relays tracked 3D poses through Fabric play networking so other modded players in the same world see the animated player model. Press **K** in Minecraft to toggle Kinect-driven walk-in-place movement. All players who need to see the animation must install the mod and Fabric API.

The GitHub Actions workflow builds the mod and publishes a downloadable jar artifact: [Minecraft Fabric build workflow](https://github.com/geoffdane927/x360-mocap/actions/workflows/minecraft-fabric-build.yml). This initial companion implementation is not yet validated in a live Essential multiplayer session; see its README for installation and known limitations.

## Minecraft 1.20.1 Fabric + GeckoLib companion

The companion mod in [minecraft-fabric](minecraft-fabric/README.md) now uses GeckoLib 4.7.4 to render Kinect-driven head, arm and leg movement on the player's normal skin. Kinect no longer controls walking or strafing; normal Minecraft movement is unchanged. The updated receiver forwards the Xbox's UDP 27960 packets to the mod on IPv4 loopback UDP 27961. Every player who should see the animation needs Fabric API and the companion mod (GeckoLib 4.7.4 is bundled inside its jar).

The current implementation replaces the remote player's rendered body only while a fresh Kinect pose is available. Armor, held items, capes and elytra are not yet reproduced by the GeckoLib replacement renderer. See [the Fabric companion README](minecraft-fabric/README.md) for installation and limitations.

## Visual Studio 2010 build and automatic launch

Open x360-mocap.sln in Visual Studio 2010 with the full Microsoft Xbox 360 XDK and its Visual C++ Xbox 360 platform integration installed. Select **Release | Xbox 360**, then use **Build Solution**.

The project is configured to:
1. Compile and package default.xex using the XDK's Xbox 360 toolset.
2. Deploy default.xex and the required NaturalInput tracking database files from %XEDK%\\Redist\\xbox\\NaturalInput\\Databases to the console's remote root.
3. Run %XEDK%\\bin\\win32\\xbreboot.exe $(RemotePath) after deployment, which tells the default Neighborhood console to launch the deployed title.

The NaturalInput database deployment is essential: without those files, NuiInitialize can return 0x8301000D (E_NUI_DATABASE_NOT_FOUND) even though the Kinect itself works in retail games.

### One-time console setup

- Install and enable the xbdm.xex plugin on the console (DashLaunch on an RGH/JTAG console), then reboot.
- Open Xbox 360 Neighborhood and add your console.
- Set that console as the **Default Console** in Neighborhood.
- Confirm the console is reachable from the PC before building. The XDK deploy and launch steps require the Neighborhood/XBDM connection; they cannot select an arbitrary console by themselves.

If deployment or launch fails, the XEX should still be present in build\\Release\\bin\\default.xex when compilation succeeded. Check the XDK build output for the deployment or xbreboot.exe error. You can also manually locate and launch the XEX from Neighborhood.

For a command-line compile without automatic console deployment, run build.bat from a Windows command prompt (or pass the XDK folder as its first argument). It compiles all src/*.cpp files with the XDK Xenon compiler, links the NUI/D3D libraries, and packages build/Release/bin/default.xex.

Required headers/libraries are the XDK NUI API, Xbox 360 XInput (provided by the XDK title libraries), D3D9, D3DX9 shader compiler, and XNet/Winsock (xnet.lib). The renderer queries the console's active display mode with XGetVideoMode and sizes its back buffer/viewport to that mode (capped at 1280x720). It follows the Xbox 360 presentation-parameter pattern (leaving desktop-only fullscreen/window fields at zero), enables the Xbox 360 depth-stencil surface, and compiles vs_3_0/ps_3_0 shader microcode offline with the XDK fxc.exe pre-build step; the console does not need to compile HLSL at runtime. Text is drawn as colored geometry rather than relying on a lockable font texture. The RGB camera texture and its shader are optional, so a camera-texture failure does not prevent the skeleton/status UI from starting. The renderer is Xenon-specific: shader-based (no fixed-function pipeline), uses a vertex buffer, and creates CPU-updated camera textures in D3DFMT_LIN_A8R8G8B8.

See docs/XDK_INTEGRATION.md.

## Implementation / verification

The project includes a dedicated color-stream event, skeleton/depth tracking, RGB texture upload, 3D XYZ capture/playback, controller navigation, storage fallback logic, and optional UDP skeleton streaming to Windows. **The latest changes have not yet been compiled with the user's Xbox 360 XDK or tested on the physical console/Kinect.** The Visual Studio deployment/launch steps are configured but remain unverified on the user's exact XDK installation.
