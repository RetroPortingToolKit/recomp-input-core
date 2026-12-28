/* Transcribed from docs/WHEELS.md; keep the two together. */
#define BUTTONS_THRUSTMASTER "a:b5,b:b4,x:b3,y:b2,leftshoulder:b0,rightshoulder:b1,back:b6,start:b7,"\
 "paddle1:b8,paddle2:b9,leftstick:b10,rightstick:b11,guide:b12"
#define BUTTONS_LOGITECH_PS "a:b0,b:b2,x:b1,y:b3,leftshoulder:b5,rightshoulder:b4,back:b8,start:b9,"\
 "paddle1:b6,paddle2:b7,rightstick:b10,leftstick:b11"
#define BUTTONS_LOGITECH_XBOX "a:b0,b:b1,x:b2,y:b3,leftshoulder:b5,rightshoulder:b4,back:b6,start:b7,"\
 "rightstick:b8,leftstick:b9,guide:b10"
#define BUTTONS_UNKNOWN_RIM "a:b0,b:b1,x:b2,y:b3,leftshoulder:b5,rightshoulder:b4,back:b6,start:b7,"\
 "paddle1:b8,paddle2:b9,paddle3:b10,paddle4:b11,misc1:b12"
/* {steer, throttle, brake, clutch}. The same throttle and brake axis means
 * combined pedals. Product zero covers a maker's other wheels. */
static const wheel_layout layouts[]={
 /* vendor, product, DirectInput, other backends, pedals rise when pressed, buttons */
 {0x044f,0xb66e,{0,2,1,3},{0,2,1,3},0,BUTTONS_THRUSTMASTER},   /* T300RS, PS3 mode */
 {0x044f,0xb66f,{0,2,1,3},{0,2,1,3},0,BUTTONS_THRUSTMASTER},   /* T300RS, PS3 advanced */
 {0x044f,0xb677,{0,2,1,3},{0,2,1,3},0,BUTTONS_THRUSTMASTER},   /* T150 */
 {0x044f,0xb67f,{0,2,1,3},{0,2,1,3},0,BUTTONS_THRUSTMASTER},   /* TMX */
 {0x044f,0xb65e,{0,2,1,3},{0,2,1,3},0,BUTTONS_THRUSTMASTER},   /* T500RS */
 {0x044f,0xb669,{0,2,1,3},{0,2,1,3},0,BUTTONS_THRUSTMASTER},   /* TX */
 {0x044f,0xb684,{0,5,1,6},{0,5,1,6},0,BUTTONS_THRUSTMASTER},   /* T-GT, T-GT II */
 {0x044f,0xb696,{0,5,1,6},{0,5,1,6},0,"a:b5,b:b4,x:b3,y:b2,leftshoulder:b0,rightshoulder:b1,"
  "back:b6,start:b7,paddle1:b8,paddle2:b9,guide:b12,leftstick:b21,rightstick:b22"}, /* T248 */
 {0x046d,0xc24f,{0,1,2,3},{0,2,3,1},0,BUTTONS_LOGITECH_PS},    /* G29 */
 {0x046d,0xc266,{0,1,2,3},{0,2,3,1},0,BUTTONS_LOGITECH_PS},    /* G923, PlayStation */
 {0x046d,0xc262,{0,1,2,3},{0,1,2,3},0,BUTTONS_LOGITECH_XBOX},  /* G920 */
 {0x046d,0xc26e,{0,1,2,3},{0,1,2,3},0,BUTTONS_LOGITECH_XBOX},  /* G923, Xbox */
 {0x046d,0xc29b,{0,1,2,4},{0,2,3,1},0,BUTTONS_UNKNOWN_RIM},    /* G27 */
 {0x046d,0xc299,{0,1,2,4},{0,2,3,1},0,BUTTONS_UNKNOWN_RIM},    /* G25 */
 {0x046d,0xc29a,{0,1,2,-1},{0,1,2,-1},0,BUTTONS_LOGITECH_PS},  /* Driving Force GT */
 {0x046d,0xc294,{0,1,1,-1},{0,1,1,-1},0,BUTTONS_UNKNOWN_RIM},  /* Logitech compatibility mode */
 {0x0eb7,0x0020,{0,5,1,6},{0,5,1,6},0,BUTTONS_UNKNOWN_RIM},    /* Fanatec CSL DD, GT DD Pro */
 {0x346e,0x0002,{0,2,5,6},{0,2,5,6},1,BUTTONS_UNKNOWN_RIM},    /* Moza R9 */
 {0x346e,0x0004,{0,2,5,6},{0,2,5,6},1,BUTTONS_UNKNOWN_RIM},    /* Moza R5 */
 {0x044f,0,{0,2,1,3},{0,2,1,3},0,BUTTONS_THRUSTMASTER},
 {0x346e,0,{0,2,5,6},{0,2,5,6},1,BUTTONS_UNKNOWN_RIM},
};
static const wheel_layout generic={0,0,{0,1,2,3},{0,2,3,1},0,BUTTONS_UNKNOWN_RIM};
