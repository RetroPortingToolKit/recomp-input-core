/* Raw racing wheel description to standard controller mapping. */
#include "recomp_input_wheel.h"
#include <ctype.h>
#include <stdarg.h>
#include <stdio.h>
#include <string.h>

/* Axis numbers per backend; -1 means the wheel has none. Buttons are a mapping
 * fragment. Sources for each row are listed in docs/WHEELS.md. */
typedef struct {signed char steer,throttle,brake,clutch;} wheel_axes;
typedef struct {
 uint16_t vendor,product;
 wheel_axes directinput,other;
 int rising;               /* pedals rest at the low end */
 const char *buttons;
} wheel_layout;
#include "wheel_layouts.inc"

static int contains(const char *text,const char *word){
 const size_t n=strlen(word);
 for(;*text;text++){
  size_t i=0;while(i<n&&text[i]&&tolower((unsigned char)text[i])==word[i])i++;
  if(i==n)return 1;
 }
 return 0;
}
static const wheel_layout *find_layout(uint16_t vendor,uint16_t product){
 for(size_t i=0;i<sizeof layouts/sizeof layouts[0];i++)
  if(layouts[i].vendor==vendor&&layouts[i].product==product)return &layouts[i];
 return NULL;
}
const char *ri_wheel_advice(const ri_raw_device *d){
 /* Modes in which the steering and pedals are not visible as axes. */
 if(!d||d->vendor!=0x044f)return NULL;
 if(d->product==0xb66d)return "Set the PS3/PS4 switch on the wheel base to PS3, then reconnect it.";
 if(d->product==0xb65d)return "Install the Thrustmaster driver, then reconnect the wheel.";
 return NULL;
}
int ri_is_wheel(const ri_raw_device *d){
 if(!d||!memchr(d->name,0,sizeof d->name))return 0;
 if(ri_wheel_advice(d))return 1;
 if((d->product&&find_layout(d->vendor,d->product))||d->reported_wheel)return 1;
 /* Separate USB accessories carry the wheel maker's name but cannot steer. */
 if(contains(d->name,"pedal")||contains(d->name,"shifter")||contains(d->name,"handbrake")||
    contains(d->name,"mouse")||contains(d->name,"keyboard"))return 0;
 return contains(d->name,"wheel")||contains(d->name,"driving force");
}
static int append(char *out,size_t cap,size_t *used,const char *format,...){
 va_list args;va_start(args,format);
 const int n=vsnprintf(out+*used,cap-*used,format,args);va_end(args);
 if(n<0||(size_t)n>=cap-*used)return 0;
 *used+=(size_t)n;return 1;
}
static int pedal(const ri_raw_device *d,int axis,int rising,const char *name,char *out,size_t cap,size_t *used){
 if(axis<0||(unsigned)axis>=d->axes)return 1;
 return append(out,cap,used,"%s:a%d%s,",name,axis,rising?"":"~");
}
/* Unlisted wheels: pedals normally rest at the high end, unless this one is
 * plainly at the low end. Centre says nothing (not yet reported). */
static int rests_low(const ri_raw_device *d,int axis){
 return axis>=0&&(unsigned)axis<d->axes&&axis<RI_RAW_MAX_AXES&&d->rest[axis]<=-20000;
}
int ri_wheel_mapping(const ri_raw_device *d,char *out,size_t cap){
 if(!out||!cap)return 0;
 out[0]=0;
 if(!ri_is_wheel(d)||ri_wheel_advice(d)||!d->axes||!d->guid[0]||!memchr(d->guid,0,sizeof d->guid))return 0;
 const wheel_layout *exact=d->product?find_layout(d->vendor,d->product):NULL,*w=exact;
 if(!w)w=find_layout(d->vendor,0);
 if(!w)w=&generic;
 const wheel_axes axes=d->backend==RI_RAW_DIRECTINPUT?w->directinput:w->other;
 if((unsigned)axes.steer>=d->axes)return 0;
 char name[64];size_t n=0;
 for(;d->name[n];n++)name[n]=(d->name[n]==','||(unsigned char)d->name[n]<32)?' ':d->name[n];
 name[n]=0;
 size_t used=0;
 int ok=append(out,cap,&used,"%s,%s,leftx:a%d,",d->guid,n?name:"Racing Wheel",axes.steer);
 if(ok&&axes.throttle==axes.brake&&(unsigned)axes.throttle<d->axes)
  ok=append(out,cap,&used,"righttrigger:-a%d,lefttrigger:+a%d,",axes.throttle,axes.brake);
 else if(ok){
  const int low[3]={exact?w->rising:rests_low(d,axes.throttle),
   exact?w->rising:rests_low(d,axes.brake),exact?w->rising:rests_low(d,axes.clutch)};
  ok=pedal(d,axes.throttle,low[0],"righttrigger",out,cap,&used)&&
   pedal(d,axes.brake,low[1],"lefttrigger",out,cap,&used)&&
   pedal(d,axes.clutch,low[2],"+righty",out,cap,&used);
 }
 if(ok&&d->hats)ok=append(out,cap,&used,"dpup:h0.1,dpright:h0.2,dpdown:h0.4,dpleft:h0.8,");
 /* Leave out buttons the device does not have. */
 const char *entry=w->buttons;
 while(ok&&*entry){
  const char *end=strchr(entry,',');const size_t length=end?(size_t)(end-entry):strlen(entry);
  const char *number=strstr(entry,":b");unsigned button=0;
  if(number&&number<entry+length&&sscanf(number+2,"%u",&button)==1&&button<d->buttons)
   ok=append(out,cap,&used,"%.*s,",(int)length,entry);
  if(!end)break;
  entry=end+1;
 }
 if(!ok){out[0]=0;return 0;}
 return 1;
}
int16_t ri_pedal_value(ri_pedal_gate *g,unsigned axis,int16_t value){
 if(!g||axis>=RI_GATE_AXES)return value;
 const uint8_t bit=(uint8_t)(1u<<axis);
 /* Released, or exactly mid travel, is what a silent pedal looks like. SDL can
  * show both in turn while opening a device. */
 if(value&&(value<16380||value>16387))g->moved|=bit;
 return g->moved&bit?value:0;
}
