#include "recomp_input_wheel.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#define CHECK(x) do{if(!(x)){fprintf(stderr,"%s:%d failed %s\n",__FILE__,__LINE__,#x);exit(1);}}while(0)
static ri_raw_device wheel(uint16_t vendor,uint16_t product,const char *name){
 ri_raw_device d;memset(&d,0,sizeof d);d.vendor=vendor;d.product=product;d.axes=4;d.buttons=13;d.hats=1;
 snprintf(d.name,sizeof d.name,"%s",name);snprintf(d.guid,sizeof d.guid,"030000004f0400006eb6000000000000");return d;
}
static void recognition(void){
 ri_raw_device d=wheel(0x044f,0xb66e,"T300RS");CHECK(ri_is_wheel(&d));
 d=wheel(0x044f,0x0402,"HOTAS Warthog");CHECK(!ri_is_wheel(&d)); /* same maker, not a wheel */
 d=wheel(0x1234,0x5678,"Some RACING WHEEL");CHECK(ri_is_wheel(&d));
 d=wheel(0x1234,0x5678,"Plain name");CHECK(!ri_is_wheel(&d));d.reported_wheel=1;CHECK(ri_is_wheel(&d));
 const char *other[]={"Xbox Series Controller","Wheel Pedals","Racing Wheel Shifter","Wheel Mouse","Flight Stick",""};
 for(size_t i=0;i<sizeof other/sizeof other[0];i++){d=wheel(0x1234,0x5678,other[i]);CHECK(!ri_is_wheel(&d));}
 memset(d.name,'w',sizeof d.name);CHECK(!ri_is_wheel(&d));CHECK(!ri_is_wheel(NULL));
}
static void mapping(void){
 char out[640],tiny[20];
 ri_raw_device d=wheel(0x044f,0xb66e,"Thrustmaster, T300RS");CHECK(ri_wheel_mapping(&d,out,sizeof out));
 /* Steering, both pedals and the hat; the comma cannot split the name. */
 CHECK(!strncmp(out,"030000004f0400006eb6000000000000,Thrustmaster  T300RS,leftx:a0,",63));
 CHECK(strstr(out,"righttrigger:a2~,"));CHECK(strstr(out,"lefttrigger:a1~,"));CHECK(strstr(out,"+righty:a3~,"));
 CHECK(strstr(out,"dpleft:h0.8,"));CHECK(strstr(out,",a:b5,b:b4,"));CHECK(strstr(out,"leftshoulder:b0,rightshoulder:b1,"));
 CHECK(!ri_wheel_mapping(&d,tiny,sizeof tiny)&&!tiny[0]);CHECK(!ri_wheel_mapping(&d,out,0));
 /* Never name an input the device does not have. */
 d.axes=2;d.buttons=3;d.hats=0;CHECK(ri_wheel_mapping(&d,out,sizeof out));
 CHECK(!strstr(out,":a2")&&!strstr(out,":a3")&&!strstr(out,":h0"));
 for(int b=3;b<32;b++){char item[8];snprintf(item,sizeof item,":b%d,",b);CHECK(!strstr(out,item));}
 d.axes=0;CHECK(!ri_wheel_mapping(&d,out,sizeof out)&&!out[0]);
 /* Pedals that visibly rest at the low end rise when pressed. */
 d=wheel(0x1234,0x5678,"Generic Wheel");d.rest[1]=d.rest[2]=-32768;CHECK(ri_wheel_mapping(&d,out,sizeof out));
 CHECK(!strstr(out,"trigger:a1~")&&!strstr(out,"trigger:a2~")&&strstr(out,"trigger:a1,")&&strstr(out,"trigger:a2,"));
 d.rest[1]=d.rest[2]=32767;CHECK(ri_wheel_mapping(&d,out,sizeof out)&&strstr(out,"trigger:a1~,"));
 /* Moza pedals rise; the listed direction wins over a reading taken with a foot down. */
 d=wheel(0x346e,0x0004,"MOZA R5 Base");d.axes=8;d.rest[2]=32767;CHECK(ri_wheel_mapping(&d,out,sizeof out)&&strstr(out,"righttrigger:a2,"));
 /* Logitech pedal order depends on the backend. */
 d=wheel(0x046d,0xc24f,"G29");CHECK(ri_wheel_mapping(&d,out,sizeof out)&&strstr(out,"righttrigger:a1~,lefttrigger:a2~,"));
 d.backend=RI_RAW_EVDEV;CHECK(ri_wheel_mapping(&d,out,sizeof out)&&strstr(out,"righttrigger:a2~,lefttrigger:a3~,"));
 /* One shared axis for both pedals, centred at rest. */
 d=wheel(0x046d,0xc294,"Driving Force");d.axes=2;CHECK(ri_wheel_mapping(&d,out,sizeof out)&&strstr(out,"righttrigger:-a1,lefttrigger:+a1,"));
 d=wheel(1,2,"Xbox Series Controller");CHECK(!ri_wheel_mapping(&d,out,sizeof out));
 /* Thrustmaster modes without steering axes: say why instead of mapping. */
 const uint16_t blind[]={0xb66d,0xb65d};
 for(int i=0;i<2;i++){d=wheel(0x044f,blind[i],"Controller");CHECK(ri_is_wheel(&d)&&ri_wheel_advice(&d)&&!ri_wheel_mapping(&d,out,sizeof out));}
 d=wheel(0x044f,0xb66e,"T300RS");CHECK(!ri_wheel_advice(&d)&&!ri_wheel_advice(NULL));
 d=wheel(1,2,"Wheel");d.guid[0]=0;CHECK(!ri_wheel_mapping(&d,out,sizeof out));
}
static void pedals(void){
 ri_pedal_gate g;memset(&g,0,sizeof g);
 CHECK(!ri_pedal_value(&g,5,16383)&&!ri_pedal_value(&g,5,16383));     /* not reported yet */
 CHECK(!ri_pedal_value(&g,5,0)&&!ri_pedal_value(&g,5,16383));         /* released, then silent */
 CHECK(ri_pedal_value(&g,5,9000)==9000&&ri_pedal_value(&g,5,16383)==16383); /* a real half press */
 CHECK(ri_pedal_value(&g,4,32767)==32767);                              /* held at startup */
 CHECK(!ri_pedal_value(&g,3,16384)&&ri_pedal_value(&g,3,20000)==20000);
 CHECK(ri_pedal_value(&g,6,16383)==16383);CHECK(ri_pedal_value(NULL,5,16383)==16383);
}
int main(void){recognition();mapping();pedals();puts("wheel recognition, mapping and pedal fixtures passed");return 0;}
