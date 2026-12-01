package dev.x360mocap.fabric.client;

import net.minecraft.client.network.AbstractClientPlayerEntity;
import net.minecraft.client.render.VertexConsumerProvider;
import net.minecraft.client.render.entity.EntityRendererFactory;
import net.minecraft.client.util.math.MatrixStack;
import software.bernie.geckolib.renderer.GeoReplacedEntityRenderer;

/** GeckoLib renderer used only when a valid Kinect pose exists for a player. */
public final class KinectPlayerRenderer
        extends GeoReplacedEntityRenderer<AbstractClientPlayerEntity, KinectPlayerAnimatable> {

    public KinectPlayerRenderer(EntityRendererFactory.Context context, boolean slim) {
        super(context, new KinectPlayerGeoModel(slim), new KinectPlayerAnimatable());
    }

    @Override
    public void render(AbstractClientPlayerEntity player, float yaw, float tickDelta,
                       MatrixStack matrices, VertexConsumerProvider vertexConsumers, int light) {
        KinectPlayerAnimatable.setCurrentPlayer(player);
        try {
            super.render(player, yaw, tickDelta, matrices, vertexConsumers, light);
        } finally {
            KinectPlayerAnimatable.clearCurrentPlayer();
        }
    }
}
