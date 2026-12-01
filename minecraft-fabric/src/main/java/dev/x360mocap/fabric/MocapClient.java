package dev.x360mocap.fabric;

import net.fabricmc.api.ClientModInitializer;
import net.fabricmc.fabric.api.client.event.lifecycle.v1.ClientTickEvents;
import net.fabricmc.fabric.api.client.networking.v1.ClientPlayConnectionEvents;
import net.fabricmc.fabric.api.client.networking.v1.ClientPlayNetworking;
import net.fabricmc.fabric.api.networking.v1.PacketByteBufs;
import net.minecraft.network.PacketByteBuf;

import java.io.IOException;
import java.net.DatagramPacket;
import java.net.DatagramSocket;
import java.net.InetSocketAddress;
import java.net.SocketException;
import java.nio.ByteBuffer;
import java.nio.ByteOrder;
import java.util.UUID;

public class MocapClient implements ClientModInitializer {
    private static final int UDP_PORT = 27961;
    private static final int PACKET_BYTES = 280;

    private static volatile Pose latestLocalPose;
    private static volatile boolean udpRunning;
    private static long lastSent;

    @Override
    public void onInitializeClient() {
        ClientPlayNetworking.registerGlobalReceiver(MocapMod.POSE_S2C, (client, handler, buf, responseSender) -> {
            if (buf.readableBytes() != 16 + Pose.JOINT_COUNT * 13) return;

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
        ClientPlayConnectionEvents.DISCONNECT.register((handler, client) -> {
            client.execute(() -> {
                PoseStore.clear();
                latestLocalPose = null;
            });
        });

        // Network sends happen on the Minecraft client thread, not the UDP thread.
        // There is no Kinect movement/control mode: a live pose only drives animation.
        ClientTickEvents.END_CLIENT_TICK.register(client -> {
            if (client.player == null || client.world == null) return;

            Pose pose = latestLocalPose;
            long now = System.currentTimeMillis();
            if (pose == null || now - pose.receivedAt > 500 || now - lastSent < 50) return;
            if (!ClientPlayNetworking.canSend(MocapMod.POSE_C2S)) return;

            lastSent = now;
            PacketByteBuf out = PacketByteBufs.create();
            for (int i = 0; i < Pose.JOINT_COUNT; i++) {
                out.writeFloat(pose.x(i));
                out.writeFloat(pose.y(i));
                out.writeFloat(pose.z(i));
                out.writeBoolean(pose.has(i));
            }
            ClientPlayNetworking.send(MocapMod.POSE_C2S, out);
        });
    }

    private static void startUdpListener() {
        Thread thread = new Thread(() -> {
            try (DatagramSocket udp = new DatagramSocket(null)) {
                // Explicit IPv4 loopback is important: the Python receiver forwards to
                // 127.0.0.1. InetAddress.getLoopbackAddress() can choose ::1 on Windows.
                udp.setReuseAddress(true);
                udp.bind(new InetSocketAddress("127.0.0.1", UDP_PORT));
                udp.setSoTimeout(1000);
                udpRunning = true;

                byte[] bytes = new byte[2048];
                while (udpRunning) {
                    DatagramPacket packet = new DatagramPacket(bytes, bytes.length);
                    try {
                        udp.receive(packet);
                    } catch (java.net.SocketTimeoutException ignored) {
                        continue;
                    }

                    if (packet.getLength() != PACKET_BYTES) continue;
                    ByteBuffer data = ByteBuffer.wrap(packet.getData(), packet.getOffset(), packet.getLength())
                            .order(ByteOrder.BIG_ENDIAN);

                    if (data.get() != 'X' || data.get() != '3' || data.get() != 'L' || data.get() != 'S') continue;
                    int version = data.getInt();
                    data.getInt(); // Xbox elapsed milliseconds
                    data.getInt(); // Kinect tracking id
                    int count = data.getInt();
                    if (version != 1 || count != Pose.JOINT_COUNT) continue;

                    Pose pose = new Pose(new UUID(0L, 0L));
                    boolean validPacket = true;
                    for (int i = 0; i < Pose.JOINT_COUNT; i++) {
                        float x = data.getFloat();
                        float y = data.getFloat();
                        float z = data.getFloat();
                        boolean tracked = data.get() != 0;

                        // Untracked joints may contain placeholder coordinates; ignore them.
                        if (tracked && (!Float.isFinite(x) || !Float.isFinite(y) || !Float.isFinite(z)
                                || Math.abs(x) > 5.0f || Math.abs(y) > 5.0f || z < 0.0f || z > 8.0f)) {
                            validPacket = false;
                            break;
                        }
                        pose.joints[i][0] = tracked ? x : 0.0f;
                        pose.joints[i][1] = tracked ? y : 0.0f;
                        pose.joints[i][2] = tracked ? z : 0.0f;
                        pose.tracked[i] = tracked;
                    }

                    if (validPacket) {
                        pose.receivedAt = System.currentTimeMillis();
                        latestLocalPose = pose;
                    }
                }
            } catch (SocketException e) {
                System.err.println("[x360mocap] Cannot bind 127.0.0.1:" + UDP_PORT + ": " + e.getMessage());
            } catch (IOException e) {
                if (udpRunning) System.err.println("[x360mocap] UDP listener: " + e.getMessage());
            } finally {
                udpRunning = false;
            }
        }, "x360mocap-udp");
        thread.setDaemon(true);
        thread.start();
    }
}
