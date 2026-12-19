#include <sys/ioctl.h>
#import <CoreAudio/AudioHardwareTapping.h>
#import <Cocoa/Cocoa.h>
#import <AVFoundation/AVFoundation.h>
#import <CoreAudio/CoreAudio.h>
#import <CoreAudio/CATapDescription.h>
#include "Sidechain.h"
#include <atomic>
#include <vector>
#include <chrono>
#include <thread>
#include <fcntl.h>
#include <termios.h>
#include <unistd.h>

static int openPort(const char *path) {
  int fd=open(path,O_RDWR|O_NOCTTY|O_NONBLOCK);
  if (fd<0) return -1;
  termios cfg;
  if (tcgetattr(fd,&cfg)<0 || ioctl(fd,TIOCEXCL)<0) { close(fd); return -1; }
  cfmakeraw(&cfg);
  cfsetspeed(&cfg,B115200);
  cfg.c_cflag |= CLOCAL|CREAD;
  if (tcsetattr(fd,TCSANOW,&cfg)<0) { close(fd); return -1; }
  return fd;
}

static bool sendLevels(int fd,uint32_t levels) {
  uint8_t p[Sidechain::size];
  Sound s;
  s.bass=(levels&255)/255.f;
  s.mids=((levels>>8)&255)/255.f;
  s.treble=((levels>>16)&255)/255.f;
  s.hit=(levels>>24)/255.f;
  Sidechain::encode(s,p);
  ssize_t n=write(fd,p,sizeof(p));
  return n==sizeof(p) || (n<0 && errno==EAGAIN);
}

// Only the Core Audio callback touches the filter state. The UI reads an
// atomic snapshot and handles nonblocking serial writes on its own timer.
struct Meter {
  std::atomic<uint32_t> levels{0}, blocks{0};
  double rate=48000, phase=0;
  int16_t samples[Analyzer::frames*2]={};
  int used=0, count=0;
  float sum=0;
  Analyzer analyzer;
  void sample(float value) {
    sum+=value;
    count++;
    phase+=Analyzer::rate;
    if (phase<rate) return;
    phase-=rate;
    samples[2*used++]=int16_t(fmaxf(-32767,fminf(32767,32767*sum/count)));
    sum=0; count=0;
    if (used!=Analyzer::frames) return;
    used=0;
    auto s=analyzer.process(samples,1.6f);
    levels.store(uint32_t(Sidechain::pack(s.bass)) |
                 (uint32_t(Sidechain::pack(s.mids))<<8) |
                 (uint32_t(Sidechain::pack(s.treble))<<16) |
                 (uint32_t(Sidechain::pack(s.hit))<<24));
    ++blocks;
  }
  void ingest(const AudioBufferList *input) {
    if (!input || !input->mNumberBuffers) return;
    const AudioBuffer &a=input->mBuffers[0];
    if (!a.mData || !a.mNumberChannels) return;
    const float *l=static_cast<const float*>(a.mData), *r=l;
    unsigned ls=a.mNumberChannels,rs=ls;
    unsigned frames=a.mDataByteSize/(ls*sizeof(float));
    if (ls>1) r++;
    else if (input->mNumberBuffers>=2) {
      const AudioBuffer &b=input->mBuffers[1];
      if (b.mData && b.mNumberChannels && b.mDataByteSize>=frames*b.mNumberChannels*sizeof(float)) {
        r=static_cast<const float*>(b.mData); rs=b.mNumberChannels;
      }
    }
    for (unsigned i=0;i<frames;i++) sample(0.5f*(l[i*ls]+r[i*rs]));
  }
};

static AudioObjectPropertyAddress prop(AudioObjectPropertySelector key,
                                     AudioObjectPropertyScope scope=kAudioObjectPropertyScopeGlobal) {
  return {key,scope,kAudioObjectPropertyElementMain};
}

struct AudioFeed {
  AudioObjectID device=0,tap=0;
  AudioDeviceIOProcID proc=nullptr;
  Meter meter;

  OSStatus start(AudioObjectID input) {
    device=input;
    if (!device) {
      CATapDescription *desc=[[CATapDescription alloc] initStereoGlobalTapButExcludeProcesses:@[]];
      desc.name=@"Ferrofluid playback";
      desc.privateTap=YES;
      desc.muteBehavior=CATapUnmuted;
      OSStatus err=AudioHardwareCreateProcessTap(desc,&tap);
      if (err) return err;
      NSDictionary *aggregate=@{
        @kAudioAggregateDeviceNameKey:@"Ferrofluid private input",
        @kAudioAggregateDeviceUIDKey:NSUUID.UUID.UUIDString,
        @kAudioAggregateDeviceIsPrivateKey:@YES,
        @kAudioAggregateDeviceTapAutoStartKey:@YES,
        @kAudioAggregateDeviceTapListKey:@[@{
          @kAudioSubTapUIDKey:desc.UUID.UUIDString,
          @kAudioSubTapDriftCompensationKey:@YES
        }]
      };
      err=AudioHardwareCreateAggregateDevice((__bridge CFDictionaryRef)aggregate,&device);
      if (err) return err;
    }
    AudioStreamBasicDescription format={};
    auto addr=tap ? prop(kAudioTapPropertyFormat) :
                    prop(kAudioDevicePropertyStreamFormat,kAudioDevicePropertyScopeInput);
    UInt32 bytes=sizeof(format);
    OSStatus err=AudioObjectGetPropertyData(tap?tap:device,&addr,0,nullptr,&bytes,&format);
    if (err) return err;
    if (format.mSampleRate<16000 || format.mBitsPerChannel!=32 ||
        !(format.mFormatFlags & kAudioFormatFlagIsFloat)) return kAudioDeviceUnsupportedFormatError;
    meter.rate=format.mSampleRate;
    Meter *m=&meter;
    err=AudioDeviceCreateIOProcIDWithBlock(&proc,device,nullptr,
      ^(const AudioTimeStamp *, const AudioBufferList *data, const AudioTimeStamp *,
        AudioBufferList *, const AudioTimeStamp *) { m->ingest(data); });
    if (err) return err;
    return AudioDeviceStart(device,proc);
  }

  ~AudioFeed() {
    if (proc) {
      AudioDeviceStop(device,proc);
      AudioDeviceDestroyIOProcID(device,proc);
    }
    if (tap) {
      if (device) AudioHardwareDestroyAggregateDevice(device);
      AudioHardwareDestroyProcessTap(tap);
    }
  }
};

// Exercise the same analysis and USB transport from a mono 16 kHz signed
// PCM stream, without requesting permissions or changing playback.
static int stream(int fd) {
  using namespace std::chrono;
  Meter meter;
  meter.rate=16000;
  int16_t block[256];
  auto deadline=steady_clock::now();
  while (fread(block,sizeof(block),1,stdin)==1) {
    for (auto sample:block) meter.sample(sample/32768.f);
    if (!sendLevels(fd,meter.levels.load())) return 1;
    char reply[256];
    ssize_t n=read(fd,reply,sizeof(reply));
    if (n>0) fwrite(reply,1,n,stdout);
    deadline+=milliseconds(16);
    std::this_thread::sleep_until(deadline);
  }
  return 0;
}

@interface Bridge : NSObject <NSApplicationDelegate> {
  NSWindow *window;
  NSPopUpButton *source,*port;
  NSButton *toggle,*refresh;
  NSTextField *status;
  NSProgressIndicator *bars[4];
  NSTimer *timer;
  int fd;
  AudioFeed *feed;
  uint32_t lastBlocks;
  double lastAudio,started;
  NSMutableString *response;
  id activity;
}
@end

@implementation Bridge
- (NSTextField *)label:(NSString *)text x:(int)x y:(int)y width:(int)width {
  NSTextField *view=[NSTextField labelWithString:text];
  view.frame=NSMakeRect(x,y,width,20);
  [window.contentView addSubview:view];
  return view;
}

- (void)refreshDevices:(id)sender {
  [port removeAllItems];
  for (NSString *path in [NSFileManager.defaultManager contentsOfDirectoryAtPath:@"/dev" error:nil])
    if ([path hasPrefix:@"cu.usbmodem"]) [port addItemWithTitle:[@"/dev/" stringByAppendingString:path]];
  toggle.enabled=port.numberOfItems>0;
  status.stringValue=toggle.enabled?@"Select USB AUDIO on the display, tap Done, then click Start.":@"Connect the ESP32, then click Refresh.";
  [source removeAllItems];
  [source addItemWithTitle:@"Mac playback"];
  auto addr=prop(kAudioHardwarePropertyDevices);
  UInt32 bytes=0;
  if (AudioObjectGetPropertyDataSize(kAudioObjectSystemObject,&addr,0,nullptr,&bytes)) return;
  std::vector<AudioDeviceID> devices(bytes/sizeof(AudioDeviceID));
  if (AudioObjectGetPropertyData(kAudioObjectSystemObject,&addr,0,nullptr,&bytes,devices.data())) return;
  for (auto idNum:devices) {
    auto streams=prop(kAudioDevicePropertyStreams,kAudioDevicePropertyScopeInput);
    if (AudioObjectGetPropertyDataSize(idNum,&streams,0,nullptr,&bytes) || !bytes) continue;
    auto name=prop(kAudioObjectPropertyName);
    CFStringRef value=nullptr;
    bytes=sizeof(value);
    if (AudioObjectGetPropertyData(idNum,&name,0,nullptr,&bytes,&value) || !value) continue;
    NSMenuItem *item=[[NSMenuItem alloc] initWithTitle:CFBridgingRelease(value) action:nil keyEquivalent:@""];
    item.tag=idNum;
    [source.menu addItem:item];
  }
}

- (void)applicationDidFinishLaunching:(NSNotification *)notification {
  fd=-1;
  NSMenu *menu=[NSMenu new];
  NSMenuItem *app=[menu addItemWithTitle:@"" action:nil keyEquivalent:@""];
  app.submenu=[NSMenu new];
  [app.submenu addItemWithTitle:@"Quit Ferrofluid Sidechain" action:@selector(terminate:) keyEquivalent:@"q"];
  NSApp.mainMenu=menu;
  window=[[NSWindow alloc] initWithContentRect:NSMakeRect(0,0,436,338)
    styleMask:NSWindowStyleMaskTitled|NSWindowStyleMaskClosable|NSWindowStyleMaskMiniaturizable
    backing:NSBackingStoreBuffered defer:NO];
  window.releasedWhenClosed=NO;
  window.title=@"Ferrofluid Sidechain";
  [self label:@"Audio source" x:23 y:290 width:105];
  [self label:@"ESP32" x:23 y:254 width:105];
  source=[[NSPopUpButton alloc] initWithFrame:NSMakeRect(124,288,291,26) pullsDown:NO];
  port=[[NSPopUpButton alloc] initWithFrame:NSMakeRect(124,252,291,26) pullsDown:NO];
  [window.contentView addSubview:source];
  [window.contentView addSubview:port];
  NSArray *labels=@[@"Bass",@"Midrange",@"Treble",@"Beat"];
  for (int i=0;i<4;++i) {
    int y=206-26*i;
    [self label:labels[i] x:23 y:y width:95];
    bars[i]=[[NSProgressIndicator alloc] initWithFrame:NSMakeRect(127,y+3,284,13)];
    bars[i].indeterminate=NO;
    bars[i].maxValue=255;
    bars[i].controlSize=NSControlSizeSmall;
    [window.contentView addSubview:bars[i]];
  }
  status=[self label:@"" x:23 y:66 width:390];
  status.frame=NSMakeRect(23,60,390,43);
  status.maximumNumberOfLines=2;
  status.lineBreakMode=NSLineBreakByWordWrapping;
  status.textColor=NSColor.secondaryLabelColor;
  refresh=[NSButton buttonWithTitle:@"Refresh" target:self action:@selector(refreshDevices:)];
  refresh.frame=NSMakeRect(16,16,100,32);
  toggle=[NSButton buttonWithTitle:@"Start" target:self action:@selector(toggle:)];
  toggle.frame=NSMakeRect(311,16,108,32);
  toggle.keyEquivalent=@"\r";
  [window.contentView addSubview:refresh];
  [window.contentView addSubview:toggle];
  [self refreshDevices:nil];
  [window center];
  [window makeKeyAndOrderFront:nil];
  [NSApp activateIgnoringOtherApps:YES];
}

- (void)stop:(NSString *)message {
  [timer invalidate]; timer=nil;
  if (fd>=0) { close(fd); fd=-1; }
  delete feed; feed=nullptr;
  if (activity) { [NSProcessInfo.processInfo endActivity:activity]; activity=nil; }
  source.enabled=port.enabled=refresh.enabled=YES;
  toggle.title=@"Start";
  status.stringValue=message;
  for (auto bar:bars) bar.doubleValue=0;
}

- (void)toggle:(id)sender {
  if (fd>=0) { [self stop:@"Stopped. Tap Use Mic on the display for room sound."]; return; }
  fd=openPort(port.titleOfSelectedItem.fileSystemRepresentation);
  if (fd<0) { [self stop:@"Cannot open USB. Close other serial monitors and refresh."]; return; }
  source.enabled=port.enabled=refresh.enabled=NO;
  toggle.title=@"Stop";
  status.stringValue=@"Checking ESP32 firmware…";
  started=NSProcessInfo.processInfo.systemUptime;
  response=[NSMutableString string];
  timer=[NSTimer timerWithTimeInterval:0.02 target:self selector:@selector(tick:) userInfo:nil repeats:YES];
  [NSRunLoop.mainRunLoop addTimer:timer forMode:NSRunLoopCommonModes];
}

- (void)startAudio {
  feed=new AudioFeed;
  OSStatus result=feed->start((AudioObjectID)source.selectedTag);
  if (result) {
    [self stop:[NSString stringWithFormat:@"Audio unavailable (%d). Check Privacy & Security permissions, then restart this app.",result]];
    return;
  }
  activity=[NSProcessInfo.processInfo beginActivityWithOptions:NSActivityUserInitiatedAllowingIdleSystemSleep
                                                      reason:@"Visualizing music on the ESP32"];
  lastAudio=NSProcessInfo.processInfo.systemUptime;
  lastBlocks=0;
  status.stringValue=@"Waiting for audio access…";
}

- (void)tick:(NSTimer *)t {
  double now=NSProcessInfo.processInfo.systemUptime;
  char reply[512];
  ssize_t n=read(fd,reply,sizeof(reply));
  if (n<0 && errno!=EAGAIN && errno!=EINTR) { [self stop:@"USB disconnected. Reconnect and refresh."]; return; }
  if (!feed) {
    if (n>0) [response appendString:[[NSString alloc] initWithBytes:reply length:n encoding:NSISOLatin1StringEncoding]];
    if ([response containsString:@" src="] && [response containsString:@"mode="]) {
      if (!source.selectedTag) { [self startAudio]; return; }
      [timer invalidate]; timer=nil;
      status.stringValue=@"Waiting for input access…";
      NSMutableString *session=response;
      [AVCaptureDevice requestAccessForMediaType:AVMediaTypeAudio completionHandler:^(BOOL ok){
        dispatch_async(dispatch_get_main_queue(),^{
          if (self->fd<0 || session!=self->response) return;
          if (!ok) { [self stop:@"Allow microphone access for this input in Privacy & Security."]; return; }
          [self startAudio];
          if (self->fd>=0) {
            self->timer=[NSTimer timerWithTimeInterval:0.02 target:self selector:@selector(tick:) userInfo:nil repeats:YES];
            [NSRunLoop.mainRunLoop addTimer:self->timer forMode:NSRunLoopCommonModes];
          }
        });
      }];
      return;
    }
    if (now-started>4) [self stop:@"No visualizer found. Check the selected USB port."];
    return;
  }
  uint32_t count=feed->meter.blocks.load();
  if (count!=lastBlocks) { lastBlocks=count; lastAudio=now; }
  if (now-lastAudio>5) { [self stop:@"No audio callbacks. Check input access and restart."]; return; }
  if (!count) return;
  uint32_t levels=(now-lastAudio>0.20)?0:feed->meter.levels.load();
  if (!sendLevels(fd,levels)) { [self stop:@"USB disconnected. Reconnect and refresh."]; return; }
  for (int i=0;i<4;i++) bars[i].doubleValue=(levels>>(8*i))&255;
  status.stringValue=levels?@"Streaming levels over USB. Playback stays on your Mac.":
    @"USB connected. Waiting for sound from this source.";
}

- (BOOL)applicationShouldTerminateAfterLastWindowClosed:(NSApplication *)app { return YES; }
- (void)applicationWillTerminate:(NSNotification *)n { [self stop:@""]; }
@end

int main(int argc,char **argv) {
  @autoreleasepool {
    if (argc==3 && !strcmp(argv[1],"--pcm")) {
      int fd=openPort(argv[2]);
      if (fd<0) { perror("USB"); return 1; }
      int result=stream(fd);
      close(fd);
      return result;
    }
    [NSApplication sharedApplication];
    NSApp.activationPolicy=NSApplicationActivationPolicyRegular;
    __attribute__((objc_precise_lifetime)) Bridge *delegate=[Bridge new];
    NSApp.delegate=delegate;
    [NSApp run];
    (void)delegate;
  }
  return 0;
}
