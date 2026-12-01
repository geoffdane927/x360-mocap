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
    @Inject(method = "reloadPlayerRenderers", at = @At("RETURN"))
    private static void x360mocap$createGeckoRenderers(
            EntityRendererFactory.Context context,
            CallbackInfoReturnable<Map<String, EntityRenderer<? extends PlayerEntity>>> cir) {
        KinectRendererHolder.initialize(context);
    }
}
