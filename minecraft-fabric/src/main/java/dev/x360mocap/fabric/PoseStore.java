package dev.x360mocap.fabric;

import java.util.Map;
import java.util.UUID;
import java.util.concurrent.ConcurrentHashMap;

public final class PoseStore {
    private static final Map<UUID, Pose> POSES = new ConcurrentHashMap<>();
    private PoseStore() {}
    public static void put(Pose pose) { POSES.put(pose.playerId, pose); }
    public static Pose get(UUID id) {
        Pose pose = POSES.get(id);
        if (pose != null && System.currentTimeMillis() - pose.receivedAt > 1500) {
            POSES.remove(id);
            return null;
        }
        return pose;
    }
    public static void clear() { POSES.clear(); }
}
