"""Qualification only. Start actual binaries on a fixed 1920x1080 24-bit BMP."""
from pathlib import Path
import ctypes as ct
import json, os, struct, subprocess as sp, tempfile, time

win = os.name == "nt"
if win:
    from ctypes import wintypes as w
    user = ct.WinDLL('user32')
    cb = ct.WINFUNCTYPE(w.BOOL,w.HWND,w.LPARAM)
    user.GetWindowThreadProcessId.argtypes = [w.HWND,ct.POINTER(w.DWORD)]
    user.GetWindowTextW.argtypes = [w.HWND,w.LPWSTR,ct.c_int]
    user.PostMessageW.argtypes = [w.HWND,w.UINT,w.WPARAM,w.LPARAM]
    user.EnumWindows.argtypes = [cb,w.LPARAM]

def launch(build,path):
    exe = Path(build,'Release/ClassicPhotoViewer.exe' if win else
               'ClassicPhotoViewer.app/Contents/MacOS/ClassicPhotoViewer').resolve()
    if not win:
        start=time.perf_counter()
        sp.run([exe,'--self-test',path],stdout=sp.DEVNULL,timeout=60,check=True)
        return 1000*(time.perf_counter()-start)
    found=[]
    buf=ct.create_unicode_buffer(1024)
    pid=w.DWORD()
    @cb
    def match(hwnd,_):
        user.GetWindowThreadProcessId(hwnd,ct.byref(pid))
        if pid.value==proc.pid and user.GetWindowTextW(hwnd,buf,len(buf)) and path.name in buf.value:
            found.append(hwnd)
            return False
        return True
    start=time.perf_counter()
    proc=sp.Popen([exe,path])
    try:
        while not found:
            user.EnumWindows(match,0)
            if proc.poll() is not None or time.perf_counter()-start>45:
                raise RuntimeError('viewer did not publish the file title')
            if not found:time.sleep(.002)
        elapsed=1000*(time.perf_counter()-start)
        user.PostMessageW(found[0],0x10,0,0)
        if proc.wait(timeout=30)!=0:raise RuntimeError('viewer exit')
        return elapsed
    finally:
        if proc.poll() is None:
            proc.terminate()
            proc.wait(timeout=10)

with tempfile.TemporaryDirectory() as tmp:
    path=Path(tmp,'session25.bmp')
    size=1920*1080*3
    path.write_bytes(struct.pack('<2sIHHIIiiHHIIiiII',b'BM',size+54,0,0,54,40,1920,1080,1,24,0,size,0,0,0,0)
                     +bytes(range(256))*(size//256))
    results={'base':[],'build':[]}
    for build in ['base','build']+['base','build','build','base']*5:
        results[build].append(launch(build,path))
    print(json.dumps(results))
