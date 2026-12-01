package dev.x360mocap.fabric.client;

import net.minecraft.client.network.AbstractClientPlayerEntity;
import net.minecraft.entity.EntityType;
import software.bernie.geckolib.animatable.GeoReplacedEntity;
import software.bernie.geckolib.core.animatable.instance.AnimatableInstanceCache;
import software.bernie.geckolib.core.animation.AnimatableManager;
import software.bernie.geckolib.core.animation.AnimationController;
import software.bernie.geckolib.core.object.PlayState;
import software.bernie.geckolib.util.GeckoLibUtil;

/** GeckoLib's singleton animatable wrapper for vanilla player entities. */
public final class KinectPlayerAnimatable implements GeoReplacedEntity {
    private final AnimatableInstanceCache cache = GeckoLibUtil.createInstanceCache(this);
    private static final ThreadLocal<AbstractClientPlayerEntity> CURRENT_PLAYER = new ThreadLocal<>();

    public static void setCurrentPlayer(AbstractClientPlayerEntity player) {
        CURRENT_PLAYER.set(player);
    }

    public static AbstractClientPlayerEntity currentPlayer() {
        return CURRENT_PLAYER.get();
    }

    public static void clearCurrentPlayer() {
        CURRENT_PLAYER.remove();
    }

    @Override
    public void registerControllers(AnimatableManager.ControllerRegistrar controllers) {
        // A controller keeps GeckoLib's per-player animation state active. Live Kinect
        // joint rotations are applied directly to the model bones in setCustomAnimations.
        controllers.add(new AnimationController<>(this, "kinect_pose", 0, state -> PlayState.CONTINUE));
    }

    @Override
    public AnimatableInstanceCache getAnimatableInstanceCache() {
        return cache;
    }

    @Override
    public EntityType<?> getReplacingEntityType() {
        return EntityType.PLAYER;
    }
}
