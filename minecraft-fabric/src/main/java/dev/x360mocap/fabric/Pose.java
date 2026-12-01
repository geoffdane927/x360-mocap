package dev.x360mocap.fabric;

import java.util.UUID;

public final class Pose {
    public static final int JOINT_COUNT = 20;
    public final UUID playerId;
    public final float[][] joints = new float[JOINT_COUNT][3];
    public final boolean[] tracked = new boolean[JOINT_COUNT];
    public long receivedAt;

    public Pose(UUID playerId) { this.playerId = playerId; }

    public boolean has(int joint) { return tracked[joint]; }
    public float x(int joint) { return joints[joint][0]; }
    public float y(int joint) { return joints[joint][1]; }
    public float z(int joint) { return joints[joint][2]; }
}
