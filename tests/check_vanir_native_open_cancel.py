"""One hosted Windows check of the real Vanir Ctrl+O / Cancel path."""
import ctypes as c
import ctypes.wintypes as w
import hashlib
from pathlib import Path
import sys
import time

user = c.WinDLL("user32", use_last_error=True)
enum_cb = c.WINFUNCTYPE(w.BOOL, w.HWND, w.LPARAM)
user.EnumWindows.argtypes = [enum_cb, w.LPARAM]
user.GetWindowThreadProcessId.argtypes = [w.HWND, c.POINTER(w.DWORD)]
user.GetClassNameW.argtypes = [w.HWND, w.LPWSTR, c.c_int]
user.GetWindowTextW.argtypes = [w.HWND, w.LPWSTR, c.c_int]
user.IsWindowVisible.argtypes = [w.HWND]
user.IsWindowEnabled.argtypes = [w.HWND]
user.GetForegroundWindow.restype = w.HWND
user.SetForegroundWindow.argtypes = [w.HWND]
user.keybd_event.argtypes = [w.BYTE, w.BYTE, w.DWORD, c.c_size_t]


def until(fn, label, timeout=20):
    end = time.monotonic() + timeout
    while time.monotonic() < end:
        result = fn()
        if result:
            return result
        time.sleep(0.10)
    raise RuntimeError(label + " not observed; interaction unverified")


def windows(pid):
    result = []

    @enum_cb
    def collect(hwnd, _):
        owner = w.DWORD()
        user.GetWindowThreadProcessId(hwnd, c.byref(owner))
        if owner.value == pid and user.IsWindowVisible(hwnd):
            title, cls = c.create_unicode_buffer(256), c.create_unicode_buffer(256)
            user.GetWindowTextW(hwnd, title, len(title))
            user.GetClassNameW(hwnd, cls, len(cls))
            result.append((hwnd, cls.value, title.value))
        return True

    user.EnumWindows(collect, 0)
    return result


def keys(hwnd, *vks):
    if user.GetForegroundWindow() != hwnd:
        user.SetForegroundWindow(hwnd)
    until(lambda: user.GetForegroundWindow() == hwnd, "Exact window in foreground", 3)
    pressed = []
    try:
        for key in vks:
            if user.GetForegroundWindow() != hwnd:
                raise RuntimeError("Target lost focus")
            user.keybd_event(key, 0, 0, 0)
            pressed.append(key)
            time.sleep(0.16)
    finally:
        for key in reversed(pressed):
            user.keybd_event(key, 0, 2, 0)


def scenes(root):
    return {f.relative_to(root).as_posix(): hashlib.sha256(f.read_bytes()).hexdigest()
            for f in root.rglob("*")
            if f.is_file() and f.suffix.lower() == ".vanaheim"
            and "Recovery" not in f.relative_to(root).parts}


def main():
    pid, root = int(sys.argv[1]), Path(sys.argv[2])
    before = scenes(root)
    if not before:
        raise RuntimeError("No existing packaged scenes to verify")
    editor = until(lambda: next((h for h, cls, title in windows(pid)
                                 if cls != "#32770" and title and user.IsWindowEnabled(h)), 0),
                   "Normal editor window", 35)
    time.sleep(2)
    for count in (1, 2):
        unexpected = [title for _, cls, title in windows(pid) if cls == "#32770"]
        if unexpected:
            raise RuntimeError("Unexpected editor startup dialog; test not applicable")
        keys(editor, 0x11, ord("O"))
        dialog = until(lambda: next((h for h, cls, title in windows(pid)
                                     if cls == "#32770" and title == "Open"), 0),
                       "Real Win32 Open dialog")
        keys(dialog, 0x1B)
        until(lambda: all(h != dialog for h, _, _ in windows(pid))
              and user.IsWindowEnabled(editor), "Cancel and responsive editor")
        if scenes(root) != before:
            raise RuntimeError("Packaged scene inventory changed after cancellation")
        print(f"Native scene Open dialog cancellation {count}/2 passed", flush=True)
    print("Both dialogs closed, editor remained available, packaged scene files unchanged.")


if __name__ == "__main__":
    main()
