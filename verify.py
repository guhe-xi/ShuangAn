import subprocess,urllib.request as u,urllib.parse as url,urllib.error as e,json,os,pathlib,tempfile,concurrent.futures
p=pathlib.Path('out/fixture')
p.mkdir(parents=True,exist_ok=True)
def test(ro):
    with tempfile.TemporaryDirectory(dir=p) as tmp:
        sub=pathlib.Path(tmp).name
        proc=subprocess.Popen(['out/qa.exe']+(['readonly'] if ro else []),stdin=subprocess.PIPE,stdout=subprocess.PIPE)
        try:
            base,key=proc.stdout.readline().decode().strip().split('#')
            def req(path,status=200,body=None,auth=True):
                r=u.Request(base+path,data=body,headers={'X-Key':key} if auth else {})
                try:
                    with u.urlopen(r,timeout=10) as res:
                        assert status==res.status,(path,status,res.status)
                        return res.read()
                except e.HTTPError as err:assert err.code==status,(path,status,err.code)
            assert '双岸' in req('',auth=False).decode()
            req('list',403,auth=False)
            req('list?p=..',400)
            req('list?p=%00',400)
            assert json.loads(req('list'))['write']==(not ro)
            root='put?p='+sub+'&name='
            req(root+'bad',403,b'bad',False)
            if ro:
                req(root+'test.txt',403,b'x')
                return
            for bad in ['CON','..','a%2fb','x%5cy','NUL.txt','abc%3Axx','x%00.txt']:req(root+bad,400,b'bad')
            def upload(i):
                src=os.urandom(i)
                name=url.quote('资料 空格#&'+str(i)+'.bin')
                req(root+name,200,src)
                req(root+name,409,b'other')
                assert req('get?p='+sub+'%2F'+name+'&k='+key,auth=False)==src
            with concurrent.futures.ThreadPoolExecutor(4) as pool:list(pool.map(upload,[0,1024,131077,8*1024*1024]))
            data=json.loads(req('list?p='+sub))
            assert sorted(i['size'] for i in data['items'])==[0,1024,131077,8*1024*1024]
        finally:
            proc.communicate(b'\n',timeout=5)
            assert proc.returncode==0,proc.returncode
test(False)
test(True)
print('TRANSFER PASS')
