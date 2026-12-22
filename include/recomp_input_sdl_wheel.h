#ifndef RECOMP_INPUT_SDL_WHEEL_H
#define RECOMP_INPUT_SDL_WHEEL_H
/* Header-only SDL2/SDL3 adapter for recomp_input_wheel.h. Include it after the
 * host's own SDL header; the core library itself still has no SDL dependency.
 *
 * Call ri_sdl_map_wheels() before enumerating controllers and again when a
 * joystick is added. Wheels then appear as standard controllers everywhere SDL
 * reports them. A mapping from SDL or the player always wins. SDL's controller
 * subsystem must be initialized; call from the thread that pumps events. */
#include "recomp_input_wheel.h"
#include <stdio.h>
#include <string.h>
#if defined(__GNUC__) || defined(__clang__)
#define RI_SDL_UNUSED __attribute__((unused))
#else
#define RI_SDL_UNUSED
#endif
#if defined(_WIN32)
#define RI_SDL_RAW_BACKEND RI_RAW_DIRECTINPUT
#elif defined(__linux__)
#define RI_SDL_RAW_BACKEND RI_RAW_EVDEV
#else
#define RI_SDL_RAW_BACKEND RI_RAW_OTHER
#endif
#if SDL_MAJOR_VERSION >= 3
typedef SDL_Gamepad ri_sdl_controller;
#else
typedef SDL_GameController ri_sdl_controller;
#endif

static RI_SDL_UNUSED void ri_sdl_describe(ri_raw_device *raw,SDL_Joystick *joystick){
#if SDL_MAJOR_VERSION >= 3
 const int axes=SDL_GetNumJoystickAxes(joystick),buttons=SDL_GetNumJoystickButtons(joystick),
  hats=SDL_GetNumJoystickHats(joystick);
 SDL_UpdateJoysticks();
#else
 const int axes=SDL_JoystickNumAxes(joystick),buttons=SDL_JoystickNumButtons(joystick),
  hats=SDL_JoystickNumHats(joystick);
 SDL_JoystickUpdate();
#endif
 raw->axes=axes>0?(unsigned)axes:0;raw->buttons=buttons>0?(unsigned)buttons:0;raw->hats=hats>0?(unsigned)hats:0;
 for(unsigned a=0;a<raw->axes&&a<RI_RAW_MAX_AXES;a++){
#if SDL_MAJOR_VERSION >= 3
  raw->rest[a]=SDL_GetJoystickAxis(joystick,(int)a);
#else
  raw->rest[a]=SDL_JoystickGetAxis(joystick,(int)a);
#endif
 }
}

/* Advice for a connected wheel that cannot be used yet, or NULL. Filled in by
 * ri_sdl_map_wheels() in the same source file. */
static RI_SDL_UNUSED const char **ri_sdl_advice_slot(void){static const char *advice;return &advice;}
static RI_SDL_UNUSED const char *ri_sdl_wheel_advice(void){return *ri_sdl_advice_slot();}

/* Returns how many wheels were newly mapped by this call. */
static RI_SDL_UNUSED int ri_sdl_map_wheels(void){
 /* A wheel that cannot be mapped stays unmapped; do not reopen it each poll. */
 static struct {char guid[40];long long id;} rejected[8];
 static unsigned reject_next;
 int mapped=0;*ri_sdl_advice_slot()=NULL;
#if SDL_MAJOR_VERSION >= 3
 int count=0;SDL_JoystickID *ids=SDL_GetJoysticks(&count);
#else
 const int count=SDL_NumJoysticks();
#endif
 for(int i=0;i<count;i++){
  ri_raw_device raw;memset(&raw,0,sizeof raw);raw.backend=RI_SDL_RAW_BACKEND;
#if SDL_MAJOR_VERSION >= 3
  const long long id=(long long)ids[i];
  if(SDL_IsGamepad(ids[i]))continue;
  const char *name=SDL_GetJoystickNameForID(ids[i]);
  raw.vendor=SDL_GetJoystickVendorForID(ids[i]);raw.product=SDL_GetJoystickProductForID(ids[i]);
  raw.reported_wheel=SDL_GetJoystickTypeForID(ids[i])==SDL_JOYSTICK_TYPE_WHEEL;
  SDL_GUIDToString(SDL_GetJoystickGUIDForID(ids[i]),raw.guid,(int)sizeof raw.guid);
#else
  const long long id=(long long)SDL_JoystickGetDeviceInstanceID(i);
  if(SDL_IsGameController(i))continue;
  const char *name=SDL_JoystickNameForIndex(i);
  raw.vendor=SDL_JoystickGetDeviceVendor(i);raw.product=SDL_JoystickGetDeviceProduct(i);
  raw.reported_wheel=SDL_JoystickGetDeviceType(i)==SDL_JOYSTICK_TYPE_WHEEL;
  SDL_JoystickGetGUIDString(SDL_JoystickGetDeviceGUID(i),raw.guid,(int)sizeof raw.guid);
#endif
  snprintf(raw.name,sizeof raw.name,"%s",name?name:"");
  if(!ri_is_wheel(&raw))continue;
  const char *advice=ri_wheel_advice(&raw);
  if(advice)*ri_sdl_advice_slot()=advice;
  int skip=0;
  for(unsigned r=0;r<8;r++)if(rejected[r].guid[0]&&rejected[r].id==id&&!strcmp(rejected[r].guid,raw.guid))skip=1;
  if(skip)continue;
  char mapping[640];int ok=0;
#if SDL_MAJOR_VERSION >= 3
  SDL_Joystick *joystick=SDL_OpenJoystick(ids[i]);
  if(joystick){
   ri_sdl_describe(&raw,joystick);
   ok=ri_wheel_mapping(&raw,mapping,sizeof mapping)&&SDL_AddGamepadMapping(mapping)>=0&&SDL_IsGamepad(ids[i]);
   SDL_CloseJoystick(joystick);
  }
#else
  SDL_Joystick *joystick=SDL_JoystickOpen(i);
  if(joystick){
   ri_sdl_describe(&raw,joystick);
   ok=ri_wheel_mapping(&raw,mapping,sizeof mapping)&&SDL_GameControllerAddMapping(mapping)>=0&&SDL_IsGameController(i);
   SDL_JoystickClose(joystick);
  }
#endif
  if(ok)mapped++;
  else{
   snprintf(rejected[reject_next].guid,sizeof rejected[0].guid,"%s",raw.guid);
   rejected[reject_next].id=id;reject_next=(reject_next+1)%8;
  }
  fprintf(stderr,"[input] racing wheel \"%s\" %04x:%04x axes=%u buttons=%u hats=%u %s%s\n",
   raw.name,raw.vendor,raw.product,raw.axes,raw.buttons,raw.hats,ok?"mapped":advice?"not usable yet: ":"could not be mapped",advice?advice:"");
 }
#if SDL_MAJOR_VERSION >= 3
 SDL_free(ids);
#endif
 return mapped;
}

/* Also true for wheels SDL itself maps, such as XInput wheels. */
static RI_SDL_UNUSED int ri_sdl_controller_is_wheel(ri_sdl_controller *controller){
 if(!controller)return 0;
 ri_raw_device raw;memset(&raw,0,sizeof raw);
#if SDL_MAJOR_VERSION >= 3
 SDL_Joystick *joystick=SDL_GetGamepadJoystick(controller);const char *name=SDL_GetGamepadName(controller);
 raw.vendor=SDL_GetGamepadVendor(controller);raw.product=SDL_GetGamepadProduct(controller);
 raw.reported_wheel=joystick&&SDL_GetJoystickType(joystick)==SDL_JOYSTICK_TYPE_WHEEL;
#else
 SDL_Joystick *joystick=SDL_GameControllerGetJoystick(controller);const char *name=SDL_GameControllerName(controller);
 raw.vendor=SDL_GameControllerGetVendor(controller);raw.product=SDL_GameControllerGetProduct(controller);
 raw.reported_wheel=joystick&&SDL_JoystickGetType(joystick)==SDL_JOYSTICK_TYPE_WHEEL;
#endif
 snprintf(raw.name,sizeof raw.name,"%s",name?name:"");
 return ri_is_wheel(&raw);
}

/* Read a standard axis. Pass a gate for a wheel, or NULL for any other device. */
static RI_SDL_UNUSED int16_t ri_sdl_controller_axis(ri_sdl_controller *controller,int axis,ri_pedal_gate *gate){
#if SDL_MAJOR_VERSION >= 3
 const int16_t value=SDL_GetGamepadAxis(controller,(SDL_GamepadAxis)axis);
 const int pedal=axis==(int)SDL_GAMEPAD_AXIS_LEFT_TRIGGER||axis==(int)SDL_GAMEPAD_AXIS_RIGHT_TRIGGER||
  axis==(int)SDL_GAMEPAD_AXIS_RIGHTY; /* clutch */
#else
 const int16_t value=SDL_GameControllerGetAxis(controller,(SDL_GameControllerAxis)axis);
 const int pedal=axis==(int)SDL_CONTROLLER_AXIS_TRIGGERLEFT||axis==(int)SDL_CONTROLLER_AXIS_TRIGGERRIGHT||
  axis==(int)SDL_CONTROLLER_AXIS_RIGHTY; /* clutch */
#endif
 return gate&&pedal?ri_pedal_value(gate,(unsigned)axis,value):value;
}
#endif
