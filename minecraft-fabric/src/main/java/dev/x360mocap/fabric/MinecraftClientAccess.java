package dev.x360mocap.fabric;

import net.minecraft.client.MinecraftClient;

public final class MinecraftClientAccess {
    private MinecraftClientAccess() {}
    public static boolean playerReady() {
        MinecraftClient client = MinecraftClient.getInstance();
        return client.player != null && client.getNetworkHandler() != null;
    }
}
