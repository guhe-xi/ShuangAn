// A single UTF-8 JSON field, compatible with the previous desktop build.
static WCHAR config[MAX_PATH];
static void init_config(void){
 DWORD n=GetEnvironmentVariableW(L"LOCALAPPDATA",config,MAX_PATH);
 if(!n||n>MAX_PATH-30){*config=0;return;}
 wcscat(config,L"\\双岸");CreateDirectoryW(config,NULL);
 wcscat(config,L"\\settings.json");
}
static BOOL save_folder(const WCHAR*folder){
 WCHAR full[MAX_PATH],tmp[MAX_PATH];char raw[1100],json[2300];
 if(!*config||!*folder)return FALSE;
 DWORD size=GetFullPathNameW(folder,MAX_PATH,full,NULL);
 if(!size||size>=MAX_PATH||!isdir(full)||!utf8(full,raw,sizeof raw))return FALSE;
 strcpy(json,"{\"folder\": \"");
 char*q=json+strlen(json);
 for(char*r=raw;*r;r++){if(*r=='\\'||*r=='"')*q++='\\';*q++=*r;}
 strcpy(q,"\"}");
 wcscpy(tmp,config);wcscat(tmp,L".tmp");
 HANDLE f=CreateFileW(tmp,GENERIC_WRITE,0,NULL,CREATE_ALWAYS,FILE_ATTRIBUTE_NORMAL,NULL);
 if(f==INVALID_HANDLE_VALUE)return FALSE;
 DWORD n;
 BOOL ok=WriteFile(f,json,strlen(json),&n,NULL)&&n==strlen(json);
 CloseHandle(f);
 if(ok&&MoveFileExW(tmp,config,MOVEFILE_REPLACE_EXISTING))return TRUE;
 DeleteFileW(tmp);return FALSE;
}
static BOOL restore(WCHAR*path){
 char json[2400],raw[1100];DWORD n=0;
 HANDLE f=CreateFileW(config,GENERIC_READ,FILE_SHARE_READ,NULL,OPEN_EXISTING,0,NULL);
 if(f==INVALID_HANDLE_VALUE)return FALSE;
 BOOL ok=ReadFile(f,json,sizeof json-1,&n,NULL);CloseHandle(f);if(!ok)return FALSE;
 json[n]=0;
 char*start=strstr(json,"\"folder\"");
 if(!start||!(start=strchr(start+8,':'))||!(start=strchr(start,'"')))return FALSE;
 int used=0;
 for(start++;*start&&*start!='"';start++){
  if(*start=='\\'&&*++start!='\\')return FALSE;
  if(used>=sizeof raw-1)return FALSE;
  raw[used++]=*start;
 }
 raw[used]=0;
 return *start=='"'&&wide(raw,path,MAX_PATH)&&isdir(path);
}
// Only query the profile reported by the currently connected adapter.
typedef DWORD (WINAPI *OpenWlan)(DWORD,void*,DWORD*,HANDLE*);
typedef DWORD (WINAPI *EnumWlan)(HANDLE,void*,Adapters**);
typedef DWORD (WINAPI *QueryWlan)(HANDLE,GUID*,DWORD,void*,DWORD*,Link**,void*);
typedef DWORD (WINAPI *ProfileWlan)(HANDLE,GUID*,WCHAR*,void*,WCHAR**,DWORD*,DWORD*);
typedef void (WINAPI *FreeWlan)(void*);
typedef DWORD (WINAPI *CloseWlan)(HANDLE,void*);
static BOOL read_key(const WCHAR*xml,WCHAR*password){
 const WCHAR*p=wcsstr(xml,L"<sharedKey>");
 if(!p)return FALSE;
 const WCHAR*end=wcsstr(p,L"</sharedKey>");
 const WCHAR*clear=wcsstr(p,L"<protected>false</protected>");
 const WCHAR*value=wcsstr(p,L"<keyMaterial>");
 if(!end||!clear||clear>end||!value||value>end)return FALSE;
 value+=13;
 const WCHAR*last=wcsstr(value,L"</keyMaterial>");
 if(!last||last>end)return FALSE;
 const WCHAR*entities[]={L"&amp;",L"&lt;",L"&gt;",L"&quot;",L"&apos;"};
 int n=0;
 while(value<last){
  if(n>=127)return FALSE;
  if(*value=='&'){
   int j=0;
   for(;j<COUNT(entities);j++)if(!wcsncmp(value,entities[j],wcslen(entities[j])))break;
   if(j==COUNT(entities))return FALSE;
   password[n++]=L"&<>\"'"[j];value+=wcslen(entities[j]);
  }else password[n++]=*value++;
 }
 password[n]=0;
 return n>0;
}
static DWORD wifi_index;
static void wifi_read(WCHAR*name,WCHAR*password){
 *name=*password=0;wifi_index=0;
 HMODULE lib=LoadLibraryExW(L"wlanapi.dll",NULL,0x800);
 if(!lib)return;
 OpenWlan open=(OpenWlan)GetProcAddress(lib,"WlanOpenHandle");
 EnumWlan enumerate=(EnumWlan)GetProcAddress(lib,"WlanEnumInterfaces");
 QueryWlan query=(QueryWlan)GetProcAddress(lib,"WlanQueryInterface");
 ProfileWlan profile=(ProfileWlan)GetProcAddress(lib,"WlanGetProfile");
 FreeWlan dispose=(FreeWlan)GetProcAddress(lib,"WlanFreeMemory");
 CloseWlan close=(CloseWlan)GetProcAddress(lib,"WlanCloseHandle");
 DWORD version=0;HANDLE h=NULL;Adapters*list=NULL;
 if(open&&enumerate&&query&&profile&&dispose&&close&&!open(2,NULL,&version,&h)){
  if(!enumerate(h,NULL,&list)){
   for(DWORD i=0;i<list->count;i++){
    Adapter*a=list->entries+i;Link*link=NULL;DWORD bytes=0;
    if(a->state!=1||query(h,&a->guid,7,NULL,&bytes,&link,NULL))continue;
    if(bytes>=sizeof(Link)&&link->state==1&&link->length>0&&link->length<=32){
     char raw[33]={0};memcpy(raw,link->ssid,link->length);
     DWORD flags=4;WCHAR*xml=NULL;
     if(strlen(raw)==link->length&&wide(raw,name,64)&&link->profile[0]&&!profile(h,&a->guid,link->profile,NULL,&xml,&flags,NULL)){
      if(!read_key(xml,password))*password=0;
      wipe(xml,wcslen(xml)*sizeof(WCHAR));dispose(xml);
     }
     HMODULE ip=GetModuleHandleW(L"iphlpapi.dll");
     if(ip){
      typedef DWORD (WINAPI *Convert)(void*,void*);
      Convert toLuid=(Convert)GetProcAddress(ip,"ConvertInterfaceGuidToLuid");
      Convert toIndex=(Convert)GetProcAddress(ip,"ConvertInterfaceLuidToIndex");
      ULONGLONG luid;
      if(toLuid&&toIndex&&!toLuid(&a->guid,&luid))toIndex(&luid,&wifi_index);
     }
     dispose(link);break;
    }
    dispose(link);
   }
   dispose(list);
  }
  close(h,NULL);
 }
 FreeLibrary(lib);
}
static BOOL wifi_uri(const WCHAR*name,const WCHAR*pass,char*dest){
 char n[256],pw[512];
 if(!*name||!*pass||!utf8(name,n,sizeof n)||!utf8(pass,pw,sizeof pw))return FALSE;
 strcpy(dest,"WIFI:T:WPA;S:");
 char*t=dest+strlen(dest);
 for(int i=0;i<2;i++){
  if(i){strcpy(t,";P:");t+=3;}
  for(char*s=i?pw:n;*s;s++){
   if(strchr("\\;,:\"",*s))*t++='\\';
   *t++=*s;
  }
 }
 *t++=';';*t=0;wipe(pw,sizeof pw);return TRUE;
}
static void ip_load(HWND box){
 DWORD bytes=0;
 SendMessageW(box,CB_RESETCONTENT,0,0);
 GetIpAddrTable(NULL,&bytes,FALSE);
 IpList*lst=bytes?malloc(bytes):NULL;
 int chosen=0;
 if(lst&&!GetIpAddrTable(lst,&bytes,FALSE)){
  for(DWORD i=0;i<lst->n;i++){
   IpRow*r=lst->row+i;
   BYTE*b=(BYTE*)&r->addr;
   if(!b[0]||b[0]==127||(b[0]==169&&b[1]==254))continue;
   WCHAR addr[32];wsprintfW(addr,L"%u.%u.%u.%u",b[0],b[1],b[2],b[3]);
   int k=SendMessageW(box,CB_ADDSTRING,0,(LPARAM)addr);
   if(wifi_index==r->index)chosen=k;
  }
 }
 free(lst);
 if(!SendMessageW(box,CB_GETCOUNT,0,0))SendMessageW(box,CB_ADDSTRING,0,(LPARAM)L"127.0.0.1");
 SendMessageW(box,CB_SETCURSEL,chosen,0);
}
static int shares(HWND box){
 Share*items=NULL;DWORD count=0,total=0;
 SendMessageW(box,CB_RESETCONTENT,0,0);
 DWORD error=NetShareEnum(NULL,2,&items,0xffffffff,&count,&total,NULL);
 if(!error){
  for(DWORD i=0;i<count;i++){
   Share*item=items+i;
   if(item->type||!item->path||!item->name||!item->name[0]||item->name[wcslen(item->name)-1]=='$'||wcslen(item->path)>=MAX_PATH)continue;
   if(isdir(item->path)&&SendMessageW(box,CB_FINDSTRINGEXACT,-1,(LPARAM)item->path)==CB_ERR)
    SendMessageW(box,CB_ADDSTRING,0,(LPARAM)item->path);
  }
 }
 if(items)NetApiBufferFree(items);
 int n=SendMessageW(box,CB_GETCOUNT,0,0);
 if(!n){
  WCHAR home[MAX_PATH];DWORD len=GetModuleFileNameW(NULL,home,MAX_PATH);
  if(len&&len<MAX_PATH&&wcsrchr(home,'\\')){
   *wcsrchr(home,'\\')=0;
   if(join(home,L"交换文件")){
    CreateDirectoryW(home,NULL);
    if(isdir(home))SendMessageW(box,CB_ADDSTRING,0,(LPARAM)home);
   }
  }
 }
 SendMessageW(box,CB_SETCURSEL,0,0);
 return error?-1:n;
}
