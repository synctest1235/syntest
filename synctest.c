/* SyncLight USB test for PS5: lights right=blue, top=green, left=red */
#include <stdio.h>
#include <stdint.h>
#include <string.h>
#include <stdarg.h>
#include <unistd.h>
#include <dlfcn.h>

typedef struct { char unused[45]; char message[3075]; } notify_t;
int sceKernelSendNotificationRequest(int, notify_t *, size_t, int);

/* show each message on the TV, in the sender window and in /data/synctest.log */
static void say(const char *fmt, ...) {
  notify_t req;
  memset(&req, 0, sizeof(req));
  va_list ap;
  va_start(ap, fmt);
  vsnprintf(req.message, sizeof(req.message), fmt, ap);
  va_end(ap);
  sceKernelSendNotificationRequest(0, &req, sizeof(req), 0);
  printf("%s\n", req.message);
  fflush(stdout);
  FILE *f = fopen("/data/synctest.log", "a");
  if(f) { fprintf(f, "%s\n", req.message); fclose(f); }
  sleep(1);
}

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

static int (*usb_interrupt)(handle_t *, unsigned char, unsigned char *, int,
                            int *, unsigned int);

#define LOAD(var, name) \
  if(!(*(void **)&var = dlsym(lib, name))) { say("missing %s", name); return 1; }

static int seg(uint8_t *p, int first, int count, int r, int g, int b) {
  p[0] = first; p[1] = r; p[2] = g; p[3] = b; p[4] = first + count - 1;
  return 5;
}

int main(void) {
  say("synctest v3 started");
  void *lib = dlopen("libSceUsbd.sprx", RTLD_NOW);
  if(!lib) { say("cannot load libSceUsbd: %s", dlerror()); return 1; }
  LOAD(usb_init, "sceUsbdInit");
  LOAD(usb_exit, "sceUsbdExit");
  LOAD(usb_open, "sceUsbdOpenDeviceWithVidPid");
  LOAD(usb_close, "sceUsbdClose");
  LOAD(usb_detach, "sceUsbdDetachKernelDriver");
  LOAD(usb_claim, "sceUsbdClaimInterface");
  LOAD(usb_release, "sceUsbdReleaseInterface");
  LOAD(usb_interrupt, "sceUsbdInterruptTransfer");

  say("USB library loaded");
  int rc = usb_init();
  if(rc < 0) { say("init failed 0x%x", rc); return 1; }

  handle_t *h = usb_open(0x1a86, 0xfe07);
  if(!h) { say("strip not found"); usb_exit(); return 1; }

  say("strip found");
  say("detach: 0x%x", usb_detach(h, 0));
  rc = usb_claim(h, 0);
  say("claim: 0x%x", rc);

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

  /* try each OUT endpoint until one takes the 64 bytes */
  int found = 0;
  for(int ep = 1; ep <= 15 && !found; ep++) {
    int done = 0;
    rc = usb_interrupt(h, ep, rep, sizeof(rep), &done, 500);
    if(rc == 0 && done == 64) {
      say("sent on endpoint %d", ep);
      found = 1;
    }
  }
  if(!found) say("no OUT endpoint worked, last error 0x%x", rc);
  sleep(5);

  usb_release(h, 0);
  usb_close(h);
  usb_exit();
  say("synctest finished");
  return 0;
}
