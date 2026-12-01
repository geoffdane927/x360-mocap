# Xbox 360 Kinect Mocap - Fabric 1.20.1 companion

This is the Minecraft-side companion for the native Xbox 360 Kinect app in the parent repository.

## Data path

Xbox 360 Kinect app -> UDP 27960 -> `tools/windows_receiver.py` -> localhost UDP 27961 -> Fabric client mod -> Fabric play networking -> all modded clients.

The existing Windows receiver remains the Xbox's UDP destination and forwards each valid 280-byte X3LS v1 skeleton datagram to localhost port 27961. The Fabric mod reads that local feed, sends the 20-joint XYZ pose to the integrated/dedicated server, and the server relays it to players in the same dimension. Every player who should see the full-body animation needs this mod installed. No separate server-only jar is needed when the host runs the mod in their client; the mod includes the common server networking initializer.

## Build

Requires JDK 17 and Gradle 8.x.

From this directory:
```bat
gradle build
```
The jar is created in `build/libs/x360-mocap-1.0.0.jar`.

Install the jar in the `mods` folder for the Minecraft 1.20.1 Fabric installation on every participant. Install Fabric API 0.92.2+1.20.1 as well.

## Run

1. Start Minecraft with the mod and Fabric API.
2. Start `tools/run_windows_receiver.bat` from the parent repository on the same Windows PC as Minecraft.
3. Launch the Xbox 360 mocap app. Its current destination is 10.10.20.113:27960, so this PC must still have that IPv4 address (or change `STREAM_PC_IP` in `src/streaming.cpp` and rebuild the Xbox app).
4. In Minecraft press **K** to enable/disable Kinect movement control.
5. Walk in place to move forward. Arm, leg, torso and head angles are replicated to other modded players.

The Fabric mod listens on 127.0.0.1:27961. It does not replace the receiver GUI: keep that running so the Kinect datagrams are forwarded.

## Controls and limitations

- **K** toggles Kinect-driven movement.
- Raise alternating knees to walk forward; shift your hips left/right from the position captured when you press K to strafe. Normal mouse/keyboard look direction still determines forward direction.
- Body pose updates are sent at up to 20 Hz and expire after 1.5 seconds without packets.
- Skeleton animation uses the vanilla player model, so skins, armor layers and held items remain vanilla-rendered.
- The initial movement mapping is deliberately conservative. Jumping, crouching, strafing, calibration and configurable mapping are planned follow-up improvements.
- This is a first implementation; it has not yet been compiled or tested in Minecraft. Validate it in a local test world before joining an Essential multiplayer session.
