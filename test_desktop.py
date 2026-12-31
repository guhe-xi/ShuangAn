"""Smoke-test the release EXE. Keep the test folder, config and server local."""
import ctypes as C, time, json, os, subprocess, tempfile, pathlib, urllib.request, socket
from ctypes import wintypes as W
u=C.WinDLL('user32')
u.FindWindowW.restype=W.HWND
u.GetDlgItem.argtypes=[W.HWND,C.c_int];u.GetDlgItem.restype=W.HWND
send=u.SendMessageW
send.argtypes=[W.HWND,W.UINT,W.WPARAM,W.LPARAM];send.restype=W.LPARAM
def stringptr(x):return C.cast(x,C.c_void_p).value
def value(h):
    data=C.create_unicode_buffer(512)
    send(h,13,512,stringptr(data))
    return data.value
exe=next(pathlib.Path('out').glob('ShuangAn-*.exe')).resolve()
def test(directory,second):
    path=str(directory/'中文 资料')
    proc=subprocess.Popen([exe],env={**os.environ,'LOCALAPPDATA':str(directory)},startupinfo=si)
    try:
        for _ in range(100):
            h=u.FindWindowW('ShuangAnNative',None)
            owner=W.DWORD()
            if h:
                u.GetWindowThreadProcessId(h,C.byref(owner))
                if owner.value==proc.pid:break
            time.sleep(.05)
        else:raise RuntimeError('Test window not found')
        def item(i):return u.GetDlgItem(h,i)
        assert item(110)
        if second:assert value(item(101))==path,(value(item(101)),path)
        else:
            pathbuf=C.c_wchar_p(path)
            assert send(item(101),12,0,stringptr(pathbuf))
            assert value(item(101))==path,(value(item(101)),path)
            box=item(104)
            ip=C.c_wchar_p('127.0.0.1')
            idx=send(box,0x143,0,stringptr(ip))
            assert idx>=0 and send(box,0x14e,idx,0)==idx and value(box)=='127.0.0.1'
            send(item(110),0xf5,0,0)
            assert value(item(110))=='停止共享'
            net=subprocess.check_output(['netstat','-ano','-p','tcp']).decode('mbcs','replace')
            port=next(int(line.split()[1].split(':')[1]) for line in net.splitlines() if line.strip().endswith(' '+str(proc.pid)) and '127.0.0.1:' in line and 'LISTENING' in line)
            with urllib.request.urlopen(f'http://127.0.0.1:{port}/',timeout=3) as r:assert '双岸' in r.read().decode()
            send(item(110),0xf5,0,0)
            assert value(item(110))=='开始共享'
            time.sleep(.12)
            with socket.socket() as s:
                s.settimeout(2)
                assert s.connect_ex(('127.0.0.1',port))!=0
        send(h,16,0,0)
        assert proc.wait(timeout=4)==0
        assert json.loads((directory/'双岸/settings.json').read_text(encoding='utf8'))=={'folder':path}
    finally:
        if proc.poll() is None:proc.kill();proc.wait()
si=subprocess.STARTUPINFO();si.dwFlags=1;si.wShowWindow=0
with tempfile.TemporaryDirectory() as tmp:
    directory=pathlib.Path(tmp)
    (directory/'中文 资料').mkdir()
    test(directory,False);test(directory,True)
print('DESKTOP PASS')

