#include "kinect_nui.h"
#include "mocap.h"
#include "ui.h"
#include <xtl.h>
#include <stdio.h>
#include <string.h>

static Recorder g_recorder;
static Playback g_playback;
static MocapTake g_playbackTake;
static KinectNui g_kinect;
static MocapUI g_ui;
static MocapFrame g_liveFrame;
static bool g_hasLiveFrame = false;
static bool g_previousA = false, g_previousX = false;
static bool g_previousLeft = false, g_previousRight = false, g_previousB = false;
static unsigned int g_takeNumber = 0, g_selectedTake = 0, g_takeCount = 0;
static char g_status[160] = "Starting Kinect...";
static BYTE g_cameraPixels[640 * 480 * 4];

static bool FileExists(const char* path) {
    FILE* f = fopen(path, "rb");
    if (!f) return false;
    fclose(f);
    return true;
}
static bool LoadTake(unsigned int index) {
    char path[80];
    sprintf(path, "Hdd1:\\Mocap\\TAKE%03u.MOC", index);
    if (g_playbackTake.Load(path)) return true;
    sprintf(path, "Usb0:\\Mocap\\TAKE%03u.MOC", index);
    if (g_playbackTake.Load(path)) return true;
    sprintf(path, "Usb1:\\Mocap\\TAKE%03u.MOC", index);
    return g_playbackTake.Load(path);
}
static void ScanTakes() {
    char path[80];
    g_takeCount = 0;
    for (unsigned int i=0; i<1000; ++i) {
        sprintf(path, "Hdd1:\\Mocap\\TAKE%03u.MOC", i);
        if (!FileExists(path)) {
            sprintf(path, "Usb0:\\Mocap\\TAKE%03u.MOC", i);
            if (!FileExists(path)) {
                sprintf(path, "Usb1:\\Mocap\\TAKE%03u.MOC", i);
                if (!FileExists(path)) break;
            }
        }
        ++g_takeCount;
    }
    g_takeNumber = g_takeCount;
    if (g_takeCount) {
        g_selectedTake = g_takeCount - 1;
        LoadTake(g_selectedTake);
    }
}
static bool EnsureMocapDirectory(const char* path) {
    if (CreateDirectoryA(path, 0)) return true;
    return GetLastError() == ERROR_ALREADY_EXISTS;
}
static bool SaveTake() {
    char path[96];
    if (!g_recorder.IsRecording()) {
        strcpy(g_status, "Not recording");
        return false;
    }
    if (!g_recorder.Take().Count()) {
        // StopAndSave also stops recording, so do not call it until a
        // captured skeleton sample is present.
        g_recorder.StopAndSave("Hdd1:\\Mocap\\EMPTY.MOC");
        strcpy(g_status, "SAVE FAILED - no tracked frames were captured");
        return false;
    }

    // Stop once, then retain the in-memory take while trying each mounted
    // writable storage device. A failed HDD open must not discard the take.
    sprintf(path, "Hdd1:\\Mocap\\TAKE%03u.MOC", g_takeNumber);
    bool hddDirectory = EnsureMocapDirectory("Hdd1:\\Mocap");
    bool hddSaved = g_recorder.StopAndSave(path); // Always stop, even if the directory could not be created.
    if (hddDirectory && hddSaved) {
        sprintf(g_status, "Saved to HDD: TAKE%03u.MOC", g_takeNumber);
        ScanTakes();
        return true;
    }

    // StopAndSave() turns recording off even when fopen fails. The Take
    // remains in memory, so Save() can safely retry on USB.
    sprintf(path, "Usb0:\\Mocap\\TAKE%03u.MOC", g_takeNumber);
    bool usbDirectory = EnsureMocapDirectory("Usb0:\\Mocap");
    if (usbDirectory && g_recorder.Take().Save(path)) {
        sprintf(g_status, "Saved to USB: TAKE%03u.MOC", g_takeNumber);
        ScanTakes();
        return true;
    }

    sprintf(path, "Usb1:\\Mocap\\TAKE%03u.MOC", g_takeNumber);
    bool usb1Directory = EnsureMocapDirectory("Usb1:\\Mocap");
    if (usb1Directory && g_recorder.Take().Save(path)) {
        sprintf(g_status, "Saved to USB1: TAKE%03u.MOC", g_takeNumber);
        ScanTakes();
        return true;
    }

    sprintf(g_status, "SAVE FAILED (HDD dir:%s USB0 dir:%s USB1 dir:%s)",
        hddDirectory ? "OK" : "NO", usbDirectory ? "OK" : "NO",
        usb1Directory ? "OK" : "NO");
    return false;
}
static void SelectTake(int direction) {
    if (!g_takeCount) return;
    if (direction < 0) g_selectedTake = g_selectedTake ? g_selectedTake - 1 : g_takeCount - 1;
    else g_selectedTake = (g_selectedTake + 1) % g_takeCount;
    g_playback.Stop();
    if (LoadTake(g_selectedTake)) {
        sprintf(g_status, "Loaded TAKE%03u.MOC", g_selectedTake);
    } else {
        strcpy(g_status, "Could not load selected take");
    }
}

void __cdecl main() {
    if (!g_ui.Initialize()) {
        OutputDebugStringA("[x360-mocap] D3D9 UI initialization failed\\r\\n");
        return;
    }
    if (!g_kinect.Initialize()) {
        sprintf(g_status, "%s", g_kinect.Status());
    } else {
        strcpy(g_status, "Ready - A records, X plays a selected take");
    }
    ScanTakes();

    DWORD lastTick = GetTickCount();
    bool running = true;
    while (running) {
        XINPUT_STATE state;
        ZeroMemory(&state, sizeof(state));
        const bool connected = XInputGetState(0, &state) == ERROR_SUCCESS;
        const WORD buttons = connected ? state.Gamepad.wButtons : 0;
        const bool aDown = (buttons & XINPUT_GAMEPAD_A) != 0;
        const bool xDown = (buttons & XINPUT_GAMEPAD_X) != 0;
        const bool bDown = (buttons & XINPUT_GAMEPAD_B) != 0;
        const bool leftDown = (buttons & XINPUT_GAMEPAD_DPAD_LEFT) != 0;
        const bool rightDown = (buttons & XINPUT_GAMEPAD_DPAD_RIGHT) != 0;
        if ((buttons & (XINPUT_GAMEPAD_BACK | XINPUT_GAMEPAD_START)) ==
            (XINPUT_GAMEPAD_BACK | XINPUT_GAMEPAD_START)) running = false;

        if (aDown && !g_previousA) {
            if (!g_recorder.IsRecording()) {
                g_playback.Stop();
                g_recorder.Start();
                strcpy(g_status, "RECORDING - press A again to stop and save");
            } else {
                SaveTake();
            }
        }
        if (xDown && !g_previousX && !g_recorder.IsRecording()) {
            if (g_playback.IsPlaying()) g_playback.Stop();
            else if (g_playbackTake.Count()) {
                g_playback.Start(&g_playbackTake);
                strcpy(g_status, "Playing selected take");
            } else strcpy(g_status, "No saved takes - record one with A");
        }
        if (bDown && !g_previousB) {
            g_playback.Stop();
            strcpy(g_status, "Live Kinect view");
        }
        if (leftDown && !g_previousLeft) SelectTake(-1);
        if (rightDown && !g_previousRight) SelectTake(1);

        g_previousA=aDown; g_previousX=xDown; g_previousB=bDown;
        g_previousLeft=leftDown; g_previousRight=rightDown;

        MocapFrame sample;
        if (g_kinect.Poll(sample)) {
            g_liveFrame = sample;
            g_hasLiveFrame = true;
            g_recorder.Push(sample);
        }
        if (g_kinect.PollColor(g_cameraPixels, 640*4))
            g_ui.UpdateCamera(g_cameraPixels, 640*4);

        const unsigned int now = GetTickCount();
        g_playback.Update(now-lastTick);
        lastTick=now;
        const MocapFrame* playbackFrame = g_playback.Current();
        g_ui.Render(g_status,g_recorder.IsRecording(),g_playback.IsPlaying(),
                    g_hasLiveFrame,&g_liveFrame,playbackFrame,g_selectedTake,
                    g_takeCount,g_playbackTake.Count());
        Sleep(1);
    }
    g_playback.Stop();
    g_kinect.Shutdown();
    g_ui.Shutdown();
}
