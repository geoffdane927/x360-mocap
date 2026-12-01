# Xbox 360 XDK integration

## NUI backend
The target is the console's XDK NUI implementation, not Kinect for Windows' PC runtime. The source currently uses the NUI entry points and data types exposed by `nuiapi.h`: `NuiInitialize`, `NuiSkeletonTrackingEnable`, `NuiSkeletonGetNextFrame`, `NuiSkeletonTrackingDisable`, and `NuiShutdown`.

For XDK builds, the NUI sample link set is `nuiapi.lib`, `nuihandles.lib`, and `st.lib` (use the matching configuration variants where your XDK requires them). Do not substitute Kinect10.dll or the Windows SDK import libraries.

## Camera stream
RGB camera acquisition is deliberately kept separate from skeleton capture. The Xbox 360 NUI image-frame handles and texture accessors vary across XDK header drops; wire the matching XDK's color image API into `KinectNui` and upload its frame texture to the D3D9 camera panel. The current code does not pretend to show a live camera image.

## Save location
The initial save helper uses the C runtime file API and accepts a path. The title should create `Hdd1:\\Mocap\\` and fall back to `Usb0:\\Mocap\\` when the HDD is absent. The UI should show the chosen path and report write errors rather than silently discarding a take.

## Joint mapping
The file format keeps the 20-joint Kinect v1 ordering used by `NUI_SKELETON_DATA::SkeletonPositions`. Each frame stores a millisecond timestamp, tracking ID, XYZ meters, and a tracked flag per joint.
