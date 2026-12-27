// SPDX-License-Identifier: GPL-3.0-only
// OpenOSC Mirror 0.1 for Windows x64
#define _WIN32_WINNT 0x0601
#include <windows.h>
#include <shellapi.h>
#include <shlobj.h>
#include <gdiplus/gdiplus.h>
#include <stdint.h>
#include <stdio.h>
#include <wchar.h>

enum { WIDTH=320, HEIGHT=240, PIXELS=WIDTH*HEIGHT, PACKET=8+66+PIXELS*2+1,
       FRAME=WM_APP+1, LOST, PORT_BASE=2000, DISCONNECT=1001 };
static const wchar_t title[]=L"OpenOSC Mirror 0.1";
static HWND window;
static HANDLE stop, reader;
static CRITICAL_SECTION lock;
static uint32_t pixels[PIXELS], nextPixels[PIXELS];
static int port, capturePort;
static BOOL live, top, borderless, fullscreen, showFPS, hidden;
static RECT normal;
static ULONGLONG first;
static unsigned frames;
static double rate;
static const wchar_t *status=L"Right-click or press Enter to choose the ZT703S COM port";

static BOOL decode(const unsigned char *b, size_t len, uint32_t *out) {
    static const unsigned char masks[]={0,248,0,0,224,7,0,0,31,0,0,0};
    DWORD size,offset,info,compression,bytes;
    LONG w,h;
    WORD planes,bits;
    if (len!=PACKET || memcmp(b,"#6153666BM",10) || b[PACKET-1]!='\n') return FALSE;
    b+=8;
    memcpy(&size,b+2,4); memcpy(&offset,b+10,4); memcpy(&info,b+14,4);
    memcpy(&w,b+18,4); memcpy(&h,b+22,4); memcpy(&planes,b+26,2);
    memcpy(&bits,b+28,2); memcpy(&compression,b+30,4); memcpy(&bytes,b+34,4);
    if (size!=153666 || offset!=66 || info!=40 || w!=WIDTH || h!=-HEIGHT ||
        planes!=1 || bits!=16 || compression!=3 || bytes!=PIXELS*2 ||
        memcmp(b+54,masks,sizeof masks)) return FALSE;
    b+=66;
    for (int i=0;i<PIXELS;i++,b+=2) {
        unsigned v=b[0]+256u*b[1], r=v>>11, g=(v>>5)&63, blue=v&31;
        out[i]=((r<<3|r>>2)<<16)|((g<<2|g>>4)<<8)|(blue<<3|blue>>2);
    }
    return TRUE;
}

static BOOL stopped(void) {return WaitForSingleObject(stop,0)==WAIT_OBJECT_0;}

static BOOL setup(HANDLE h) {
    DCB d={.DCBlength=sizeof(DCB)};
    COMMTIMEOUTS timeouts={.ReadTotalTimeoutConstant=90,.WriteTotalTimeoutConstant=500};
    if (!GetCommState(h,&d)) return FALSE;
    d.BaudRate=CBR_115200; d.ByteSize=8; d.Parity=NOPARITY; d.StopBits=ONESTOPBIT;
    d.fBinary=TRUE; d.fParity=d.fOutX=d.fInX=d.fOutxCtsFlow=d.fOutxDsrFlow=FALSE;
    d.fDtrControl=DTR_CONTROL_ENABLE; d.fRtsControl=RTS_CONTROL_DISABLE;
    d.fDsrSensitivity=d.fNull=d.fAbortOnError=d.fErrorChar=FALSE;
    SetupComm(h,262144,4096);
    return SetCommState(h,&d) && SetCommTimeouts(h,&timeouts) && PurgeComm(h,PURGE_RXCLEAR);
}

static DWORD WINAPI stream(void *unused) {
    (void)unused;
    unsigned received=0;
    wchar_t name[32];
    swprintf(name,32,L"\\\\.\\COM%d",port);
    HANDLE h=CreateFileW(name,GENERIC_READ|GENERIC_WRITE,0,NULL,OPEN_EXISTING,0,NULL);
    const char request[]="DISP:DATA?\n";
    static unsigned char data[PACKET];
    static uint32_t image[PIXELS];
    if (h!=INVALID_HANDLE_VALUE && setup(h)) {
        WaitForSingleObject(stop,150);
        while (!stopped()) {
            DWORD count=0, used=0;
            if (!WriteFile(h,request,sizeof request-1,&count,NULL) || count!=sizeof request-1) break;
            ULONGLONG deadline=GetTickCount64()+3000;
            while (used<PACKET && !stopped() && GetTickCount64()<deadline) {
                DWORD n=PACKET-used;
                if (!ReadFile(h,data+used,n>8192?8192:n,&count,NULL)) break;
                used+=count;
                if (used>=8 && memcmp(data,"#6153666",8)) break;
            }
            if (!decode(data,used,image)) break;
            EnterCriticalSection(&lock);
            memcpy(nextPixels,image,sizeof image);
            LeaveCriticalSection(&lock);
            PostMessageW(window,FRAME,0,0);
            if (capturePort && ++received==12) {
                CloseHandle(h);
                return 0;
            }
        }
    }
    if (h!=INVALID_HANDLE_VALUE) CloseHandle(h);
    if (!stopped()) PostMessageW(window,LOST,0,0);
    return 0;
}

static void closePort(void) {
    if (reader) {
        SetEvent(stop);
        CancelSynchronousIo(reader);
        WaitForSingleObject(reader,INFINITE);
        CloseHandle(reader);
        reader=NULL;
        MSG m;
        while (PeekMessageW(&m,window,FRAME,LOST,PM_REMOVE)) {}
    }
    live=FALSE; frames=0; rate=0;
    if (IsWindow(window)) InvalidateRect(window,NULL,FALSE);
}

static void connectPort(int number) {
    wchar_t question[320];
    swprintf(question,320,L"Is COM%d your ZT703S with USB-UART Bridge OFF?\n\n"
             L"Mirror sends DISP:DATA? repeatedly. With Bridge active, these bytes "
             L"would reach the external board. Close other serial clients first.",number);
    if (MessageBoxW(window,question,title,MB_YESNO|MB_ICONWARNING|MB_DEFBUTTON2)!=IDYES) return;
    closePort();
    port=number;
    ResetEvent(stop);
    reader=CreateThread(NULL,0,stream,NULL,0,NULL);
    status=reader?L"Waiting for a screen frame...":L"Cannot start reader";
}

static BOOL savePNG(void) {
    wchar_t folder[MAX_PATH], path[MAX_PATH];
    SYSTEMTIME t;
    GetLocalTime(&t);
    if (FAILED(SHGetFolderPathW(NULL,CSIDL_MYPICTURES|CSIDL_FLAG_CREATE,NULL,0,folder))
        || wcslen(folder)>MAX_PATH-70) return FALSE;
    wcscat(folder,L"\\OpenOSC Mirror");
    if (!CreateDirectoryW(folder,NULL) && GetLastError()!=ERROR_ALREADY_EXISTS) return FALSE;
    swprintf(path,MAX_PATH,L"%ls\\ZT703S-%04u%02u%02u-%02u%02u%02u-%03u.png",
             folder,t.wYear,t.wMonth,t.wDay,t.wHour,t.wMinute,t.wSecond,t.wMilliseconds);
    const CLSID png={0x557cf406,0x1a04,0x11d3,{0x9a,0x73,0,0,0xf8,0x1e,0xf3,0x2e}};
    GpBitmap *bitmap=NULL;
    if (GdipCreateBitmapFromScan0(WIDTH,HEIGHT,WIDTH*4,PixelFormat32bppRGB,
                                  (BYTE*)pixels,&bitmap)!=Ok) return FALSE;
    BOOL ok=GdipSaveImageToFile((GpImage*)bitmap,path,&png,NULL)==Ok;
    GdipDisposeImage((GpImage*)bitmap);
    return ok;
}

static void paint(HWND w) {
    PAINTSTRUCT ps;
    HDC dc=BeginPaint(w,&ps);
    RECT r;
    GetClientRect(w,&r);
    int k=min(r.right/4,r.bottom/3), x=(r.right-4*k)/2,y=(r.bottom-3*k)/2;
    SetTextColor(dc,RGB(114,227,206));
    SetBkColor(dc,RGB(8,13,19));
    if (live && k>0) {
        BITMAPINFO info={.bmiHeader={.biSize=sizeof(BITMAPINFOHEADER),.biWidth=WIDTH,
            .biHeight=-HEIGHT,.biPlanes=1,.biBitCount=32,.biCompression=BI_RGB}};
        SetStretchBltMode(dc,COLORONCOLOR);
        StretchDIBits(dc,x,y,4*k,3*k,0,0,WIDTH,HEIGHT,pixels,&info,DIB_RGB_COLORS,SRCCOPY);
        ExcludeClipRect(dc,x,y,x+4*k,y+3*k);
    }
    FillRect(dc,&r,GetStockObject(BLACK_BRUSH));
    SelectClipRgn(dc,NULL);
    if (!live) DrawTextW(dc,status,-1,&r,DT_CENTER|DT_VCENTER|DT_SINGLELINE);
    else if (showFPS && rate>0) {
        wchar_t label[40];
        swprintf(label,40,L" %.2f FPS ",rate);
        TextOutW(dc,r.right-100,8,label,(int)wcslen(label));
    }
    EndPaint(w,&ps);
}

static void style(void) {
    DWORD flags=(fullscreen||borderless)?WS_POPUP:WS_OVERLAPPEDWINDOW;
    SetWindowLongPtrW(window,GWL_STYLE,flags|WS_VISIBLE);
    RECT r=normal;
    if (fullscreen) {
        MONITORINFO m={.cbSize=sizeof m};
        GetMonitorInfoW(MonitorFromWindow(window,MONITOR_DEFAULTTONEAREST),&m);
        r=m.rcMonitor;
    }
    SetWindowPos(window,top?HWND_TOPMOST:HWND_NOTOPMOST,r.left,r.top,
                 r.right-r.left,r.bottom-r.top,SWP_FRAMECHANGED);
}

static void action(int key) {
    if (capturePort && key!='Q') return;
    if (key>PORT_BASE) {connectPort(key-PORT_BASE);return;}
    if (key==DISCONNECT) {
        closePort();
        status=L"Disconnected. Press Enter to choose a COM port";
    } else if (key=='F' || key==VK_F11 || (key==VK_ESCAPE && fullscreen)) {
        if (!fullscreen) GetWindowRect(window,&normal);
        fullscreen=!fullscreen;
        style();
    } else if (key=='B' || key=='T') {
        if (!fullscreen) GetWindowRect(window,&normal);
        if (key=='B') borderless=!borderless; else top=!top;
        style();
    } else if (key>='1' && key<='9') {
        int k=key-'0';
        if (fullscreen) {fullscreen=FALSE;style();}
        ShowWindow(window,SW_RESTORE);
        RECT r={0,0,k*WIDTH,k*HEIGHT};
        AdjustWindowRect(&r,GetWindowLongW(window,GWL_STYLE),FALSE);
        SetWindowPos(window,NULL,0,0,r.right-r.left,r.bottom-r.top,SWP_NOMOVE|SWP_NOZORDER);
    } else if (key=='S' && live && !savePNG()) {
        MessageBoxW(window,L"Cannot save PNG in Pictures.",title,MB_ICONERROR);
    } else if (key=='H') showFPS=!showFPS;
    else if (key=='Q') {DestroyWindow(window);return;}
    if (IsWindow(window)) InvalidateRect(window,NULL,FALSE);
}

static void menu(void) {
    HMENU root=CreatePopupMenu(), ports=CreatePopupMenu(), scales=CreatePopupMenu();
    wchar_t label[64], target[1024];
    for (int i=1;i<=999;i++) {
        swprintf(label,64,L"COM%d",i);
        if (QueryDosDeviceW(label,target,1024))
            AppendMenuW(ports,MF_STRING|(reader && i==port?MF_CHECKED:0),PORT_BASE+i,label);
    }
    if (!GetMenuItemCount(ports)) AppendMenuW(ports,MF_GRAYED,0,L"No ports found");
    for (int i=1;i<=9;i++) {
        swprintf(label,64,L"%d x   %d x %d",i,WIDTH*i,HEIGHT*i);
        AppendMenuW(scales,MF_STRING,'0'+i,label);
    }
    AppendMenuW(root,MF_POPUP,(UINT_PTR)ports,L"Connect to ZT703S");
    AppendMenuW(root,reader?0:MF_GRAYED,DISCONNECT,L"Disconnect");
    AppendMenuW(root,live?0:MF_GRAYED,'S',L"Save PNG\tS");
    AppendMenuW(root,MF_SEPARATOR,0,NULL);
    AppendMenuW(root,MF_POPUP,(UINT_PTR)scales,L"Scale");
    AppendMenuW(root,fullscreen?MF_CHECKED:0,'F',L"Full screen\tF11");
    AppendMenuW(root,borderless?MF_CHECKED:0,'B',L"Borderless\tB");
    AppendMenuW(root,top?MF_CHECKED:0,'T',L"Always on top\tT");
    AppendMenuW(root,showFPS?MF_CHECKED:0,'H',L"Show FPS\tH");
    AppendMenuW(root,0,'Q',L"Quit\tQ");
    POINT p;
    GetCursorPos(&p);
    SetCursor(LoadCursorW(NULL,IDC_ARROW));
    int key=TrackPopupMenu(root,TPM_RETURNCMD|TPM_RIGHTBUTTON,p.x,p.y,0,window,NULL);
    DestroyMenu(root);
    if (key) action(key);
}

static LRESULT CALLBACK handle(HWND w,UINT msg,WPARAM wp,LPARAM lp) {
    switch (msg) {
    case FRAME:
        EnterCriticalSection(&lock);
        memcpy(pixels,nextPixels,sizeof pixels);
        LeaveCriticalSection(&lock);
        live=TRUE;
        if (!frames++) first=GetTickCount64();
        else if (GetTickCount64()>first) rate=(frames-1)*1000.0/(GetTickCount64()-first);
        InvalidateRect(w,NULL,FALSE);
        if (capturePort && frames==12) PostQuitMessage(savePNG()?0:4);
        return 0;
    case LOST:
        closePort();
        status=L"Port busy, disconnected or invalid frame. Press Enter to reconnect";
        if (capturePort) PostQuitMessage(3);
        return 0;
    case WM_KEYDOWN:
        if (!(lp&(1L<<30))) {
            if (wp==VK_RETURN) menu(); else action((int)wp);
        }
        return 0;
    case WM_CONTEXTMENU: menu();return 0;
    case WM_LBUTTONDBLCLK: action('F');return 0;
    case WM_LBUTTONDOWN:
        if (borderless && !fullscreen) SendMessageW(w,WM_NCLBUTTONDOWN,HTCAPTION,lp);
        return 0;
    case WM_MOUSEMOVE:
        hidden=FALSE;SetCursor(LoadCursorW(NULL,IDC_ARROW));SetTimer(w,1,1600,NULL);return 0;
    case WM_TIMER:
        if (wp==1) {
            KillTimer(w,1); hidden=TRUE;
            POINT p;GetCursorPos(&p);
            if (WindowFromPoint(p)==w) SetCursor(NULL);
        }
        if (wp==2 && capturePort) PostQuitMessage(5);
        return 0;
    case WM_SETCURSOR:
        if (hidden && LOWORD(lp)==HTCLIENT) {SetCursor(NULL);return TRUE;}
        break;
    case WM_PAINT: paint(w);return 0;
    case WM_DESTROY: PostQuitMessage(0);return 0;
    }
    return DefWindowProcW(w,msg,wp,lp);
}

int WINAPI wWinMain(HINSTANCE instance,HINSTANCE prev,PWSTR args,int show) {
    (void)prev;(void)args;
    int argc;
    wchar_t **argv=CommandLineToArgvW(GetCommandLineW(),&argc);
    if (!argv) return 1;
    if (argc>1) {
        if (argc!=4 || wcscmp(argv[1],L"--capture") || wcscmp(argv[3],L"--bridge-off")
            || wcsncmp(argv[2],L"COM",3) || wcslen(argv[2])>6
            || wcsspn(argv[2]+3,L"0123456789")!=wcslen(argv[2]+3)
            || !(capturePort=_wtoi(argv[2]+3))) return 2;
    }
    LocalFree(argv);
    SetProcessDPIAware();
    GdiplusStartupInput input={.GdiplusVersion=1};
    ULONG_PTR token;
    if (GdiplusStartup(&token,&input,NULL)!=Ok) return 1;
    InitializeCriticalSection(&lock);
    stop=CreateEventW(NULL,TRUE,FALSE,NULL);
    WNDCLASSW wc={.style=CS_DBLCLKS|CS_HREDRAW|CS_VREDRAW,.lpfnWndProc=handle,
        .hInstance=instance,.hCursor=LoadCursorW(NULL,IDC_ARROW),.lpszClassName=L"OpenOSCMirror"};
    if (!stop || !RegisterClassW(&wc)) return 1;
    RECT r={0,0,960,720};
    AdjustWindowRect(&r,WS_OVERLAPPEDWINDOW,FALSE);
    window=CreateWindowW(wc.lpszClassName,title,WS_OVERLAPPEDWINDOW,CW_USEDEFAULT,
        CW_USEDEFAULT,r.right-r.left,r.bottom-r.top,NULL,NULL,instance,NULL);
    if (!window) return 1;
    ShowWindow(window,show);
    if (capturePort) {
        port=capturePort;
        reader=CreateThread(NULL,0,stream,NULL,0,NULL);
        if (!reader) return 1;
        SetTimer(window,2,20000,NULL);
    }
    MSG m={0};
    while (GetMessageW(&m,NULL,0,0)>0) { TranslateMessage(&m);DispatchMessageW(&m); }
    closePort();
    CloseHandle(stop);
    DeleteCriticalSection(&lock);
    GdiplusShutdown(token);
    return (int)m.wParam;
}
