#include "kinect_nui.h"
#include "mocap.h"
#include "ui.h"
#include "streaming.h"
#include <xtl.h>
#include <stdio.h>
#include <string.h>
#include <errno.h>

static Recorder g_recorder;
static Playback g_playback;
static MocapTake g_playbackTake;
static KinectNui g_kinect;
static MocapUI g_ui;
static LiveStreamer g_streamer;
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
    char path[96];
    sprintf(path, "game:\\Mocap\\TAKE%03u.MOC", index);
    if (g_playbackTake.Load(path)) return true;
    sprintf(path, "Hdd1:\\Mocap\\TAKE%03u.MOC", index);
    if (g_playbackTake.Load(path)) return true;
    sprintf(path, "Usb0:\\Mocap\\TAKE%03u.MOC", index);
    if (g_playbackTake.Load(path)) return true;
    sprintf(path, "Usb1:\\Mocap\\TAKE%03u.MOC", index);
    return g_playbackTake.Load(path);
}

static void ScanTakes() {
    char path[96];
    g_takeCount = 0;
    for (unsigned int i = 0; i < 1000; ++i) {
        sprintf(path, "game:\\Mocap\\TAKE%03u.MOC", i);
        bool found = FileExists(path);
        if (!found) {
            sprintf(path, "Hdd1:\\Mocap\\TAKE%03u.MOC", i);
            found = FileExists(path);
        }
        if (!found) {
            sprintf(path, "Usb0:\\Mocap\\TAKE%03u.MOC", i);
            found = FileExists(path);
        }
        if (!found) {
            sprintf(path, "Usb1:\\Mocap\\TAKE%03u.MOC", i);
            found = FileExists(path);
        }
        if (!found) break;
        ++g_takeCount;
    }
    g_takeNumber = g_takeCount;
    if (g_takeCount) {
        g_selectedTake = g_takeCount - 1;
        LoadTake(g_selectedTake);
    }
}

static bool EnsureMocapDirectory(const char* path, DWORD* errorCode) {
    if (CreateDirectoryA(path, 0)) {
        if (errorCode) *errorCode = ERROR_SUCCESS;
        return true;
    }
    DWORD error = GetLastError();
    if (errorCode) *errorCode = error;
    return error == ERROR_ALREADY_EXISTS;
}

static bool SaveTake() {
    char path[112];
    DWORD gameError = ERROR_SUCCESS, hddError = ERROR_SUCCESS;
    DWORD usb0Error = ERROR_SUCCESS, usb1Error = ERROR_SUCCESS;
    int fileError = 0;
    if (!g_recorder.IsRecording()) {
        strcpy(g_status, "Not recording");
        return false;
    }
    if (!g_recorder.Take().Count()) {
        g_recorder.StopAndSave("game:\\Mocap\\EMPTY.MOC");
        strcpy(g_status, "SAVE FAILED - no tracked 3D frames captured");
        return false;
    }

    // game:\ is the Xbox 360 alias for the directory containing the
    // currently running XEX. Keep takes beside the app, independent of whether
    // an HDD or USB device is mounted.
    sprintf(path, "game:\\Mocap\\TAKE%03u.MOC", g_takeNumber);
    bool gameDirectory = EnsureMocapDirectory("game:\\Mocap", &gameError);
    bool stoppedAndSaved = g_recorder.StopAndSave(path);
    if (gameDirectory && stoppedAndSaved) {
        sprintf(g_status, "Saved beside XEX: Mocap/TAKE%03u.MOC", g_takeNumber);
        ScanTakes();
        return true;
    }
    fileError = errno;

    // StopAndSave always stops recording; its take remains in memory if the
    // write failed, so each subsequent device can be attempted safely.
    sprintf(path, "Hdd1:\\Mocap\\TAKE%03u.MOC", g_takeNumber);
    bool hddDirectory = EnsureMocapDirectory("Hdd1:\\Mocap", &hddError);
    if (hddDirectory && g_recorder.Take().Save(path)) {
        sprintf(g_status, "Saved to Hdd1: TAKE%03u.MOC", g_takeNumber);
        ScanTakes();
        return true;
    }
    if (hddDirectory) fileError = errno;

    sprintf(path, "Usb0:\\Mocap\\TAKE%03u.MOC", g_takeNumber);
    bool usb0Directory = EnsureMocapDirectory("Usb0:\\Mocap", &usb0Error);
    if (usb0Directory && g_recorder.Take().Save(path)) {
        sprintf(g_status, "Saved to Usb0: TAKE%03u.MOC", g_takeNumber);
        ScanTakes();
        return true;
    }
    if (usb0Directory) fileError = errno;

    sprintf(path, "Usb1:\\Mocap\\TAKE%03u.MOC", g_takeNumber);
    bool usb1Directory = EnsureMocapDirectory("Usb1:\\Mocap", &usb1Error);
    if (usb1Directory && g_recorder.Take().Save(path)) {
        sprintf(g_status, "Saved to Usb1: TAKE%03u.MOC", g_takeNumber);
        ScanTakes();
        return true;
    }
    if (usb1Directory) fileError = errno;

    sprintf(g_status, "SAVE FAIL G:%lu H:%lu U0:%lu U1:%lu F:%d",
        (unsigned long)gameError, (unsigned long)hddError,
        (unsigned long)usb0Error, (unsigned long)usb1Error, fileError);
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
        OutputDebugStringA("[x360-mocap] D3D9 UI initialization failed; staying resident for diagnostics.\\r\\n");
        // Do not silently drop back to the dashboard on an initialization
        // error. Keep the title alive so the debugger can capture the exact
        // initialization failure; Back+Start is the deliberate escape.
        for (;;) {
            XINPUT_STATE failedState;
            ZeroMemory(&failedState, sizeof(failedState));
            if (XInputGetState(0, &failedState) == ERROR_SUCCESS &&
                (failedState.Gamepad.wButtons & (XINPUT_GAMEPAD_BACK | XINPUT_GAMEPAD_START)) ==
                (XINPUT_GAMEPAD_BACK | XINPUT_GAMEPAD_START))
                break;
            Sleep(100);
        }
        g_ui.Shutdown();
        return;
    }
    // Draw a visible boot screen before touching the Kinect runtime. If
    // sensor initialization is slow or fails, the user still sees diagnostics.
    strcpy(g_status, "Initializing Kinect sensor...");
    g_ui.Render(g_status, "Starting UDP stream...", false, false,
                false, &g_liveFrame, 0, 0, 0, 0);
    g_streamer.Start();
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
                strcpy(g_status, "RECORDING 3D XYZ - press A to stop/save");
            } else {
                SaveTake();
            }
        }
        if (xDown && !g_previousX && !g_recorder.IsRecording()) {
            if (g_playback.IsPlaying()) g_playback.Stop();
            else if (g_playbackTake.Count()) {
                g_playback.Start(&g_playbackTake);
                strcpy(g_status, "Playing selected 3D take");
            } else strcpy(g_status, "No saved takes - record one with A");
        }
        if (bDown && !g_previousB) {
            g_playback.Stop();
            strcpy(g_status, "Live Kinect view");
        }
        if (leftDown && !g_previousLeft) SelectTake(-1);
        if (rightDown && !g_previousRight) SelectTake(1);

        g_previousA = aDown; g_previousX = xDown; g_previousB = bDown;
        g_previousLeft = leftDown; g_previousRight = rightDown;

        MocapFrame sample;
        if (g_kinect.Poll(sample)) {
            g_liveFrame = sample;
            g_hasLiveFrame = true;
            g_recorder.Push(sample);
            if (g_streamer.IsActive()) g_streamer.Send(sample);
        }
        if (g_kinect.PollColor(g_cameraPixels, 640 * 4)) {
            if (g_ui.UpdateCamera(g_cameraPixels, 640 * 4) &&
                !g_recorder.IsRecording() && !g_playback.IsPlaying()) {
                strcpy(g_status, "RGB camera active - A records, X plays");
            }
        } else if (!g_recorder.IsRecording() && !g_playback.IsPlaying()) {
            // Keep the stream's HRESULT / event diagnostic visible on screen
            // until a camera frame is successfully uploaded.
            sprintf(g_status, "%s", g_kinect.Status());
        }

        const unsigned int now = GetTickCount();
        g_playback.Update(now - lastTick);
        lastTick = now;
        const MocapFrame* playbackFrame = g_playback.Current();
        g_ui.Render(g_status, g_streamer.Status(), g_recorder.IsRecording(), g_playback.IsPlaying(),
                    g_hasLiveFrame, &g_liveFrame, playbackFrame, g_selectedTake,
                    g_takeCount, g_playbackTake.Count());
        Sleep(1);
    }
    g_playback.Stop();
    g_streamer.Stop();
    g_kinect.Shutdown();
    g_ui.Shutdown();
}
