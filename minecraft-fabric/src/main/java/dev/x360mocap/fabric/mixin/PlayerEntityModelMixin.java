package dev.x360mocap.fabric.mixin;

import dev.x360mocap.fabric.Pose;
import dev.x360mocap.fabric.PoseStore;
import net.minecraft.client.model.ModelPart;
import net.minecraft.client.render.entity.model.PlayerEntityModel;
import net.minecraft.client.render.entity.model.BipedEntityModel;
import net.minecraft.entity.LivingEntity;
import net.minecraft.entity.player.PlayerEntity;
import org.spongepowered.asm.mixin.Mixin;
import org.spongepowered.asm.mixin.Final;
import org.spongepowered.asm.mixin.Shadow;
import org.spongepowered.asm.mixin.injection.At;
import org.spongepowered.asm.mixin.injection.Inject;
import org.spongepowered.asm.mixin.injection.callback.CallbackInfo;

@Mixin(PlayerEntityModel.class)
public abstract class PlayerEntityModelMixin {
    @Shadow @Final public ModelPart head;
    @Shadow public ModelPart body;
    @Shadow public ModelPart rightArm;
    @Shadow public ModelPart leftArm;
    @Shadow public ModelPart rightLeg;
    @Shadow public ModelPart leftLeg;

    @Inject(method = "setAngles(Lnet/minecraft/entity/LivingEntity;FFFFF)V", at = @At("TAIL"))
    private void x360mocap$applyPose(LivingEntity entity, float limbAngle, float limbDistance,
                                    float animationProgress, float headYaw, float headPitch,
                                    CallbackInfo ci) {
        if (!(entity instanceof PlayerEntity player)) return;
        Pose pose = PoseStore.get(player.getUuid());
        if (pose == null) return;

        // Kinect joint indices follow the Xbox NUI 20-joint skeleton layout.
        BipedEntityModel<?> model = (BipedEntityModel<?>)(Object)this;
        if (pose.has(2) && pose.has(3)) {
            float[] d = direction(pose, 2, 3);
            model.head.pitch = clamp((float)Math.atan2(-d[2], Math.max(0.001f, d[1])), -1.2f, 1.2f);
        }
        if (pose.has(2) && pose.has(1)) {
            float dz = pose.z(2) - pose.z(1);
            float dy = pose.y(2) - pose.y(1);
            model.body.pitch = clamp((float)Math.atan2(-dz, Math.max(0.001f, dy)), -0.8f, 0.8f);
        }
        if (pose.has(4) && pose.has(5)) applyArm(model.leftArm, pose, 4, 5);
        if (pose.has(8) && pose.has(9)) applyArm(model.rightArm, pose, 8, 9);
        if (pose.has(12) && pose.has(13)) applyLeg(model.leftLeg, pose, 12, 13);
        if (pose.has(16) && pose.has(17)) applyLeg(model.rightLeg, pose, 16, 17);
    }

    private static void applyArm(ModelPart arm, Pose p, int shoulder, int elbow) {
        float[] d = direction(p, shoulder, elbow);
        arm.pitch = clamp((float)Math.atan2(-d[2], Math.max(0.001f, -d[1])), -2.8f, 2.8f);
        arm.roll = clamp((float)Math.atan2(d[0], Math.max(0.001f, -d[1])), -2.2f, 2.2f);
    }

    private static void applyLeg(ModelPart leg, Pose p, int hip, int knee) {
        float[] d = direction(p, hip, knee);
        leg.pitch = clamp((float)Math.atan2(-d[2], Math.max(0.001f, -d[1])), -1.7f, 1.7f);
        leg.roll = clamp((float)Math.atan2(d[0], Math.max(0.001f, -d[1])), -0.8f, 0.8f);
    }

    private static float[] direction(Pose p, int from, int to) {
        float x = p.x(to) - p.x(from);
        float y = p.y(to) - p.y(from);
        float z = p.z(to) - p.z(from);
        float len = (float)Math.sqrt(x*x + y*y + z*z);
        if (len < 0.0001f) return new float[]{0, -1, 0};
        return new float[]{x/len, y/len, z/len};
    }

    private static float clamp(float value, float min, float max) {
        return Math.max(min, Math.min(max, value));
    }
}
