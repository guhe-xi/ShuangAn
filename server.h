// One session per access code. References keep stopped sessions alive until all workers exit.
typedef struct {
 volatile LONG refs,stop,workers;
 Sock listener;
 WCHAR root[MAX_PATH];
 char key[37],url[100];
 BOOL write;
} Session;
typedef struct {Session*s;Sock sock;} Client;
static void release(Session*s){
 if(!InterlockedDecrement(&s->refs)){wipe(s,sizeof *s);free(s);}
}
static int transmit(Client*c,const void*data,int n){
 const char*p=data;
 while(n>0&&!c->s->stop){
  int r=send(c->sock,p,n,0);
  if(r<=0)return 0;
  p+=r;n-=r;
 }
 return n==0;
}
static int textout(Client*c,const char*t){return transmit(c,t,(int)strlen(t));}
static int headers(Client*c,int code,const char*type,const char*extra){
 char h[512];
 _snprintf(h,sizeof h,"HTTP/1.1 %d %s\r\nConnection: close\r\nCache-Control: no-store\r\n"
 "Referrer-Policy: no-referrer\r\nX-Content-Type-Options: nosniff\r\nX-Frame-Options: DENY\r\n"
 "Content-Type: %s\r\n",code,code==200?"OK":"Error",type);
 return textout(c,h)&&textout(c,extra)&&textout(c,"\r\n");
}
static void reply(Client*c,int code){
 if(headers(c,code,"text/plain",""))textout(c,code==200?"OK":"Error");
}
// Decode once. Reject malformed escapes, embedded NUL and invalid UTF-8.
static int param(const char*query,const char*name,char*out,int cap){
 size_t n=strlen(name);
 out[0]=0;
 while(query&&*query){
  const char*end=strchr(query,'&');
  if(!end)end=query+strlen(query);
  if(end-query>(int)n&&!strncmp(query,name,n)&&query[n]=='='){
   int pos=0;
   for(const char*p=query+n+1;p<end;p++){
    int ch=(unsigned char)*p;
    if(ch=='%'){
     if(end-p<3||hexval(p[1])<0||hexval(p[2])<0)return -1;
     ch=hexval(p[1])*16+hexval(p[2]);p+=2;
    }else if(ch=='+')ch=' ';
    if(!ch||pos>=cap-1)return -1;
    out[pos++]=(char)ch;
   }
   out[pos]=0;return 1;
  }
  query=*end?end+1:NULL;
 }
 return 0;
}
static BOOL valid(const WCHAR*n){
 size_t len=wcslen(n);
 if(!len||len>255||n[len-1]==' '||n[len-1]=='.'||wcspbrk(n,L"<>:\"/\\|?*"))return FALSE;
 if(!_wcsnicmp(n,L".bridge-",8))return FALSE;
 for(size_t i=0;i<len;i++)if(n[i]<32)return FALSE;
 WCHAR stem[16]={0};
 size_t m=wcscspn(n,L".");
 while(m&&n[m-1]==' ')m--;
 if(m<COUNT(stem)){
  wcsncpy(stem,n,m);
  const WCHAR*reserved[]={L"CON",L"NUL",L"PRN",L"AUX",L"CONIN$",L"CONOUT$"};
  for(int j=0;j<COUNT(reserved);j++)if(!_wcsicmp(stem,reserved[j]))return FALSE;
  if(m==4&&(!_wcsnicmp(stem,L"COM",3)||!_wcsnicmp(stem,L"LPT",3))&&wcschr(L"0123456789¹²³",stem[3]))return FALSE;
 }
 return TRUE;
}
static BOOL join(WCHAR*p,const WCHAR*n){
 size_t len=wcslen(p);
 if(!len||len+wcslen(n)+2>MAX_PATH)return FALSE;
 if(p[len-1]!='\\')wcscat(p,L"\\");
 wcscat(p,n);return TRUE;
}
#define SKIP (FILE_ATTRIBUTE_REPARSE_POINT|FILE_ATTRIBUTE_SYSTEM|FILE_ATTRIBUTE_HIDDEN)
static BOOL resolve(Session*s,const char*q,WCHAR*p,BOOL wantdir){
 char raw[1024];WCHAR rel[MAX_PATH];
 if(param(q,"p",raw,sizeof raw)<0||!wide(raw,rel,COUNT(rel)))return FALSE;
 wcscpy(p,s->root);
 if(!*rel)return wantdir;
 WCHAR*part=rel;
 for(;;){
  WCHAR*slash=wcschr(part,'/');
  if(slash)*slash=0;
  if(!valid(part)||!join(p,part))return FALSE;
  DWORD attrs=GetFileAttributesW(p);
  if(attrs&SKIP)return FALSE;
  if(!slash)return !!(attrs&FILE_ATTRIBUTE_DIRECTORY)==wantdir;
  if(!(attrs&FILE_ATTRIBUTE_DIRECTORY))return FALSE;
  part=slash+1;
 }
}
static void listing(Client*c,WCHAR*p){
 WIN32_FIND_DATAW fd;
 if(!join(p,L"*")){reply(c,400);return;}
 HANDLE it=FindFirstFileW(p,&fd);
 if(it==INVALID_HANDLE_VALUE&&GetLastError()!=ERROR_FILE_NOT_FOUND){reply(c,403);return;}
 BOOL ok=headers(c,200,"application/json; charset=utf-8","")&&textout(c,c->s->write?"{\"write\":true,\"items\":[":"{\"write\":false,\"items\":[");
 BOOL first=TRUE;
 if(it!=INVALID_HANDLE_VALUE){
  do{
   if(!ok||c->s->stop)break;
   if(fd.dwFileAttributes&SKIP||!valid(fd.cFileName))continue;
   char n[1024],item[1300];
   if(!utf8(fd.cFileName,n,sizeof n))continue;
   unsigned long long size=((unsigned long long)fd.nFileSizeHigh<<32)|fd.nFileSizeLow;
   // valid() excludes JSON quotes, backslashes and control characters.
   _snprintf(item,sizeof item,"%s{\"name\":\"%s\",\"dir\":%s,\"size\":%I64u}",first?"":",",n,fd.dwFileAttributes&FILE_ATTRIBUTE_DIRECTORY?"true":"false",size);
   ok=textout(c,item);first=FALSE;
  }while(FindNextFileW(it,&fd));
  FindClose(it);
 }
 if(ok)textout(c,"]}");
}
static void download(Client*c,WCHAR*p){
 HANDLE f=CreateFileW(p,GENERIC_READ,FILE_SHARE_READ,NULL,OPEN_EXISTING,FILE_FLAG_OPEN_REPARSE_POINT,NULL);
 BY_HANDLE_FILE_INFORMATION info;

 if(f==INVALID_HANDLE_VALUE){reply(c,404);return;}
 if(!GetFileInformationByHandle(f,&info)||(info.dwFileAttributes&SKIP)){
  CloseHandle(f);reply(c,403);return;
 }
 WCHAR*name=wcsrchr(p,'\\');
 char raw[1024],extra[3400],buf[65536];
 if(!utf8(name?name+1:p,raw,sizeof raw)){CloseHandle(f);reply(c,400);return;}
 int n=_snprintf(extra,sizeof extra,"Content-Length: %I64u\r\nContent-Disposition: attachment; filename=\"download\"; filename*=UTF-8''",((unsigned long long)info.nFileSizeHigh<<32)|info.nFileSizeLow);
 const char*h="0123456789ABCDEF";
 for(unsigned char*r=(unsigned char*)raw;*r;r++){extra[n++]='%';extra[n++]=h[*r>>4];extra[n++]=h[*r&15];}
 strcpy(extra+n,"\r\n");
 DWORD got;
 if(headers(c,200,"application/octet-stream",extra))
  while(!c->s->stop&&ReadFile(f,buf,sizeof buf,&got,NULL)&&got)if(!transmit(c,buf,got))break;
 CloseHandle(f);
}
static void upload(Client*c,WCHAR*path,const char*q,long long remaining,const char*initial,int available){
 char raw[1024],buf[65536],random[37];WCHAR name[256],temp[MAX_PATH],suffix[64];
 if(remaining<0||remaining>2147483648LL){reply(c,413);return;}
 wcscpy(temp,path);
 if(param(q,"name",raw,sizeof raw)!=1||!wide(raw,name,COUNT(name))||!valid(name)||!join(path,name)){
  reply(c,400);return;
 }
 if(GetFileAttributesW(path)!=INVALID_FILE_ATTRIBUTES){reply(c,409);return;}
 if(!token(random)){reply(c,500);return;}
 wcscpy(suffix,L".bridge-");wide(random,suffix+8,50);
 if(!join(temp,suffix)){reply(c,400);return;}
 HANDLE f=CreateFileW(temp,GENERIC_WRITE,0,NULL,CREATE_NEW,FILE_ATTRIBUTE_NORMAL,NULL);
 if(f==INVALID_HANDLE_VALUE){reply(c,403);return;}
 int code=200;
 while(remaining>0&&!c->s->stop){
  int n=remaining>sizeof buf?(int)sizeof buf:(int)remaining;
  const char*chunk=buf;
  if(available>0){chunk=initial;if(n>available)n=available;available=0;}
  else n=recv(c->sock,buf,n,0);
  if(n<=0){code=400;break;}
  DWORD sent;
  if(!WriteFile(f,chunk,n,&sent,NULL)||sent!=(DWORD)n){code=507;break;}
  remaining-=n;
 }
 CloseHandle(f);
 if(code==200&&!c->s->stop&&!remaining&&MoveFileW(temp,path)){reply(c,200);return;}
 if(code==200)code=GetFileAttributesW(path)!=INVALID_FILE_ATTRIBUTES?409:403;
 DeleteFileW(temp);reply(c,code);
}
static int same(const char*p,size_t n,const char*literal){
 return p&&n==strlen(literal)&&!_strnicmp(p,literal,n);
}
static void serve(Client*c){
 char buf[16384],target[8192],key[64]={0};
 struct phr_header hdr[80];
 const char*method,*uri;size_t mlen,ulen,count;
 int minor,used=0,offset;
 do{
  int n=recv(c->sock,buf+used,sizeof buf-used,0);
  if(n<=0||c->s->stop)return;
  count=COUNT(hdr);
  offset=phr_parse_request(buf,used+n,&method,&mlen,&uri,&ulen,&minor,hdr,&count,used);
  used+=n;
 }while(offset==-2&&used<sizeof buf);
 if(offset<0||ulen>=sizeof target||memchr(uri,0,ulen)){reply(c,400);return;}
 memcpy(target,uri,ulen);target[ulen]=0;
 char*q=strchr(target,'?');if(q)*q++=0;
 BOOL get=same(method,mlen,"GET"),post=same(method,mlen,"POST");
 if(get&&!strcmp(target,"/")){
  if(headers(c,200,"text/html; charset=utf-8",""))transmit(c,PAGE,sizeof PAGE-1);
  return;
 }
 if(get&&!strcmp(target,"/licenses")){
  if(headers(c,200,"text/plain; charset=utf-8",""))transmit(c,NOTICE,sizeof NOTICE-1);
  return;
 }
 long long len=-1;BOOL auth=FALSE;
 for(int i=0;i<count;i++){
  struct phr_header*x=hdr+i;
  if(!x->name||same(x->name,x->name_len,"Transfer-Encoding")){reply(c,400);return;}
  if(same(x->name,x->name_len,"X-Key"))auth=x->value_len==36&&!memcmp(x->value,c->s->key,36);
  if(same(x->name,x->name_len,"Content-Length")){
   if(len!=-1||!x->value_len||x->value_len>10){reply(c,400);return;}
   len=0;
   for(int j=0;j<x->value_len;j++){
    int digit=x->value[j]-'0';if(digit<0||digit>9){reply(c,400);return;}
    len=len*10+digit;
   }
  }
 }
 if(!auth&&!(get&&!strcmp(target,"/get")&&param(q,"k",key,sizeof key)==1&&!strcmp(key,c->s->key))){reply(c,403);return;}
 WCHAR path[MAX_PATH];
 if(!resolve(c->s,q,path,strcmp(target,"/get")!=0)){reply(c,400);return;}
 if(get&&!strcmp(target,"/list"))listing(c,path);
 else if(get&&!strcmp(target,"/get"))download(c,path);
 else if(post&&!strcmp(target,"/put")&&c->s->write)upload(c,path,q,len,buf+offset,used-offset);
 else reply(c,403);
}
static DWORD WINAPI worker(void*arg){
 Client*c=arg;Session*s=c->s;
 DWORD timeout=30000;
 setsockopt(c->sock,0xffff,0x1006,&timeout,sizeof timeout);
 setsockopt(c->sock,0xffff,0x1005,&timeout,sizeof timeout);
 serve(c);
 // Let the client receive an early error even if its request body is still in flight.
 shutdown(c->sock,1);
 timeout=200;
 setsockopt(c->sock,0xffff,0x1006,&timeout,sizeof timeout);
 char tail[4096];
 for(int i=0;i<16&&!s->stop;i++)if(recv(c->sock,tail,sizeof tail,0)<=0)break;
 closesocket(c->sock);free(c);
 InterlockedDecrement(&s->workers);release(s);return 0;
}
static DWORD WINAPI listener(void*arg){
 Session*s=arg;
 while(!s->stop){
  Sock sock=accept(s->listener,NULL,NULL);
  if(sock==BAD){Sleep(20);continue;}
  ULONG blocking=0;
  if(ioctlsocket(sock,0x8004667e,&blocking)||s->workers>=12){closesocket(sock);continue;}
  Client*c=malloc(sizeof *c);if(!c){closesocket(sock);continue;}
  c->sock=sock;c->s=s;
  InterlockedIncrement(&s->refs);InterlockedIncrement(&s->workers);
  HANDLE th=CreateThread(NULL,0,worker,c,0,NULL);
  if(th)CloseHandle(th);
  else{closesocket(sock);free(c);InterlockedDecrement(&s->workers);release(s);}
 }
 closesocket(s->listener);release(s);return 0;
}
static Session*start_server(const WCHAR*folder,const char*ip,BOOL writable){
 WCHAR path[MAX_PATH];
 if(!*folder||!ip[0]||inet_addr(ip)==0||inet_addr(ip)==0xffffffff)return NULL;
 DWORD n=GetFullPathNameW(folder,MAX_PATH,path,NULL);
 if(!n||n>=MAX_PATH||!isdir(path))return NULL;
 Session*s=calloc(1,sizeof *s);if(!s)return NULL;
 s->refs=2;s->write=writable;wcscpy(s->root,path);
 Address addr={0};addr.family=2;addr.ip=inet_addr(ip);
 int len=sizeof addr;ULONG nonblocking=1;
 s->listener=socket(2,1,6);
 if(s->listener!=BAD&&token(s->key)&&!bind(s->listener,&addr,len)&&!getsockname(s->listener,&addr,&len)&&
    !listen(s->listener,12)&&!ioctlsocket(s->listener,0x8004667e,&nonblocking)){
  _snprintf(s->url,sizeof s->url,"http://%s:%u/#%s",ip,(unsigned)ntohs(addr.port),s->key);
  HANDLE th=CreateThread(NULL,0,listener,s,0,NULL);
  if(th){CloseHandle(th);return s;}
 }
 if(s->listener!=BAD)closesocket(s->listener);
 free(s);return NULL;
}
static void stop_server(Session*s){
 if(s){InterlockedExchange(&s->stop,1);release(s);}
}

