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

    public KinectPlayerGeoModel(boolean slim) { this.slim = slim; }

    @Override public Identifier getModelResource(KinectPlayerAnimatable animatable) {
        return slim ? SLIM_MODEL : CLASSIC_MODEL;
    }

    @Override public Identifier getTextureResource(KinectPlayerAnimatable animatable) {
        AbstractClientPlayerEntity player = KinectPlayerAnimatable.currentPlayer();
        return player == null ? FALLBACK_TEXTURE : player.getSkinTexture();
    }

    @Override public Identifier getAnimationResource(KinectPlayerAnimatable animatable) {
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

        /*
         * Kinect camera space has +Z pointing away from the camera. Minecraft's
         * player model faces -Z, so depth must be mirrored before making angles.
         * The measured X component already supplies the side/sign for each limb;
         * applying an extra sign flip to right-side bones mirrored them twice.
         */
        if (pose.has(2) && pose.has(3)) {
            float[] neck = modelDirection(pose, 2, 3);
            CoreGeoBone head = getAnimationProcessor().getBone("head");
            if (head != null) {
                head.setRotX(clamp((float)Math.atan2(-neck[2], neck[1]), -0.55f, 0.55f));
                head.setRotZ(clamp((float)Math.atan2(-neck[0], neck[1]), -0.55f, 0.55f));
                // Kinect v1 has no face-orientation joint; retain Minecraft look yaw.
                EntityModelData look = animationState.getData(DataTickets.ENTITY_MODEL_DATA);
                if (look != null) head.setRotY(look.netHeadYaw() * ((float)Math.PI / 180.0f));
            }
        }

        applyLimb(pose, 4, 7, "left_arm", false);
        applyLimb(pose, 8, 11, "right_arm", false);
        applyLimb(pose, 12, 15, "left_leg", true);
        applyLimb(pose, 16, 19, "right_leg", true);
    }

    private void applyLimb(Pose pose, int from, int to, String boneName, boolean leg) {
        if (!pose.has(from) || !pose.has(to)) return;
        float[] d = modelDirection(pose, from, to);
        CoreGeoBone bone = getAnimationProcessor().getBone(boneName);
        if (bone == null) return;

        // All four model limbs rest vertically down from their pivots.
        float pitch = (float)Math.atan2(-d[2], Math.max(0.05f, -d[1]));
        float roll = (float)Math.atan2(d[0], Math.max(0.05f, -d[1]));
        bone.setRotX(clamp(pitch, leg ? -1.15f : -1.65f, leg ? 1.15f : 1.65f));
        bone.setRotZ(clamp(roll, leg ? -0.65f : -1.35f, leg ? 0.65f : 1.35f));
    }

    /** Normalized Kinect joint vector converted to Minecraft model space. */
    private static float[] modelDirection(Pose pose, int from, int to) {
        float x = pose.x(to) - pose.x(from);
        float y = pose.y(to) - pose.y(from);
        float z = -(pose.z(to) - pose.z(from));
        float length = (float)Math.sqrt(x * x + y * y + z * z);
        if (!Float.isFinite(length) || length < 0.0001f)
            return new float[]{0.0f, -1.0f, 0.0f};
        return new float[]{x / length, y / length, z / length};
    }

    private static float clamp(float value, float min, float max) {
        return Math.max(min, Math.min(max, value));
    }
}
