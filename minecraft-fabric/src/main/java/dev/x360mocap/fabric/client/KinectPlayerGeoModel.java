package dev.x360mocap.fabric.client;

import dev.x360mocap.fabric.Pose;
import dev.x360mocap.fabric.PoseStore;
import net.minecraft.client.network.AbstractClientPlayerEntity;
import net.minecraft.entity.Entity;
import net.minecraft.util.Identifier;
import software.bernie.geckolib.constant.DataTickets;
import software.bernie.geckolib.core.animatable.model.CoreGeoBone;
import software.bernie.geckolib.core.animation.AnimationState;
import software.bernie.geckolib.model.GeoModel;
import software.bernie.geckolib.model.data.EntityModelData;

/** GeckoLib player rig. The actual player's downloaded skin is used as the model texture. */
public final class KinectPlayerGeoModel extends GeoModel<KinectPlayerAnimatable> {
    private static final Identifier CLASSIC_MODEL = new Identifier("x360mocap", "geo/player_classic.geo.json");
    private static final Identifier SLIM_MODEL = new Identifier("x360mocap", "geo/player_slim.geo.json");
    private static final Identifier ANIMATION = new Identifier("x360mocap", "animations/player.animation.json");
    private static final Identifier FALLBACK_TEXTURE = new Identifier("minecraft", "textures/entity/steve.png");

    private final boolean slim;

    public KinectPlayerGeoModel(boolean slim) {
        this.slim = slim;
    }

    @Override
    public Identifier getModelResource(KinectPlayerAnimatable animatable) {
        return slim ? SLIM_MODEL : CLASSIC_MODEL;
    }

    @Override
    public Identifier getTextureResource(KinectPlayerAnimatable animatable) {
        AbstractClientPlayerEntity player = KinectPlayerAnimatable.currentPlayer();
        return player == null ? FALLBACK_TEXTURE : player.getSkinTexture();
    }

    @Override
    public Identifier getAnimationResource(KinectPlayerAnimatable animatable) {
        return ANIMATION;
    }

    @Override
    public void setCustomAnimations(KinectPlayerAnimatable animatable, long instanceId,
                                    AnimationState<KinectPlayerAnimatable> animationState) {
        super.setCustomAnimations(animatable, instanceId, animationState);
        if (animationState == null) return;

        Entity entity = animationState.getData(DataTickets.ENTITY);
        if (!(entity instanceof AbstractClientPlayerEntity player)) return;

        Pose pose = PoseStore.get(player.getUuid());
        if (pose == null) return;

        // The head joint is positional, not a true face-orientation sensor. It provides
        // head tilt (forward/back and side-to-side), not independent eye/head yaw.
        if (pose.has(2) && pose.has(3)) {
            float[] head = direction(pose, 2, 3);
            CoreGeoBone headBone = getAnimationProcessor().getBone("head");
            headBone.setRotX(clamp((float)Math.atan2(head[2], Math.max(0.001f, head[1])), -0.85f, 0.85f));
            headBone.setRotZ(clamp((float)Math.atan2(head[0], Math.max(0.001f, head[1])), -0.85f, 0.85f));
            // Kinect v1 supplies head position, not face direction. Preserve the
            // Minecraft look yaw for horizontal facing while Kinect supplies tilt.
            EntityModelData look = animationState.getData(DataTickets.ENTITY_MODEL_DATA);
            if (look != null) headBone.setRotY(look.netHeadYaw() * ((float)Math.PI / 180.0f));
        }

        // Shoulder-to-hand vectors animate the complete arm. The model keeps the
        // Minecraft skin UVs, including the outer hat/jacket/sleeve layers.
        if (pose.has(4) && pose.has(7)) {
            float[] arm = direction(pose, 4, 7);
            CoreGeoBone bone = getAnimationProcessor().getBone("left_arm");
            bone.setRotX(clamp((float)Math.atan2(-arm[2], Math.max(0.001f, -arm[1])), -2.75f, 2.75f));
            bone.setRotZ(clamp((float)Math.atan2(arm[0], Math.max(0.001f, -arm[1])), -2.3f, 2.3f));
        }
        if (pose.has(8) && pose.has(11)) {
            float[] arm = direction(pose, 8, 11);
            CoreGeoBone bone = getAnimationProcessor().getBone("right_arm");
            bone.setRotX(clamp((float)Math.atan2(-arm[2], Math.max(0.001f, -arm[1])), -2.75f, 2.75f));
            bone.setRotZ(clamp((float)-Math.atan2(arm[0], Math.max(0.001f, -arm[1])), -2.3f, 2.3f));
        }

        // Hip-to-foot vectors animate each complete leg.
        if (pose.has(12) && pose.has(15)) {
            float[] leg = direction(pose, 12, 15);
            CoreGeoBone bone = getAnimationProcessor().getBone("left_leg");
            bone.setRotX(clamp((float)Math.atan2(-leg[2], Math.max(0.001f, -leg[1])), -1.8f, 1.8f));
            bone.setRotZ(clamp((float)Math.atan2(leg[0], Math.max(0.001f, -leg[1])), -0.8f, 0.8f));
        }
        if (pose.has(16) && pose.has(19)) {
            float[] leg = direction(pose, 16, 19);
            CoreGeoBone bone = getAnimationProcessor().getBone("right_leg");
            bone.setRotX(clamp((float)Math.atan2(-leg[2], Math.max(0.001f, -leg[1])), -1.8f, 1.8f));
            bone.setRotZ(clamp((float)-Math.atan2(leg[0], Math.max(0.001f, -leg[1])), -0.8f, 0.8f));
        }
    }

    private static float[] direction(Pose pose, int from, int to) {
        float x = pose.x(to) - pose.x(from);
        float y = pose.y(to) - pose.y(from);
        float z = pose.z(to) - pose.z(from);
        float length = (float)Math.sqrt(x * x + y * y + z * z);
        if (length < 0.0001f) return new float[]{0.0f, 1.0f, 0.0f};
        return new float[]{x / length, y / length, z / length};
    }

    private static float clamp(float value, float min, float max) {
        return Math.max(min, Math.min(max, value));
    }
}
