#include "kinect_nui.h"
#include "mocap.h"
#include <xtl.h>
#include <xinput.h>
#include <stdio.h>

static Recorder g_recorder;
static Playback g_playback;
static KinectNui g_kinect;
static bool g_previousA = false;
static unsigned int g_takeNumber = 0;
static char g_status[128] = "Starting Kinect...";

static bool SaveTake() {
    char path[64];
    CreateDirectoryA("Hdd1:\\Mocap", 0);
    CreateDirectoryA("Usb0:\\Mocap", 0);
    for (unsigned int n = g_takeNumber; n < 1000; ++n) {
        sprintf(path, "Hdd1:\\Mocap\\TAKE%03u.MOC", n);
        if (g_recorder.StopAndSave(path)) {
            g_takeNumber = n + 1;
            sprintf(g_status, "Saved %s", path);
            return true;
        }
        // If the HDD path is unavailable, try removable storage.
        sprintf(path, "Usb0:\\Mocap\\TAKE%03u.MOC", n);
        if (g_recorder.Take().Count() && g_recorder.Take().Save(path)) {
            g_takeNumber = n + 1;
            sprintf(g_status, "Saved %s", path);
            return true;
        }
    }
    strcpy(g_status, "SAVE FAILED - check storage");
    return false;
}

// This entry point is intentionally a small capture-loop host. The final
// XDK UI renderer is kept separate so the recording path remains testable.
void __cdecl main() {
    if (!g_kinect.Initialize()) {
        sprintf(g_status, "%s", g_kinect.Status());
    } else {
        strcpy(g_status, "Ready - press A to record");
    }

    DWORD lastTick = GetTickCount();
    for (;;) {
        XINPUT_STATE state;
        ZeroMemory(&state, sizeof(state));
        const bool connected = XInputGetState(0, &state) == ERROR_SUCCESS;
        const bool aDown = connected && (state.Gamepad.wButtons & XINPUT_GAMEPAD_A);
        if (aDown && !g_previousA) {
            if (!g_recorder.IsRecording()) {
                g_playback.Stop();
                g_recorder.Start();
                strcpy(g_status, "RECORDING - press A to stop");
            } else {
                SaveTake();
            }
        }
        g_previousA = aDown;

        MocapFrame sample;
        if (g_kinect.Poll(sample)) {
            g_recorder.Push(sample);
        }

        const unsigned int now = GetTickCount();
        g_playback.Update(now - lastTick);
        lastTick = now;
        Sleep(1);
    }
}
