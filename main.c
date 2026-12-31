#include "platform.h"
#include "server.h"
#include "system.h"

#define BG RGB(241,246,248)
#define INK RGB(19,49,65)
#define TEAL RGB(0,108,100)
#define MUTED RGB(78,105,117)
#define WHITE RGB(255,255,255)
#define W 656
#define H 612
enum {FOLDER=101,BROWSE,SCAN,IP,WRITEOK,SSID,PASS,RELOAD,MAKEQR,TOGGLE};
static HWND app,folder,ip,uploadBox,ssid,password,start;
static HFONT normal,bold,title,tiny;
static HBRUSH paper;
static Session*active;
static double zoom=1.0;
static WCHAR info[120],status[140];
typedef struct {BYTE data[qrcodegen_BUFFER_LEN_MAX];BOOL valid;} QR;
static QR network,access;
static int px(int x){return (int)(x*zoom+0.5);}
static RECT area(int x,int y,int w,int h){
 RECT rc={px(x),px(y),px(x+w),px(y+h)};return rc;
}
static HFONT font(int h,int weight){
 return CreateFontW(-px(h),0,0,0,weight,FALSE,FALSE,FALSE,DEFAULT_CHARSET,0,0,5,0,L"Microsoft YaHei UI");
}
static HWND control(const WCHAR*type,const WCHAR*text,DWORD style,int id,int x,int y,int w,int h){
 HWND item=CreateWindowExW(0,type,text,style|WS_CHILD|WS_VISIBLE|WS_TABSTOP,px(x),px(y),px(w),px(h),app,(HMENU)(UINT_PTR)id,GetModuleHandleW(NULL),NULL);
 SendMessageW(item,WM_SETFONT,(WPARAM)normal,TRUE);return item;
}
static void rect(HDC dc,RECT rc,COLORREF color){
 HBRUSH brush=CreateSolidBrush(color);FillRect(dc,&rc,brush);DeleteObject(brush);
}
static void label(HDC dc,HFONT f,COLORREF color,const WCHAR*text,int x,int y,int w,int h,BOOL center){
 RECT rc=area(x,y,w,h);
 SelectObject(dc,f);SetBkMode(dc,TRANSPARENT);SetTextColor(dc,color);
 DrawTextW(dc,text,-1,&rc,DT_SINGLELINE|DT_VCENTER|DT_NOPREFIX|DT_END_ELLIPSIS|(center?DT_CENTER:DT_LEFT));
}
static BOOL generate(QR*q,const char*data){
 BYTE temp[qrcodegen_BUFFER_LEN_MAX];
 q->valid=qrcodegen_encodeText(data,temp,q->data,qrcodegen_Ecc_MEDIUM,1,25,qrcodegen_Mask_AUTO,true);
 wipe(temp,sizeof temp);return q->valid;
}
static void paintqr(HDC dc,QR*q,int x,const WCHAR*placeholder){
 RECT rc=area(x,241,300,225);
 if(!q->valid){
  rect(dc,area(x+43,251,214,203),BG);
  label(dc,normal,MUTED,placeholder,x,329,300,42,TRUE);
  return;
 }
 int n=qrcodegen_getSize(q->data);
 int scale=(rc.bottom-rc.top)/(n+8);
 int u=(rc.left+rc.right-n*scale)/2,v=(rc.top+rc.bottom-n*scale)/2;
 HBRUSH black=GetStockObject(BLACK_BRUSH);
 for(int row=0;row<n;row++)for(int col=0;col<n;col++){
  if(qrcodegen_getModule(q->data,col,row)){
   RECT cell={u+col*scale,v+row*scale,u+(col+1)*scale,v+(row+1)*scale};
   FillRect(dc,&cell,black);
  }
 }
}
static void paint(HDC dest){
 RECT rc;GetClientRect(app,&rc);
 HDC dc=CreateCompatibleDC(dest);HBITMAP bm=CreateCompatibleBitmap(dest,rc.right,rc.bottom);
 HGDIOBJ old=SelectObject(dc,bm);
 rect(dc,rc,BG);rect(dc,area(0,0,W,64),INK);
 label(dc,title,WHITE,L"双岸",22,6,91,50,FALSE);
 label(dc,normal,RGB(182,216,218),L"局域网文件传输",112,10,235,46,FALSE);
 label(dc,bold,active?RGB(121,234,197):RGB(190,207,215),active?L"●  共享中":L"○  未共享",492,10,140,44,TRUE);
 rect(dc,area(18,78,620,103),WHITE);
 label(dc,bold,INK,L"共享目录",30,86,80,32,FALSE);
 label(dc,bold,INK,L"本机地址",30,130,80,31,FALSE);
 label(dc,tiny,MUTED,info,401,129,229,35,FALSE);
 rect(dc,area(18,195,304,362),WHITE);rect(dc,area(334,195,304,362),WHITE);
 label(dc,bold,TEAL,L"01    连接 Wi-Fi",34,203,238,32,FALSE);
 label(dc,bold,TEAL,L"02    打开文件页",350,203,240,32,FALSE);
 paintqr(dc,&network,20,L"填写热点名称和密码后生成");
 paintqr(dc,&access,336,L"点击下方按钮生成访问码");
 label(dc,tiny,MUTED,L"网络",30,468,36,31,FALSE);
 label(dc,tiny,MUTED,L"密码",176,468,37,31,FALSE);
 label(dc,tiny,MUTED,status,341,468,290,31,TRUE);
 label(dc,tiny,MUTED,L"仅在可信网络使用  ·  持访问码者可读取共享目录及子目录",15,565,626,34,TRUE);
 BitBlt(dest,0,0,rc.right,rc.bottom,dc,0,0,SRCCOPY);
 SelectObject(dc,old);DeleteObject(bm);DeleteDC(dc);
}
static void drawbtn(DRAWITEMSTRUCT*d){
 BOOL primary=d->CtlID==TOGGLE,off=d->itemState&ODS_DISABLED;
 COLORREF bg=primary?(active?RGB(158,56,42):TEAL):RGB(223,240,239);
 if(d->itemState&ODS_SELECTED)bg=primary?INK:RGB(187,226,221);
 rect(d->hDC,d->rcItem,off?BG:bg);
 WCHAR text[64];GetWindowTextW(d->hwndItem,text,COUNT(text));
 SelectObject(d->hDC,primary?bold:normal);SetBkMode(d->hDC,TRANSPARENT);SetTextColor(d->hDC,off?MUTED:(primary?WHITE:TEAL));
 DrawTextW(d->hDC,text,-1,&d->rcItem,DT_CENTER|DT_VCENTER|DT_SINGLELINE);
 if(d->itemState&ODS_FOCUS){RECT r=d->rcItem;InflateRect(&r,-3,-3);DrawFocusRect(d->hDC,&r);}
}
static void makewifi(void){
 WCHAR name[64],pw[128];char data[1600];
 GetWindowTextW(ssid,name,COUNT(name));GetWindowTextW(password,pw,COUNT(pw));
 wipe(&network,sizeof network);
 if(wifi_uri(name,pw,data))generate(&network,data);
 wipe(data,sizeof data);wipe(pw,sizeof pw);
 InvalidateRect(app,NULL,FALSE);
}
static void detect(void){
 WCHAR name[64]={0},pw[128]={0};
#ifdef PREVIEW
 wcscpy(name,L"Demo Wi-Fi");wcscpy(pw,L"demo12345");
#else
 wifi_read(name,pw);
#endif
 SetWindowTextW(ssid,name);SetWindowTextW(password,pw);wipe(pw,sizeof pw);makewifi();
 if(!active)ip_load(ip);
}
static void scan(BOOL initial){
 WCHAR path[MAX_PATH];
 int n=shares(folder);
 if(initial&&restore(path)){
  SetWindowTextW(folder,path);wcscpy(info,L"已恢复上次的共享目录");
 }else if(n>0)wsprintfW(info,L"可选 %d 个 SMB 共享目录",n);
 else wcscpy(info,n<0?L"无法枚举共享，可手动选择":L"未发现普通 SMB 共享");
 InvalidateRect(app,NULL,FALSE);
}
static void toggle(void){
 if(active){
  stop_server(active);active=NULL;wipe(&access,sizeof access);
  wcscpy(status,L"已停止共享，原访问码失效");
 }else{
  WCHAR dir[MAX_PATH],addr[32];char ipv4[32];
  GetWindowTextW(folder,dir,MAX_PATH);GetWindowTextW(ip,addr,32);
  if(!utf8(addr,ipv4,32)||!(active=start_server(dir,ipv4,SendMessageW(uploadBox,BM_GETCHECK,0,0)==BST_CHECKED))){
   MessageBoxW(app,L"请检查目录是否存在、本机地址是否可用。",L"无法开始共享",MB_ICONWARNING);return;
  }
  if(!generate(&access,active->url)){
   stop_server(active);active=NULL;return;
  }
  char shorturl[100];strcpy(shorturl,active->url);*strchr(shorturl,'#')=0;
  wide(shorturl,status,COUNT(status));
 }
 int ids[]={FOLDER,BROWSE,SCAN,IP,WRITEOK};
 for(int i=0;i<COUNT(ids);i++)EnableWindow(GetDlgItem(app,ids[i]),!active);
 SetWindowTextW(start,active?L"停止共享":L"开始共享");
 InvalidateRect(app,NULL,FALSE);
}
static void setup(void){
 normal=font(15,400);title=font(26,700);bold=font(17,600);tiny=font(14,400);
 paper=CreateSolidBrush(WHITE);
 folder=control(L"COMBOBOX",L"",CBS_DROPDOWN|CBS_AUTOHSCROLL|CBS_SORT|WS_VSCROLL,FOLDER,110,89,322,210);
 SendMessageW(folder,CB_LIMITTEXT,MAX_PATH-1,0);
 control(L"BUTTON",L"选择目录",BS_OWNERDRAW,BROWSE,441,87,83,31);
 control(L"BUTTON",L"检测 SMB",BS_OWNERDRAW,SCAN,532,87,94,31);
 ip=control(L"COMBOBOX",L"",CBS_DROPDOWNLIST|WS_VSCROLL,IP,110,133,158,186);
 uploadBox=control(L"BUTTON",L"允许上传",BS_AUTOCHECKBOX,WRITEOK,286,130,105,31);
 SendMessageW(uploadBox,BM_SETCHECK,BST_CHECKED,0);
 ssid=control(L"EDIT",L"",WS_BORDER|ES_AUTOHSCROLL,SSID,67,472,99,25);
 password=control(L"EDIT",L"",WS_BORDER|ES_AUTOHSCROLL|ES_PASSWORD,PASS,214,472,95,25);
 SendMessageW(ssid,EM_LIMITTEXT,63,0);SendMessageW(password,EM_LIMITTEXT,127,0);
 control(L"BUTTON",L"重新读取 Wi-Fi",BS_OWNERDRAW,RELOAD,30,508,138,36);
 control(L"BUTTON",L"生成联网码",BS_OWNERDRAW,MAKEQR,176,508,134,36);
 start=control(L"BUTTON",L"开始共享",BS_OWNERDRAW,TOGGLE,347,508,278,36);
 wcscpy(status,L"连接同一网络后扫码，无需安装应用");
 init_config();scan(TRUE);detect();
}
static LRESULT CALLBACK proc(HWND h,UINT msg,WPARAM w,LPARAM l){
 switch(msg){
 case WM_ERASEBKGND:return 1;
 case WM_PRINT:if(normal)paint((HDC)w);return DefWindowProcW(h,msg,w,l);
 case WM_PRINTCLIENT:if(normal)paint((HDC)w);return 0;
 case WM_PAINT:{PAINTSTRUCT ps;HDC dc=BeginPaint(h,&ps);if(normal)paint(dc);EndPaint(h,&ps);return 0;}
 case WM_DRAWITEM:drawbtn((DRAWITEMSTRUCT*)l);return TRUE;
 case WM_CTLCOLORSTATIC:
 case WM_CTLCOLORBTN:SetBkColor((HDC)w,WHITE);SetTextColor((HDC)w,INK);return (LRESULT)paper;
 case WM_COMMAND:
  switch(LOWORD(w)){
   case SSID:case PASS:
    if(HIWORD(w)==EN_CHANGE){wipe(&network,sizeof network);InvalidateRect(app,NULL,FALSE);}break;
   case BROWSE:{
    WCHAR pick[MAX_PATH],display[MAX_PATH];
    Browse b={h,NULL,display,L"选择允许访问的目录",0x51,NULL,0,0};
    void*id=SHBrowseForFolderW(&b);
    if(id){if(SHGetPathFromIDListW(id,pick)){SetWindowTextW(folder,pick);wcscpy(info,L"已选择自定义目录");InvalidateRect(h,NULL,FALSE);}CoTaskMemFree(id);}
    break;
   }
   case SCAN:scan(FALSE);break;
   case RELOAD:detect();break;
   case MAKEQR:makewifi();break;
   case FOLDER:if(HIWORD(w)==CBN_SELCHANGE||HIWORD(w)==CBN_EDITCHANGE){wcscpy(info,L"请确认共享目录");InvalidateRect(app,NULL,FALSE);}break;
   case TOGGLE:toggle();break;
  }
  return 0;
 case WM_CLOSE:{
  WCHAR dir[MAX_PATH];GetWindowTextW(folder,dir,MAX_PATH);
  if(active){stop_server(active);active=NULL;}
  if(isdir(dir)&&!save_folder(dir))MessageBoxW(h,L"目录配置无法保存。",L"双岸",MB_ICONWARNING);
  DestroyWindow(h);return 0;
 }
 case WM_DESTROY:PostQuitMessage(0);return 0;
 }
 return DefWindowProcW(h,msg,w,l);
}
#ifdef PREVIEW
#include "render_test.h"
#endif
int WINAPI WinMain(HINSTANCE instance,HINSTANCE prev,LPSTR line,int show){
 typedef BOOL(WINAPI *DpiAware)(void);
 DpiAware enable=(DpiAware)GetProcAddress(GetModuleHandleW(L"user32.dll"),"SetProcessDPIAware");
 if(enable)enable();
 BYTE ws[512];if(WSAStartup(0x202,ws))return 1;
 CoInitialize(NULL);
 HDC dc=GetDC(NULL);zoom=GetDeviceCaps(dc,LOGPIXELSY)/96.0;ReleaseDC(NULL,dc);
 RECT work;SystemParametersInfoW(SPI_GETWORKAREA,0,&work,0);
 while((px(H)+78>work.bottom-work.top||px(W)+30>work.right-work.left)&&zoom>0.72)zoom-=0.03;
 WNDCLASSW cls={0};cls.hInstance=instance;cls.lpfnWndProc=proc;cls.lpszClassName=L"ShuangAnNative";
 cls.hCursor=LoadCursorW(NULL,IDC_ARROW);cls.hIcon=LoadIconW(NULL,IDI_APPLICATION);
 if(!RegisterClassW(&cls))return 1;
 DWORD style=WS_CAPTION|WS_SYSMENU|WS_MINIMIZEBOX|WS_CLIPCHILDREN;
 RECT rc=area(0,0,W,H);AdjustWindowRect(&rc,style,FALSE);
 int width=rc.right-rc.left,height=rc.bottom-rc.top;
 app=CreateWindowW(cls.lpszClassName,L"双岸  ·  局域网文件传输",style,(work.left+work.right-width)/2,(work.top+work.bottom-height)/2,width,height,NULL,NULL,instance,NULL);
 if(!app)return 2;
 setup();
#ifdef PREVIEW
 generate(&access,"http://127.0.0.1:12345/#demo-only"); render_test();DestroyWindow(app);
#else
 ShowWindow(app,show);UpdateWindow(app);
#endif
 MSG msg;
 while(GetMessageW(&msg,NULL,0,0)>0){
  if(!IsDialogMessageW(app,&msg)){TranslateMessage(&msg);DispatchMessageW(&msg);}
 }
 DeleteObject(paper);DeleteObject(normal);DeleteObject(title);DeleteObject(tiny);DeleteObject(bold);
 CoUninitialize();return 0;
}




