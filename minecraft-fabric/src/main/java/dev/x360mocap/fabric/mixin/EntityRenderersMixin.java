package dev.x360mocap.fabric.mixin;

import dev.x360mocap.fabric.client.KinectRendererHolder;
import net.minecraft.client.render.entity.EntityRendererFactory;
import net.minecraft.client.render.entity.EntityRenderers;
import net.minecraft.client.render.entity.EntityRenderer;
import net.minecraft.entity.player.PlayerEntity;
import org.spongepowered.asm.mixin.Mixin;
import org.spongepowered.asm.mixin.injection.At;
import org.spongepowered.asm.mixin.injection.Inject;
import org.spongepowered.asm.mixin.injection.callback.CallbackInfoReturnable;

import java.util.Map;

@Mixin(EntityRenderers.class)
public abstract class EntityRenderersMixin {
    /*
     * Use the 1.20.1 intermediary name and full descriptor here. The published
     * runtime log showed that the named selector was not remapped because the
     * refmap was not loaded by this build. method_32177 is the 1.20.1
     * intermediary name for EntityRenderers.reloadPlayerRenderers(Context).
     */
    @Inject(
        method = "method_32177(Lnet/minecraft/class_5617$class_5618;)Ljava/util/Map;",
        at = @At("RETURN")
    )
    private static void x360mocap$createGeckoRenderers(
            EntityRendererFactory.Context context,
            CallbackInfoReturnable<Map<String, EntityRenderer<? extends PlayerEntity>>> cir) {
        KinectRendererHolder.initialize(context);
    }
}
