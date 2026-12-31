// Liquid Glass. The DWM material sits behind the chrome only. Curved
// controls refract the app's own tint field. No screen pixels are sampled.
static int glass,glassVisible,acrylic,frameHeight=-1,frameDark=-1,frameMode=-1;
static POINT gleam={-10000,-10000};
static HMENU options;
static int allowAcrylic(void){
 DWORD value=1,size=sizeof(value);
 RegGetValueW(HKEY_CURRENT_USER,L"Software\\Microsoft\\Windows\\CurrentVersion\\Themes\\Personalize",
              L"EnableTransparency",RRF_RT_REG_DWORD,NULL,&value,&size);
 BOOL enabled=FALSE;
 return value&&SUCCEEDED(DwmIsCompositionEnabled(&enabled))&&enabled;
}
static void syncGlass(int force){
 if(!win||!topInset)return;
 int height=topInset-D(16);
 if(!force&&frameHeight==height&&frameDark==dark&&frameMode==glass)return;
 frameHeight=height;frameDark=dark;frameMode=glass;
 HIGHCONTRASTW hc={sizeof(hc)};
 SystemParametersInfoW(SPI_GETHIGHCONTRAST,sizeof(hc),&hc,0);
 glassVisible=glass&&!(hc.dwFlags&HCF_HIGHCONTRASTON);
 BOOL night=dark;
 DwmSetWindowAttribute(win,DWMWA_USE_IMMERSIVE_DARK_MODE,&night,sizeof(night));
 enum DWM_SYSTEMBACKDROP_TYPE type=glassVisible&&allowAcrylic()?DWMSBT_TRANSIENTWINDOW:DWMSBT_AUTO;
 HRESULT hr=DwmSetWindowAttribute(win,DWMWA_SYSTEMBACKDROP_TYPE,&type,sizeof(type));
 acrylic=SUCCEEDED(hr)&&type==DWMSBT_TRANSIENTWINDOW;
 MARGINS margins={0,0,height,D(36)},none={0};
 if(acrylic&&FAILED(DwmExtendFrameIntoClientArea(win,&margins))){
  acrylic=0;type=DWMSBT_AUTO;
  DwmSetWindowAttribute(win,DWMWA_SYSTEMBACKDROP_TYPE,&type,sizeof(type));
 }
 if(!acrylic)DwmExtendFrameIntoClientArea(win,&none);
 COLORREF caption=acrylic?DWMWA_COLOR_DEFAULT:bar(),text=ink();
 DwmSetWindowAttribute(win,DWMWA_CAPTION_COLOR,&caption,4);
 DwmSetWindowAttribute(win,DWMWA_TEXT_COLOR,&text,4);
 RedrawWindow(win,NULL,NULL,RDW_INVALIDATE|RDW_ALLCHILDREN);
}

typedef struct { HDC dc; HBITMAP bitmap; HGDIOBJ old; DWORD *bits; int w,h; } Plane;
static int planeNew(Plane *p,HDC dst,int w,int h){
 BITMAPINFO info={0};info.bmiHeader=(BITMAPINFOHEADER){sizeof(BITMAPINFOHEADER),w,-h,1,32,BI_RGB};
 p->w=w;p->h=h;p->dc=CreateCompatibleDC(dst);
 if(!p->dc)return 0;
 p->bitmap=CreateDIBSection(dst,&info,DIB_RGB_COLORS,(void**)&p->bits,NULL,0);
 if(!p->bitmap){DeleteDC(p->dc);return 0;}
 p->old=SelectObject(p->dc,p->bitmap);return 1;
}
static void planeFree(Plane *p){
 SelectObject(p->dc,p->old);DeleteObject(p->bitmap);DeleteDC(p->dc);
}
static double unit(double a){return a<0?0:a>1?1:a;}
static DWORD mixLight(DWORD c,DWORD target,double f){
 return blend(c,target,(int)(unit(f)*255+.5));
}
static DWORD reverseRB(DWORD color){return RGB(GetBValue(color),GetGValue(color),GetRValue(color));}
static DWORD premultiply(DWORD c,int a){
 if(!acrylic)a=255;
 return ((DWORD)a<<24)|RGB((GetBValue(c)*a+127)/255,(GetGValue(c)*a+127)/255,(GetRValue(c)*a+127)/255);
}
// A continuous, low-frequency color field shared by parent and child windows.
static DWORD sky(double x,double y,int footer){
 double u=x*.0032+y*.0023,v=y/(double)frameHeight;
 u-=floor(u);
 double pool=4*u*(1-u);
 double light=unit(.83-v*.64);
 DWORD base=dark?RGB(17,27,55):RGB(239,245,255);
 DWORD blue=dark?RGB(30,91,155):RGB(134,197,255);
 DWORD violet=dark?RGB(62,43,113):RGB(192,177,255);
 DWORD c=mixLight(base,blue,pool*(footer?.16:.25+.52*v));
 c=mixLight(c,violet,(1-pool)*(footer?.16:.53));
 return mixLight(c,dark?RGB(102,185,241):RGB(255,255,255),light*(dark?.11:.63));
}
// Recombine antialiased GDI text and symbols with their new substrate.
static DWORD overlayInk(DWORD raw,DWORD base,DWORD tintColor,int alpha){
 if(raw==base)return premultiply(tintColor,alpha);
 int r=(int)GetRValue(raw)-GetRValue(base),g=(int)GetGValue(raw)-GetGValue(base),b=(int)GetBValue(raw)-GetBValue(base);
 int a=min(255,max(abs(r),max(abs(g),abs(b)))*3);
 DWORD edge=blend(tintColor,base,a);
 int red=min(255,max(0,GetRValue(edge)+r)),green=min(255,max(0,GetGValue(edge)+g)),blue=min(255,max(0,GetBValue(edge)+b));
 return premultiply(RGB(red,green,blue),alpha+(255-alpha)*a/255);
}
static void glassBars(Plane *p,int x0,int y0,int height){
 GdiFlush();
 int tabs=topInset-D(62),bottom=height-D(36);
 for(int j=0;j<p->h;j++){
  int y=y0+j,footer=y>=bottom;
  if(y>=frameHeight&&!footer)continue;
  DWORD old=footer||y<tabs?bar():rail();
  for(int i=0;i<p->w;i++){
   DWORD *px=&p->bits[j*p->w+i];
   DWORD c=sky(x0+i,footer?y-bottom:y,footer);
   if(y==bottom||y==frameHeight-1||y==tabs){
    *px=premultiply(mixLight(c,dark?RGB(209,234,255):RGB(73,105,181),y==tabs?.09:.21),190);
   }else *px=overlayInk(reverseRB(*px),old,c,footer?195:dark?135:145);
  }
 }
}
typedef struct {
 int width,height,offset,selected,hover,pressed,mode;
 DWORD base;
 int dialogHeight;
 POINT pointer;
 int opaque;
} Lens;
static DWORD lensSky(double x,double y,int height){
 if(!height)return sky(x,y,0);
 DWORD c=sky(x,y*frameHeight/height,0);
 return mixLight(c,bar(),dark?.28:.22);
}
// Rounded rectangle signed distance and its outward normal. A circular
// cross-section at the rim bends samples toward the centre of the lens.
static void glassLens(Plane *p,Lens lens,POINT at){
 GdiFlush();
 double halfW=lens.width*.5,halfH=lens.height*.5;
 double pad=lens.mode==1?D(3):lens.mode==4?D(2):D(4);
 double radius=min(halfH-pad,halfW-pad);
 if(lens.mode==2)radius=min(radius,D(12));
 if(lens.mode==4)radius=min(radius,D(9));
 double bx=halfW-(lens.mode==1?0:pad)-radius,by=halfH-pad-radius;
 double scale=dpi/96.;
 for(int j=0;j<p->h;j++)for(int i=0;i<p->w;i++){
  int x=i+at.x,y=j+at.y;
  DWORD *px=&p->bits[j*p->w+i];
  DWORD c=lensSky(x,y,lens.dialogHeight);
  int opacity=lens.dialogHeight?189:dark?135:145;
  if(lens.mode){
   double dx=i+.5+lens.offset-halfW,dy=j+.5-halfH;
   double qx=fabs(dx)-bx,qy=fabs(dy)-by;
   double ox=max(qx,0.),oy=max(qy,0.);
   double len=sqrt(ox*ox+oy*oy);
   double dist=radius-len-min(max(qx,qy),0.);
   if(dist>-.5){
    double nx=(len>0?ox/len:qx>qy?1:0)*(dx<0?-1:1);
    double ny=(len>0?oy/len:qx>qy?0:1)*(dy<0?-1:1);
    double rim=unit(1-dist/(6.3*scale)),slope=rim*rim;
    double bend=slope*scale*31;
    double vertical=unit(.5+dy/(2*halfH));
    double bright=unit(-nx*.58-ny*.82),counter=unit(nx*.64+ny*.77);
    double shine=bright*bright+.78*counter*counter;
    POINT light=lens.dialogHeight?lens.pointer:gleam;
    double hx=(x-light.x)/(scale*53),hy=(y-light.y)/(scale*41);
    double spot=lens.hover?1/(1+hx*hx+hy*hy):0;
    DWORD core=lensSky(x-bend*nx,y-bend*ny,lens.dialogHeight);
    if(lens.selected){
     core=mixLight(RGB(34,112,217),RGB(15,54,143),vertical);
     core=mixLight(core,RGB(0,184,225),unit(.36-dx/(2*halfW))*.44);
    }else{
     core=mixLight(core,dark?RGB(32,55,94):RGB(255,255,255),dark?.58:.54);
    }
    core=mixLight(core,RGB(5,22,78),slope*.30+(lens.pressed?.18:0));
    core=mixLight(core,RGB(133,225,255),slope*counter*.38);
    double gloss=unit(.42-vertical)*.25+spot*(lens.selected?.19:.24);
    double edge=unit(1.45-dist/scale);
    gloss+=slope*(.045+shine*.14)+edge*(.13+.72*shine+.4*spot);
    core=mixLight(core,RGB(246,253,255),gloss);
    double coverage=unit(dist+.5);
    c=mixLight(c,core,coverage);
    int inner=lens.selected?239:lens.dialogHeight?222:(dark?190:202);
    opacity+=(int)((inner-opacity+(255-inner)*edge)*coverage);
   }else if(dist>-3*scale){
    double shadow=unit(1+dist/(3*scale))*unit(.52+dy/(2*halfH));
    c=mixLight(c,RGB(3,20,63),shadow*(dark?.5:.28));
   }
  }
  *px=overlayInk(reverseRB(*px),lens.base,c,lens.opaque?255:opacity);
 }
}

