#define UNICODE
#define _UNICODE
#define WINVER 0x0601
#define _WIN32_WINNT 0x0601
#include <windows.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <wchar.h>
#include <stdint.h>
#include "vendor/qrcodegen.h"
#include "vendor/picohttpparser.h"
#include "assets.h"
#define COUNT(x) (sizeof(x)/sizeof((x)[0]))
static void wipe(void*p,size_t n){volatile BYTE*b=p;while(n--)*b++=0;}
// Extra declarations for the minimal x64 SDK shipped with TinyCC.
__declspec(dllimport) int WINAPI MultiByteToWideChar(UINT,DWORD,const char*,int,WCHAR*,int);
__declspec(dllimport) int WINAPI WideCharToMultiByte(UINT,DWORD,const WCHAR*,int,char*,int,const char*,BOOL*);
typedef UINT_PTR Sock;
#define BAD ((Sock)-1)
typedef struct {USHORT family,port;DWORD ip;char pad[8];} Address;
int WSAStartup(WORD,void*);
int WSACleanup(void);
Sock socket(int,int,int);
int closesocket(Sock);
int shutdown(Sock,int);
int bind(Sock,Address*,int);
int listen(Sock,int);
int getsockname(Sock,Address*,int*);
Sock accept(Sock,void*,void*);
int send(Sock,const char*,int,int);
int recv(Sock,char*,int,int);
int setsockopt(Sock,int,int,const void*,int);
int ioctlsocket(Sock,long,ULONG*);
DWORD inet_addr(const char*);
USHORT ntohs(USHORT);
long BCryptGenRandom(void*,BYTE*,ULONG,ULONG);
DWORD GetIpAddrTable(void*,DWORD*,BOOL);
typedef struct {DWORD addr,index,mask,bcast,size;WORD unused,type;} IpRow;
typedef struct {DWORD n; IpRow row[1];} IpList;
typedef struct {GUID guid;WCHAR desc[256];DWORD state;} Adapter;
typedef struct {DWORD count,index;Adapter entries[1];} Adapters;
typedef struct {DWORD state,mode;WCHAR profile[256];DWORD length;BYTE ssid[32];} Link;
typedef struct {WCHAR*name;DWORD type;WCHAR*comment;DWORD perm,max,current;WCHAR*path,*pass;} Share;
DWORD NetShareEnum(WCHAR*,DWORD,void*,DWORD,DWORD*,DWORD*,DWORD*);
DWORD NetApiBufferFree(void*);
typedef struct {HWND owner;void*root;WCHAR*display;const WCHAR*title;UINT flags;void*cb;LPARAM arg;int image;} Browse;
void* SHBrowseForFolderW(Browse*);
BOOL SHGetPathFromIDListW(void*,WCHAR*);
void CoTaskMemFree(void*);
HRESULT CoInitialize(void*);
void CoUninitialize(void);
static BOOL wide(const char *src,WCHAR*dst,int n){return MultiByteToWideChar(65001,8,src,-1,dst,n)>0;}
static BOOL utf8(const WCHAR*src,char*dst,int n){return WideCharToMultiByte(65001,0,src,-1,dst,n,NULL,NULL)>0;}
static BOOL isdir(const WCHAR*p){
 DWORD a=GetFileAttributesW(p);
 return a!=INVALID_FILE_ATTRIBUTES && (a&FILE_ATTRIBUTE_DIRECTORY);
}
static int hexval(char c){
 if(c>='0'&&c<='9')return c-'0';
 if(c>='A'&&c<='F')return c-'A'+10;
 if(c>='a'&&c<='f')return c-'a'+10;
 return -1;
}
static BOOL token(char *out){
 BYTE r[18];const char*h="0123456789abcdef";
 if(BCryptGenRandom(NULL,r,sizeof r,2)!=0)return FALSE;
 for(int i=0;i<18;i++){out[2*i]=h[r[i]>>4];out[2*i+1]=h[r[i]&15];}
 out[36]=0;return TRUE;
}
