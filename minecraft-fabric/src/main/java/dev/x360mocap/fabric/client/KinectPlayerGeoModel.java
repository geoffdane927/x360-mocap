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

public final class KinectPlayerGeoModel extends GeoModel<KinectPlayerAnimatable> {
    private static final Identifier CLASSIC_MODEL = new Identifier("x360mocap", "geo/player_classic.geo.json");
    private static final Identifier SLIM_MODEL = new Identifier("x360mocap", "geo/player_slim.geo.json");
    private static final Identifier ANIMATION = new Identifier("x360mocap", "animations/player.animation.json");
    private static final Identifier FALLBACK_TEXTURE = new Identifier("minecraft", "textures/entity/steve.png");
    private final boolean slim;

    public KinectPlayerGeoModel(boolean slim) { this.slim = slim; }
    @Override public Identifier getModelResource(KinectPlayerAnimatable animatable) { return slim ? SLIM_MODEL : CLASSIC_MODEL; }
    @Override public Identifier getTextureResource(KinectPlayerAnimatable animatable) {
        AbstractClientPlayerEntity player = KinectPlayerAnimatable.currentPlayer();
        return player == null ? FALLBACK_TEXTURE : player.getSkinTexture();
    }
    @Override public Identifier getAnimationResource(KinectPlayerAnimatable animatable) { return ANIMATION; }

    @Override
    public void setCustomAnimations(KinectPlayerAnimatable animatable, long instanceId,
                                    AnimationState<KinectPlayerAnimatable> state) {
        super.setCustomAnimations(animatable, instanceId, state);
        if (state == null) return;
        Entity entity = state.getData(DataTickets.ENTITY);
        if (!(entity instanceof AbstractClientPlayerEntity player)) return;
        Pose pose = PoseStore.get(player.getUuid());
        if (pose == null) return;

        if (pose.has(2) && pose.has(3)) {
            float[] neck = direction(pose, 2, 3);
            CoreGeoBone head = getAnimationProcessor().getBone("head");
            if (head != null) {
                head.setRotX(clamp((float)Math.atan2(-neck[2], neck[1]), -0.45f, 0.45f));
                head.setRotZ(clamp((float)Math.atan2(-neck[0], neck[1]), -0.45f, 0.45f));
                EntityModelData look = state.getData(DataTickets.ENTITY_MODEL_DATA);
                if (look != null) head.setRotY(look.netHeadYaw() * ((float)Math.PI / 180.0f));
            }
        }

        // Kinect anatomical sides appear reversed in the Minecraft model's local X frame.
        // Use upper-arm and upper-leg segments so rotation is rooted at the shoulder/hip.
        applyUpperSegment(pose, 4, 5, "right_arm", false);
        applyUpperSegment(pose, 8, 9, "left_arm", false);
        applyUpperSegment(pose, 12, 13, "right_leg", true);
        applyUpperSegment(pose, 16, 17, "left_leg", true);
    }

    private void applyUpperSegment(Pose pose, int start, int end, String boneName, boolean leg) {
        if (!pose.has(start) || !pose.has(end)) return;
        float[] d = direction(pose, start, end);
        CoreGeoBone bone = getAnimationProcessor().getBone(boneName);
        if (bone == null) return;
        float rotX = (float)Math.atan2(-d[2], -d[1]);
        float rotZ = (float)Math.atan2(d[0], -d[1]);
        float maxX = leg ? 0.85f : 1.35f;
        float maxZ = leg ? 0.55f : 1.0f;
        bone.setRotX(clamp(rotX, -maxX, maxX));
        bone.setRotZ(clamp(rotZ, -maxZ, maxZ));
    }

    private static float[] direction(Pose pose, int from, int to) {
        float x = pose.x(to) - pose.x(from);
        float y = pose.y(to) - pose.y(from);
        float z = -(pose.z(to) - pose.z(from));
        float length = (float)Math.sqrt(x*x + y*y + z*z);
        if (!Float.isFinite(length) || length < 0.0001f) return new float[]{0.0f, -1.0f, 0.0f};
        return new float[]{x/length, y/length, z/length};
    }

    private static float clamp(float value, float min, float max) {
        return Math.max(min, Math.min(max, value));
    }
}
