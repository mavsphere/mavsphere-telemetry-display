#pragma once
#include <stdint.h>
#define TFT_BLACK 0
extern uint16_t fb[240*240];
struct TFT_eSPI{int x,y,w,h;
 void init(){} void setRotation(int){} void fillScreen(int){} void startWrite(){} void endWrite(){}
 void setAddrWindow(int a,int b,int c,int d){x=a;y=b;w=c;h=d;}
 // -DDISPLAY_S032: the 240x240 screens sit 40 pixels in from the panel's left edge.
#ifdef DISPLAY_S032
 static const int OFF=40;
#else
 static const int OFF=0;
#endif
 void pushColors(uint16_t*p,uint32_t,bool){for(int j=0;j<h;j++)for(int i=0;i<w;i++,p++){int px=x+i-OFF; if(px>=0&&px<240)fb[(y+j)*240+px]=*p;}}};
