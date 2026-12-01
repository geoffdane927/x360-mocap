package dev.x360mocap.fabric.client;

import net.minecraft.client.render.entity.EntityRendererFactory;

/** Created during the vanilla player-renderer reload, when the renderer context is available. */
public final class KinectRendererHolder {
    private static volatile KinectPlayerRenderer classic;
    private static volatile KinectPlayerRenderer slim;

    private KinectRendererHolder() {}

    public static synchronized void initialize(EntityRendererFactory.Context context) {
        classic = new KinectPlayerRenderer(context, false);
        slim = new KinectPlayerRenderer(context, true);
    }

    public static KinectPlayerRenderer get(String skinModel) {
        return "slim".equals(skinModel) ? slim : classic;
    }
}
