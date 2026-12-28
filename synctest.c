/* SyncLight USB test for PS5: lights right=blue, top=green, left=red */
#include <stdio.h>
#include <stdint.h>
#include <string.h>
#include <dlfcn.h>

/* EDIT to match your strip: LEDs on each side */
#define RIGHT 15
#define TOP   30
#define LEFT  15

typedef struct handle handle_t;
static int (*usb_init)(void);
static void (*usb_exit)(void);
static handle_t *(*usb_open)(uint16_t, uint16_t);
static void (*usb_close)(handle_t *);
static int (*usb_detach)(handle_t *, int);
static int (*usb_claim)(handle_t *, int);
static int (*usb_release)(handle_t *, int);
static int (*usb_control)(handle_t *, uint8_t, uint8_t, uint16_t, uint16_t,
                          unsigned char *, uint16_t, unsigned int);

#define LOAD(var, name) \
  if(!(*(void **)&var = dlsym(lib, name))) { printf("missing %s\n", name); return 1; }

static int seg(uint8_t *p, int first, int count, int r, int g, int b) {
  p[0] = first; p[1] = r; p[2] = g; p[3] = b; p[4] = first + count - 1;
  return 5;
}

int main(void) {
  void *lib = dlopen("libSceUsbd.sprx", RTLD_NOW);
  if(!lib) { printf("cannot load libSceUsbd\n"); return 1; }
  LOAD(usb_init, "sceUsbdInit");
  LOAD(usb_exit, "sceUsbdExit");
  LOAD(usb_open, "sceUsbdOpenDeviceWithVidPid");
  LOAD(usb_close, "sceUsbdClose");
  LOAD(usb_detach, "sceUsbdDetachKernelDriver");
  LOAD(usb_claim, "sceUsbdClaimInterface");
  LOAD(usb_release, "sceUsbdReleaseInterface");
  LOAD(usb_control, "sceUsbdControlTransfer");

  int rc = usb_init();
  if(rc < 0) { printf("init failed 0x%x\n", rc); return 1; }

  handle_t *h = usb_open(0x1a86, 0xfe07);
  if(!h) { printf("strip not found\n"); usb_exit(); return 1; }

  printf("detach: 0x%x\n", usb_detach(h, 0));
  rc = usb_claim(h, 0);
  printf("claim: 0x%x\n", rc);

  /* SC frame: 'S' 'C' len_hi len_lo seq 0x80 segments checksum */
  uint8_t rep[64];
  memset(rep, 0, sizeof(rep));
  int n = 6;
  n += seg(rep + n, 1, RIGHT, 0, 0, 80);
  n += seg(rep + n, 1 + RIGHT, TOP, 0, 80, 0);
  n += seg(rep + n, 1 + RIGHT + TOP, LEFT, 80, 0, 0);
  int len = n + 1;
  rep[0] = 'S'; rep[1] = 'C'; rep[2] = len >> 8; rep[3] = len & 0xff;
  rep[4] = 1; rep[5] = 0x80;
  uint8_t sum = 0;
  for(int i = 0; i < n; i++) sum += rep[i];
  rep[n] = sum;

  /* HID SET_REPORT, output report, ID 0, interface 0 */
  rc = usb_control(h, 0x21, 0x09, 0x0200, 0, rep, sizeof(rep), 1000);
  printf("send: %d (64 means OK)\n", rc);

  usb_release(h, 0);
  usb_close(h);
  usb_exit();
  return 0;
}
