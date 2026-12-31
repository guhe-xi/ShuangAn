#include "platform.h"
#include "server.h"
#include "system.h"
int main(int argc,char**argv){
 WCHAR name[64],pass[128];
 char uri[1600];
 if(!read_key(L"<sharedKey><protected>false</protected><keyMaterial>abc&amp;d;ef</keyMaterial></sharedKey>",pass))return 5;
 if(!wifi_uri(L"test",pass,uri)||strcmp(uri,"WIFI:T:WPA;S:test;P:abc&d\\;ef;"))return 6;
 wifi_read(name,pass);
 fprintf(stderr,"Wi-Fi name available=%d, password available=%d\n",!!*name,!!*pass);
 wipe(pass,sizeof pass);
 HWND cb=CreateWindowW(L"COMBOBOX",L"",CBS_DROPDOWN,0,0,10,10,NULL,NULL,GetModuleHandleW(NULL),NULL);
 ip_load(cb);
 fprintf(stderr,"IP count=%d, SMB count=%d\n",(int)SendMessageW(cb,CB_GETCOUNT,0,0),shares(cb));
 DestroyWindow(cb);
 BYTE ws[512];if(WSAStartup(0x202,ws))return 1;
 Session*s=start_server(L"out\\fixture","127.0.0.1",argc==1);
 if(!s)return 2;
 puts(s->url);fflush(stdout);
 getchar();stop_server(s);Sleep(100);return 0;
}


