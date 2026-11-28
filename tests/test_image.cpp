#include "image.h"
#include <cassert>
#include <cstdio>
static void dump(const Image& im){ for(int y=0;y<im.h;++y){ for(int x=0;x<im.w;++x){ uint32_t c=im.get(x,y); putchar(!(c>>24)?'.':(c==0xFF000000?'#':'G')); } putchar('\n'); } }
int main(){
  GenParams p; p.length=4; p.thickness=1; p.gap=2; p.outline=1; p.dot=true;
  Image a; GenerateCrosshair(p,a); printf("%dx%d\n",a.w,a.h); dump(a);
  assert(a.w==1+2*(2+4+1) && a.w%2==1);
  int c=a.w/2; assert(a.get(c,c)==p.color);          // point au centre exact
  assert(a.get(c+1+2,c)==p.color && a.get(c+1,c)==0xFF000000); // branche droite après l'écart, contour
  // symétrie
  for(int y=0;y<a.h;++y) for(int x=0;x<a.w;++x) assert(a.get(x,y)==a.get(a.w-1-x,y) && a.get(x,y)==a.get(x,a.h-1-y));
  // alpha partiel + aller-retour BMP
  a.set(0,0,0x80FF0000); a.set(a.w-1,0,0x01020304);
  assert(ImageSave(L"build/t.bmp",a)); Image b; assert(ImageLoad(L"build/t.bmp",b));
  assert(b.w==a.w && b.h==a.h && b.px==a.px);
  // style T
  p.tstyle=true; p.dot=false; Image t; GenerateCrosshair(p,t); assert(t.w==a.w); assert(!(t.get(c,0+1+1)>>24)); dump(t);
  // redimensionnement centré
  Image r=a; ImageResizeCanvas(r,a.w+4,a.h+4); assert(r.get(c+2,c+2)==a.get(c,c));
  puts("OK");
}
