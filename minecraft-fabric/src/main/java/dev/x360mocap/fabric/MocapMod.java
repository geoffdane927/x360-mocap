package dev.x360mocap.fabric;

import net.fabricmc.api.ModInitializer;
import net.fabricmc.fabric.api.networking.v1.PlayerLookup;
import net.fabricmc.fabric.api.networking.v1.ServerPlayNetworking;
import net.minecraft.network.PacketByteBuf;
import net.minecraft.server.network.ServerPlayerEntity;
import net.minecraft.util.Identifier;
import net.fabricmc.fabric.api.networking.v1.PacketByteBufs;

public class MocapMod implements ModInitializer {
    public static final String MOD_ID = "x360mocap";
    public static final Identifier POSE_C2S = new Identifier(MOD_ID, "pose");
    public static final Identifier POSE_S2C = new Identifier(MOD_ID, "pose_sync");
    private static final int JOINTS = 20;
    private static final int FLOATS_PER_JOINT = 3;

    @Override
    public void onInitialize() {
        ServerPlayNetworking.registerGlobalReceiver(POSE_C2S, (server, player, handler, buf, responseSender) -> {
            if (buf.readableBytes() != JOINTS * (FLOATS_PER_JOINT * 4 + 1)) return;
            float[] xyz = new float[JOINTS * FLOATS_PER_JOINT];
            boolean[] tracked = new boolean[JOINTS];
            for (int i = 0; i < JOINTS; i++) {
                float x = buf.readFloat();
                float y = buf.readFloat();
                float z = buf.readFloat();
                boolean valid = buf.readBoolean();
                if (!Float.isFinite(x) || !Float.isFinite(y) || !Float.isFinite(z)
                        || Math.abs(x) > 5.0f || Math.abs(y) > 5.0f || z < 0.0f || z > 8.0f) return;
                xyz[i * 3] = x;
                xyz[i * 3 + 1] = y;
                xyz[i * 3 + 2] = z;
                tracked[i] = valid;
            }
            server.execute(() -> {
                if (!player.isDisconnected()) {
                    for (ServerPlayerEntity viewer : PlayerLookup.world(player.getServerWorld())) {
                        PacketByteBuf out = PacketByteBufs.create();
                        out.writeUuid(player.getUuid());
                        for (int i = 0; i < JOINTS; i++) {
                            out.writeFloat(xyz[i * 3]);
                            out.writeFloat(xyz[i * 3 + 1]);
                            out.writeFloat(xyz[i * 3 + 2]);
                            out.writeBoolean(tracked[i]);
                        }
                        ServerPlayNetworking.send(viewer, POSE_S2C, out);
                    }
                }
            });
        });
    }
}
