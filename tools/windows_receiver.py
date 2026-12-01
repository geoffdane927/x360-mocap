import socket
import struct
import threading
import time
import tkinter as tk
from tkinter import messagebox

PORT = 27960
HEADER = struct.Struct("!4sIIII")
JOINT = struct.Struct("!fffB")
JOINT_COUNT = 20

BONES = [
    (0, 1), (1, 2), (2, 3),
    (2, 4), (4, 5), (5, 6), (6, 7),
    (2, 8), (8, 9), (9, 10), (10, 11),
    (0, 12), (12, 13), (13, 14), (14, 15),
    (0, 16), (16, 17), (17, 18), (18, 19),
]


def decode_packet(data):
    if len(data) != HEADER.size + JOINT_COUNT * JOINT.size:
        return None
    magic, version, elapsed_ms, tracking_id, joint_count = HEADER.unpack_from(data)
    if magic != b"X3LS" or version != 1 or joint_count != JOINT_COUNT:
        return None
    joints = []
    offset = HEADER.size
    for _ in range(JOINT_COUNT):
        x, y, z, tracked = JOINT.unpack_from(data, offset)
        offset += JOINT.size
        joints.append((x, y, z, bool(tracked)))
    return elapsed_ms, tracking_id, joints


class MocapReceiver:
    def __init__(self, root):
        self.root = root
        self.root.title("Xbox 360 Kinect - Live Mocap Receiver")
        self.root.geometry("900x700")
        self.root.minsize(720, 560)
        self.latest = None
        self.latest_lock = threading.Lock()
        self.running = True
        self.frames = 0
        self.forwarded_frames = 0
        self.last_packet_time = 0.0
        self.source = ""
        self.error = ""
        self.sock = socket.socket(socket.AF_INET, socket.SOCK_DGRAM)
        self.sock.setsockopt(socket.SOL_SOCKET, socket.SO_REUSEADDR, 1)
        try:
            self.sock.bind(("0.0.0.0", PORT))
            self.sock.settimeout(0.5)
        except OSError as exc:
            messagebox.showerror("UDP receiver error", f"Could not listen on UDP {PORT}:\n{exc}")
            self.running = False
            return

        top = tk.Frame(root, padx=12, pady=8)
        top.pack(fill="x")
        self.status = tk.Label(top, text=f"Listening on UDP {PORT}; forwarding skeleton frames to Minecraft at 127.0.0.1:27961", anchor="w")
        self.status.pack(fill="x")
        self.info = tk.Label(top, text="Waiting for Xbox 360 frames...", anchor="w")
        self.info.pack(fill="x")

        self.canvas = tk.Canvas(root, bg="#101820", highlightthickness=0)
        self.canvas.pack(fill="both", expand=True, padx=12, pady=8)
        self.canvas.bind("<Configure>", lambda _event: self.draw_latest())
        self.root.protocol("WM_DELETE_WINDOW", self.close)

        self.thread = threading.Thread(target=self.receive_loop, daemon=True)
        self.thread.start()
        self.root.after(33, self.update_ui)

    def receive_loop(self):
        while self.running:
            try:
                data, address = self.sock.recvfrom(2048)
            except socket.timeout:
                continue
            except OSError:
                break
            frame = decode_packet(data)
            if frame is None:
                continue
            # Forward the validated original datagram to the local Fabric mod.
            try:
                self.sock.sendto(data, ("127.0.0.1", 27961))
                self.forwarded_frames += 1
            except OSError:
                pass
            with self.latest_lock:
                self.latest = frame
                self.source = f"{address[0]}:{address[1]}"
                self.frames += 1
                self.last_packet_time = time.time()

    def update_ui(self):
        if not self.running:
            return
        with self.latest_lock:
            latest = self.latest
            frames = self.frames
            forwarded = self.forwarded_frames
            source = self.source
            last_time = self.last_packet_time
        if latest is not None:
            age = time.time() - last_time
            self.status.config(text=f"Receiving from {source}  |  UDP {PORT}  |  {frames} packets  |  {forwarded} forwarded to Minecraft")
            elapsed, tracking_id, _joints = latest
            self.info.config(text=f"Take time: {elapsed / 1000.0:.2f} s    Tracking ID: {tracking_id}    "
                                  f"{'LIVE' if age < 1.0 else 'STALE'}")
            self.draw_frame(latest)
        else:
            self.status.config(text=f"Listening on UDP {PORT}; forwarding to Minecraft 127.0.0.1:27961 - waiting for Xbox 360...")
        self.root.after(33, self.update_ui)

    def draw_latest(self):
        with self.latest_lock:
            latest = self.latest
        if latest is not None:
            self.draw_frame(latest)

    def draw_frame(self, frame):
        canvas = self.canvas
        canvas.delete("all")
        width = max(canvas.winfo_width(), 1)
        height = max(canvas.winfo_height(), 1)
        cx = width / 2.0
        floor_y = height * 0.82
        canvas.create_line(cx, 20, cx, height - 20, fill="#263746", dash=(3, 5))
        canvas.create_line(20, floor_y, width - 20, floor_y, fill="#263746")
        _elapsed, _tracking_id, joints = frame

        projected = []
        for x, y, z, tracked in joints:
            depth = max(0.35, z)
            scale = min(width, height) * 0.42 / depth
            px = cx + x * scale
            py = floor_y - y * scale
            projected.append((px, py, tracked))

        for a, b in BONES:
            ax, ay, at = projected[a]
            bx, by, bt = projected[b]
            if at and bt:
                canvas.create_line(ax, ay, bx, by, fill="#38d6c5", width=5, capstyle=tk.ROUND)
        for px, py, tracked in projected:
            if tracked:
                r = 6
                canvas.create_oval(px-r, py-r, px+r, py+r, fill="#ffd166", outline="")
        canvas.create_text(18, 16, anchor="nw", fill="#b9d5e8",
                           text="KINECT CAMERA-SPACE SKELETON  |  XYZ IN METRES")

    def close(self):
        self.running = False
        try:
            self.sock.close()
        except OSError:
            pass
        self.root.destroy()


if __name__ == "__main__":
    window = tk.Tk()
    app = MocapReceiver(window)
    if app.running:
        window.mainloop()
