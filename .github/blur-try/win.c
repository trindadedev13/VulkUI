#include <windows.h>
#include <dwmapi.h>
#include <stdio.h>
#include <math.h>
typedef struct{int s;DWORD f,c,a;}Accent; typedef struct{DWORD k;void*d;SIZE_T n;}Attr;
typedef BOOL(WINAPI*Set)(HWND,const Attr*);
#define W 220
#define H 160
static DWORD px[W*H];
static LRESULT CALLBACK stripes(HWND w,UINT m,WPARAM a,LPARAM b){
 if(m==WM_PAINT){PAINTSTRUCT p;HDC d=BeginPaint(w,&p);for(int i=0;i<60;i++){RECT r={0,i*16,2000,i*16+8};HBRUSH h=CreateSolidBrush(i%2?RGB(255,32,32):RGB(32,64,255));FillRect(d,&r,h);DeleteObject(h);}EndPaint(w,&p);return 0;}
 return DefWindowProcW(w,m,a,b);}
static void paint(HWND w){BITMAPINFO i={{sizeof(BITMAPINFOHEADER),W,-H,1,32,BI_RGB}};HDC d=GetDC(w);StretchDIBits(d,0,0,W,H,0,0,W,H,px,&i,DIB_RGB_COLORS,SRCCOPY);ReleaseDC(w,d);}
#include <initguid.h>
#include <roapi.h>
#include <winstring.h>
DEFINE_GUID(IID_4,0x52BB3002,0x919B,0x4D6B,0x9B,0x78,0x8D,0xD6,0x6F,0xF4,0xB9,0x3B);
static void advanced(void){HMODULE m=LoadLibraryW(L"combase.dll");
 HRESULT(WINAPI*init)(int)=(void*)GetProcAddress(m,"RoInitialize");HRESULT(WINAPI*act)(HSTRING,IInspectable**)=(void*)GetProcAddress(m,"RoActivateInstance");
 HRESULT(WINAPI*str)(const wchar_t*,UINT32,HSTRING*)=(void*)GetProcAddress(m,"WindowsCreateString");
 const wchar_t*n=L"Windows.UI.ViewManagement.UISettings";HSTRING h;IInspectable*o=0;void**q=0;boolean b=9;
 HRESULT a=init(1);str(n,(UINT32)wcslen(n),&h);HRESULT c=act(h,&o);HRESULT d=o?o->lpVtbl->QueryInterface(o,&IID_4,(void**)&q):-1;
 HRESULT e=-1;if(q)e=((HRESULT(WINAPI*)(void*,boolean*))((void**)*q)[6])(q,&b);
 printf("advanced %lx %lx %lx %lx = %d\n",a,c,d,e,b);}
int main(void){ advanced(); setvbuf(stdout,0,_IONBF,0); SetProcessDPIAware();
 DWORD on=9,n=4;LONG e=RegGetValueW(HKEY_CURRENT_USER,L"Software\\Microsoft\\Windows\\CurrentVersion\\Themes\\Personalize",L"EnableTransparency",RRF_RT_REG_DWORD,0,&on,&n);printf("transparency %ld %lu\n",e,on);
 for(int y=0;y<H;y++)for(int x=0;x<W;x++){double r=28,cx=x<r?r-x-.5:x>=W-r?x+.5-(W-r):0,cy=y<r?r-y-.5:y>=H-r?y+.5-(H-r):0;px[y*W+x]=cx>0&&cy>0&&hypot(cx,cy)>r?0:0x4c4c4c4c;}
 WNDCLASSW c={0};c.lpfnWndProc=stripes;c.lpszClassName=L"s";c.hbrBackground=GetStockObject(WHITE_BRUSH);RegisterClassW(&c);
 WNDCLASSW g={0};g.lpfnWndProc=DefWindowProcW;g.lpszClassName=L"g";RegisterClassW(&g);
 HWND back=CreateWindowExW(0,L"s",L"back",WS_POPUP|WS_VISIBLE,40,40,1000,600,0,0,0,0);UpdateWindow(back);
 Set set=(Set)(void*)GetProcAddress(GetModuleHandleW(L"user32"),"SetWindowCompositionAttribute");
 HWND w[8];
 for(int i=0;i<8;i++){ w[i]=CreateWindowExW(WS_EX_TOPMOST|WS_EX_APPWINDOW,L"g",L"v",WS_POPUP|WS_CLIPSIBLINGS|WS_CLIPCHILDREN,70+(i%4)*240,80+(i/4)*200,W,H,0,0,0,0);
  if(i!=4){DWM_BLURBEHIND b={0};b.dwFlags=DWM_BB_ENABLE|DWM_BB_BLURREGION;b.hRgnBlur=CreateRectRgn(0,0,-1,-1);b.fEnable=TRUE;DwmEnableBlurBehindWindow(w[i],&b);}
  ShowWindow(w[i],SW_SHOWNA);
  Accent a={i==7?0:i==3?4:3,0,i==3?0x01ffffff:0,0};Attr t={19,&a,sizeof a};BOOL ok=TRUE;if(i!=5&&i!=7)ok=set(w[i],&t);
  if(i==0)SetWindowRgn(w[i],CreateRoundRectRgn(0,0,W+1,H+1,56,56),TRUE);
  if(i==6){SetWindowRgn(w[i],CreateRoundRectRgn(0,0,W+1,H+1,56,56),TRUE);DWM_BLURBEHIND b={0};b.dwFlags=DWM_BB_ENABLE|DWM_BB_BLURREGION;b.hRgnBlur=CreateRoundRectRgn(0,0,W+1,H+1,56,56);b.fEnable=TRUE;DwmEnableBlurBehindWindow(w[i],&b);}
  int round=2,kind=3;HRESULT h1=0,h2=0;if(i==1||i==3||i==4||i==5)h1=DwmSetWindowAttribute(w[i],33,&round,4);
  if(i==5){MARGINS m={-1,-1,-1,-1};DwmExtendFrameIntoClientArea(w[i],&m);h2=DwmSetWindowAttribute(w[i],38,&kind,4);}
  printf("%d ok %d %lx %lx\n",i,ok,h1,h2);}
 SetForegroundWindow(back);
 for(int t=0;t<400;t++){MSG m;while(PeekMessageW(&m,0,0,0,PM_REMOVE)){DispatchMessageW(&m);}for(int i=0;i<8;i++)paint(w[i]);if(t==40)puts("ready");Sleep(50);}
 return 0;}
