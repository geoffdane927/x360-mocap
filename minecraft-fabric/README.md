# Xbox 360 Kinect Mocap - Fabric 1.20.1 companion

This companion uses **Fabric 1.20.1 + GeckoLib 4.7.4**. It replaces the remote player's rendered body with a GeckoLib rig textured from that player's normal Minecraft skin whenever a fresh Kinect pose is available. Without a fresh pose, vanilla player rendering is left alone.

## Data path

Xbox 360 Kinect app -> UDP 27960 -> Windows receiver -> UDP 27961 on 127.0.0.1 -> Fabric client -> Fabric play networking -> integrated server -> all modded clients in the same dimension.

The receiver must forward each validated 280-byte X3LS v1 packet to `127.0.0.1:27961`. The mod binds explicitly to IPv4 loopback (not Java's platform-dependent loopback address). The Xbox continues to send to its existing destination `10.10.20.113:27960`.

## Install

Every player who should see the Kinect animation needs:
- Minecraft 1.20.1
- Fabric Loader
- Fabric API 0.92.2+1.20.1
- `x360-mocap-1.1.0.jar` (GeckoLib 4.7.4 is bundled inside this mod)

Install the companion jar and Fabric API in the Minecraft `mods` folder. You do not need to download GeckoLib separately; it is bundled as a nested mod dependency. No K key or movement-control mode is used. Normal Minecraft movement remains entirely keyboard/controller driven.

## Run

1. Start Minecraft with the mod, Fabric API and GeckoLib.
2. Run `tools/run_windows_receiver.bat` on the same PC as Minecraft. Use the updated receiver from this repository; older copies that only draw the skeleton and do not forward UDP packets will not work.
3. Launch the Xbox 360 mocap app.
4. Join a world. When a valid Kinect pose arrives, your head, arms and legs animate automatically. The server relays the 3D pose to other modded players in the same dimension.

## What moves

- Head: positional tilt from the Kinect head/shoulder-center vector. Kinect v1 skeleton data does not provide true face orientation, so independent head yaw is not measured.
- Arms: full left and right arm rotation from shoulder-to-hand vectors.
- Legs: full left and right leg rotation from hip-to-foot vectors.
- The model uses the player's downloaded Minecraft skin, including the classic/slim arm geometry and skin outer layers.
- Pose packets are sent at up to 20 Hz and expire after 1.5 seconds without updates.

## Current limitations

- This replaces the rendered player body only while a live Kinect pose is present. Vanilla rendering returns when the pose times out.
- Armor, held items, capes and elytra are not yet re-rendered by the GeckoLib replacement renderer.
- First-person hands remain Minecraft's normal hand renderer; other players and third-person views show the Kinect pose.
- This is a new GeckoLib rendering implementation. The CI build verifies compilation, but it still needs an in-game visual test on your Fabric 1.20.1 setup and Essential session.
