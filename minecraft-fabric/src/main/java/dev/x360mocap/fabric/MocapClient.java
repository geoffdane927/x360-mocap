package dev.x360mocap.fabric;

import net.fabricmc.api.ClientModInitializer;
import net.fabricmc.fabric.api.client.event.lifecycle.v1.ClientTickEvents;
import net.fabricmc.fabric.api.client.keybinding.v1.KeyBindingHelper;
import net.fabricmc.fabric.api.client.networking.v1.ClientPlayNetworking;
import net.minecraft.client.option.KeyBinding;
import net.minecraft.client.util.InputUtil;
import net.minecraft.network.PacketByteBuf;
import net.fabricmc.fabric.api.networking.v1.PacketByteBufs;
import net.minecraft.text.Text;
import org.lwjgl.glfw.GLFW;

import java.io.IOException;
import java.net.DatagramPacket;
import java.net.DatagramSocket;
import java.net.InetAddress;
import java.net.InetSocketAddress;
import java.net.SocketException;
import java.nio.ByteBuffer;
import java.nio.ByteOrder;
import java.util.UUID;

public class MocapClient implements ClientModInitializer {
    private static final int UDP_PORT = 27961;
    private static final int PACKET_BYTES = 280;
    private static final KeyBinding TOGGLE = new KeyBinding(
            "key.x360mocap.toggle", InputUtil.Type.KEYSYM, GLFW.GLFW_KEY_K, "category.x360mocap");
    private static DatagramSocket socket;
    private static volatile boolean running;
    private static volatile Pose latestLocalPose;
    private static boolean enabled;
    private static long lastSent;
    private static float calibratedHipX;
    private static boolean calibrated;

    @Override
    public void onInitializeClient() {
        KeyBindingHelper.registerKeyBinding(TOGGLE);
        ClientPlayNetworking.registerGlobalReceiver(MocapMod.POSE_S2C, (client, handler, buf, responseSender) -> {
            UUID id = buf.readUuid();
            Pose pose = new Pose(id);
            for (int i = 0; i < Pose.JOINT_COUNT; i++) {
                pose.joints[i][0] = buf.readFloat();
                pose.joints[i][1] = buf.readFloat();
                pose.joints[i][2] = buf.readFloat();
                pose.tracked[i] = buf.readBoolean();
            }
            pose.receivedAt = System.currentTimeMillis();
            client.execute(() -> PoseStore.put(pose));
        });
        startUdpListener();

        ClientTickEvents.END_CLIENT_TICK.register(client -> {
            while (TOGGLE.wasPressed()) {
                enabled = !enabled;
                Pose current = latestLocalPose;
                calibrated = enabled && current != null && current.has(0);
                if (calibrated) calibratedHipX = current.x(0);
                if (client.player != null) {
                    client.player.sendMessage(Text.literal(enabled
                            ? "Kinect control ON - walk in place; lean sideways to strafe"
                            : "Kinect control OFF"), true);
                }
            }
            if (!enabled || client.player == null || client.world == null) return;
            Pose pose = latestLocalPose;
            if (pose == null || System.currentTimeMillis() - pose.receivedAt > 500) return;
            // Walk-in-place: lifting either knee above its normal hanging position
            // generates forward motion. The local player keeps their normal look yaw.
            if (pose.has(0) && pose.has(13) && pose.has(17)) {
                float leftLift = Math.max(0.0f, pose.y(13) - pose.y(0) + 0.34f);
                float rightLift = Math.max(0.0f, pose.y(17) - pose.y(0) + 0.34f);
                float lift = Math.min(0.55f, Math.max(leftLift, rightLift));
                float forward = Math.max(0.0f, lift - 0.06f) * 0.34f;
                if (!calibrated) {
                    calibratedHipX = pose.x(0);
                    calibrated = true;
                }
                // Shift left/right from the calibrated standing position to strafe.
                float strafe = clamp((pose.x(0) - calibratedHipX) * 1.15f, -0.16f, 0.16f);
                if (forward > 0.008f || Math.abs(strafe) > 0.008f) {
                    float yaw = (float) Math.toRadians(client.player.getYaw());
                    double vx = -Math.sin(yaw) * forward + Math.cos(yaw) * strafe;
                    double vz = Math.cos(yaw) * forward + Math.sin(yaw) * strafe;
                    client.player.setVelocity(vx, client.player.getVelocity().y, vz);
                }
            }
        });
    }

    private static void startUdpListener() {
        Thread thread = new Thread(() -> {
            try (DatagramSocket udp = new DatagramSocket(null)) {
                socket = udp;
                udp.setReuseAddress(true);
                udp.bind(new InetSocketAddress(InetAddress.getLoopbackAddress(), UDP_PORT));
                udp.setSoTimeout(1000);
                running = true;
                byte[] bytes = new byte[2048];
                while (running) {
                    DatagramPacket packet = new DatagramPacket(bytes, bytes.length);
                    try { udp.receive(packet); }
                    catch (java.net.SocketTimeoutException ignored) { continue; }
                    if (packet.getLength() != PACKET_BYTES) continue;
                    ByteBuffer data = ByteBuffer.wrap(packet.getData(), packet.getOffset(), packet.getLength())
                            .order(ByteOrder.BIG_ENDIAN);
                    if (data.get() != 'X' || data.get() != '3' || data.get() != 'L' || data.get() != 'S') continue;
                    int version = data.getInt();
                    data.getInt(); // Xbox-side elapsed milliseconds
                    data.getInt(); // Kinect tracking id
                    int count = data.getInt();
                    if (version != 1 || count != Pose.JOINT_COUNT) continue;
                    Pose pose = new Pose(new UUID(0L, 0L));
                    for (int i = 0; i < Pose.JOINT_COUNT; i++) {
                        float x = data.getFloat(), y = data.getFloat(), z = data.getFloat();
                        boolean tracked = data.get() != 0;
                        if (!Float.isFinite(x) || !Float.isFinite(y) || !Float.isFinite(z)) {
                            pose = null;
                            break;
                        }
                        pose.joints[i][0] = x;
                        pose.joints[i][1] = y;
                        pose.joints[i][2] = z;
                        pose.tracked[i] = tracked;
                    }
                    if (pose != null) {
                        pose.receivedAt = System.currentTimeMillis();
                        latestLocalPose = pose;
                        sendPoseToServer(pose);
                    }
                }
            } catch (SocketException e) {
                System.err.println("[x360mocap] Cannot bind UDP " + UDP_PORT + ": " + e.getMessage());
            } catch (IOException e) {
                if (running) System.err.println("[x360mocap] UDP receiver: " + e.getMessage());
            } finally {
                running = false;
                socket = null;
            }
        }, "x360mocap-udp");
        thread.setDaemon(true);
        thread.start();
    }

    private static void sendPoseToServer(Pose pose) {
        long now = System.currentTimeMillis();
        if (now - lastSent < 50) return;
        lastSent = now;
        if (MinecraftClientAccess.playerReady() && ClientPlayNetworking.canSend(MocapMod.POSE_C2S)) {
            PacketByteBuf buf = PacketByteBufs.create();
            for (int i = 0; i < Pose.JOINT_COUNT; i++) {
                buf.writeFloat(pose.x(i));
                buf.writeFloat(pose.y(i));
                buf.writeFloat(pose.z(i));
                buf.writeBoolean(pose.has(i));
            }
            ClientPlayNetworking.send(MocapMod.POSE_C2S, buf);
        }
    }

    private static float clamp(float value, float min, float max) {
        return Math.max(min, Math.min(max, value));
    }

    public static Pose localPose() { return latestLocalPose; }
}
