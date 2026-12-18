# Exercise the actual Win32 popup and list controls in the unmodified viewer.
import ctypes as c
import hashlib, time, subprocess, sys, zlib
from pathlib import Path
from ctypes import wintypes as w

user = c.WinDLL('user32', use_last_error=True)
def func(name, result, *args):
    fn = getattr(user, name)
    fn.restype, fn.argtypes = result, args
    return fn

hwnd, uint, word = w.HWND, w.UINT, c.c_size_t
callback = c.WINFUNCTYPE(w.BOOL, hwnd, word)
enum = func('EnumWindows', w.BOOL, callback, word)
get_pid = func('GetWindowThreadProcessId', uint, hwnd, c.POINTER(w.DWORD))
get_class = func('GetClassNameW', c.c_int, hwnd, w.LPWSTR, c.c_int)
title = func('GetWindowTextW', c.c_int, hwnd, w.LPWSTR, c.c_int)
visible = func('IsWindowVisible', w.BOOL, hwnd)
child = func('GetDlgItem', hwnd, hwnd, c.c_int)
enabled = func('IsWindowEnabled', w.BOOL, hwnd)
post = func('PostMessageW', w.BOOL, hwnd, uint, word, word)
send = func('SendMessageW', c.c_ssize_t, hwnd, uint, word, word)
rectangle = func('GetClientRect', w.BOOL, hwnd, c.POINTER(w.RECT))

def windows():
    result = {}
    @callback
    def observe(handle, param):
        pid, name, text = w.DWORD(), c.create_unicode_buffer(256), c.create_unicode_buffer(512)
        get_pid(handle, c.byref(pid))
        if pid.value == viewer.pid and visible(handle):
            get_class(handle, name, len(name))
            title(handle, text, len(text))
            result[name.value] = (handle, text.value)
        return True
    enum(observe, 0)
    return result

def wait(test, step):
    start = time.monotonic()
    while time.monotonic() - start < 40 and viewer.poll() is None:
        result = test(windows())
        if result:
            return result
        time.sleep(.05)
    raise RuntimeError((step, viewer.poll(), windows()))

def inspect(name):
    rect = w.RECT()
    assert rectangle(main, c.byref(rect))
    point = ((rect.bottom // 2) << 16) + rect.right // 2
    func("SetForegroundWindow", w.BOOL, hwnd)(main)
    time.sleep(.3)
    assert post(main, 0x204, 2, point) and post(main, 0x205, 0, point)
    popup, _ = wait(lambda wins: wins.get('#32768'), 'right-click menu')
    menu = send(popup, 0x1e1, 0, 0) # MN_GETHMENU
    size = func('GetMenuItemCount', c.c_int, w.HMENU)(menu)
    assert size == 2, (menu, size)
    commands = {}
    for i in range(size):
        buf = c.create_unicode_buffer(128)
        assert func('GetMenuStringW', c.c_int, w.HMENU, uint, w.LPWSTR, c.c_int, uint)(
            menu, i, buf, len(buf), 0x400)
        commands[buf.value] = func('GetMenuItemID', uint, w.HMENU, c.c_int)(menu, i)
    print('Right-click commands', commands, flush=True)
    assert list(commands) == ['Checksums', 'Properties']
    assert post(main, 0x1f, 0, 0) # WM_CANCELMODE closes a modal menu
    wait(lambda wins: '#32768' not in wins, 'close menu')
    assert post(main, 0x111, commands[name], 0)
    dialog, label = wait(lambda wins: wins.get('#32770'), name)
    assert label == name, label
    wait(lambda wins: enabled(child(dialog, 305)), 'published rows')
    table = child(dialog, 302)
    rows = []
    for i in range(send(table, 0x18b, 0, 0)):
        length = send(table, 0x18a, i, 0)
        assert 0 < length < 65536
        buf = c.create_unicode_buffer(length + 1)
        assert send(table, 0x189, i, c.addressof(buf)) == length
        rows.append(buf.value)
    assert post(dialog, 0x111, 2, 0)
    wait(lambda wins: '#32770' not in wins and enabled(main), 'close dialog')
    print(label, len(rows), 'rows', flush=True)
    return '\n'.join(rows)

source = Path(sys.argv[2]).resolve()
expected = '8d24674dc6845efd89fc0df8cc0f6a79a6fde891e26026dd52e35768ef6fa6b3'
raw = source.read_bytes()
assert hashlib.sha256(raw).hexdigest() == expected
exe = Path(sys.argv[1]).resolve()
print('Viewer SHA256', hashlib.sha256(exe.read_bytes()).hexdigest(), flush=True)
viewer = subprocess.Popen([exe, source])
try:
    main, caption = wait(lambda wins: wins.get('CPVNativeWindow') if source.name.lower() in
                         wins.get('CPVNativeWindow', (0,''))[1].lower() else None, 'open 5DS')
    print(caption, flush=True)
    assert 'preview' not in caption.lower()
    props = inspect('Properties')
    for value in ('Canon EOS 5DS', 'CR2', '8688', '5792', 'Bayer CFA'):
        assert value in props, value
    checks = inspect('Checksums').lower()
    for alg in ('md5', 'sha1', 'sha256', 'sha512'):
        assert hashlib.new(alg,raw).hexdigest() in checks, alg
    assert f'{zlib.crc32(raw):08x}' in checks
    assert post(main, 0x10, 0, 0)
    assert viewer.wait(10) == 0 and source.read_bytes() == raw
    print('PASS Canon 5DS full image, right-click Properties and five checksums, unchanged source')
finally:
    if viewer.poll() is None:
        viewer.kill()
