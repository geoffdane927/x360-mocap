package dev.x360mocap.fabric.mixin;

import dev.x360mocap.fabric.Pose;
import dev.x360mocap.fabric.PoseStore;
import dev.x360mocap.fabric.client.KinectPlayerRenderer;
import dev.x360mocap.fabric.client.KinectRendererHolder;
import net.minecraft.client.network.AbstractClientPlayerEntity;
import net.minecraft.client.render.VertexConsumerProvider;
import net.minecraft.client.render.entity.PlayerEntityRenderer;
import net.minecraft.client.util.math.MatrixStack;
import org.spongepowered.asm.mixin.Mixin;
import org.spongepowered.asm.mixin.injection.At;
import org.spongepowered.asm.mixin.injection.Inject;
import org.spongepowered.asm.mixin.injection.callback.CallbackInfo;

@Mixin(PlayerEntityRenderer.class)
public abstract class PlayerEntityRendererMixin {
    @Inject(
        method = "render(Lnet/minecraft/client/network/AbstractClientPlayerEntity;FFLnet/minecraft/client/util/math/MatrixStack;Lnet/minecraft/client/render/VertexConsumerProvider;I)V",
        at = @At("HEAD"),
        cancellable = true
    )
    private void x360mocap$renderGeckoPose(AbstractClientPlayerEntity player, float yaw, float tickDelta,
                                           MatrixStack matrices, VertexConsumerProvider vertexConsumers,
                                           int light, CallbackInfo ci) {
        Pose pose = PoseStore.get(player.getUuid());
        if (pose == null) return;

        KinectPlayerRenderer renderer = KinectRendererHolder.get(player.getModel());
        if (renderer == null) return;

        try {
            renderer.render(player, yaw, tickDelta, matrices, vertexConsumers, light);
            ci.cancel();
        } catch (RuntimeException exception) {
            // If a third-party renderer/resource is incompatible, keep vanilla rendering
            // rather than crashing world rendering.
            System.err.println("[x360mocap] GeckoLib player render failed; using vanilla renderer: "
                    + exception.getMessage());
        }
    }
}
