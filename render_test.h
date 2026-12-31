static void render_test(void){
 RECT r;GetClientRect(app,&r);
 HDC dc=CreateCompatibleDC(NULL);
 BITMAPINFO info={0};BITMAPINFOHEADER*h=&info.bmiHeader;
 h->biSize=sizeof *h;h->biWidth=r.right;h->biHeight=r.bottom;h->biPlanes=1;h->biBitCount=32;
 void*bits=NULL;
 HBITMAP bmp=CreateDIBSection(dc,&info,DIB_RGB_COLORS,&bits,NULL,0);SelectObject(dc,bmp);paint(dc);
 for(HWND item=GetWindow(app,GW_CHILD);item;item=GetWindow(item,GW_HWNDNEXT)){
  RECT b;GetWindowRect(item,&b);MapWindowPoints(NULL,app,(POINT*)&b,2);
  SaveDC(dc);SetViewportOrgEx(dc,b.left,b.top,NULL);
  SendMessageW(item,WM_PRINT,(WPARAM)dc,PRF_CLIENT|PRF_CHILDREN|PRF_NONCLIENT);RestoreDC(dc,-1);
 }
 GdiFlush();
 BITMAPFILEHEADER fh={0};fh.bfType=0x4d42;fh.bfOffBits=sizeof fh+sizeof *h;fh.bfSize=fh.bfOffBits+4*r.right*r.bottom;
 FILE*f=fopen("out/sample.bmp","wb");if(f){
 fwrite(&fh,sizeof fh,1,f);fwrite(h,sizeof *h,1,f);fwrite(bits,4,r.right*r.bottom,f);fclose(f);}
 DeleteDC(dc);DeleteObject(bmp);
}
