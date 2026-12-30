#import "Mic.h"
#import "Remote.h"
#import "local.h"
#import <AVFoundation/AVFoundation.h>
#import <AudioToolbox/AudioToolbox.h>

static NSString *const Store = @"mic";
enum { Buffers = 4 };

@implementation Mic {
    __weak Remote *_remote;
    NSDictionary *_tables;
    NSMutableDictionary *_saved;                 // values, defaults, colors, keepColors, schemes
    int _values[settingsCount];
    uint32_t _colors[colorsCount];
    SphState _range;                             // sólo bands y freqMin/Max
    AudioQueueRef _queue;
    double _rate;
    int _choice;
    float _scale;                                // la lee el hilo de audio; un float alineado no se parte
}

- (instancetype)initWithRemote:(Remote *)remote
{
    if ((self = [super init])) {
        _remote = remote;
        _tables = [NSJSONSerialization JSONObjectWithData:[NSData dataWithBytes:sph_local_tables() length:strlen(sph_local_tables())] options:0 error:NULL];
        _saved = [[[NSUserDefaults standardUserDefaults] dictionaryForKey:Store] mutableCopy] ?: [NSMutableDictionary new];
        [self setValues:_saved[@"values"] ?: _tables[@"defaults"]];
        [self setColors:_saved[@"colors"] ?: _tables[@"colorDefaults"]];
        self.gain = 20;
    }
    return self;
}

- (void)dealloc { [self stop]; }

- (void)setGain:(int)dB
{
    _gain = dB;
    _scale = powf(10, dB / 20.f);
}

- (void)setValues:(NSArray *)a
{
    for (int i = 0; i < settingsCount && a.count == settingsCount; i++)
        _values[i] = [a[i] intValue];
}

- (void)setColors:(NSArray *)a
{
    for (int i = 0; i < colorsCount && a.count == colorsCount; i++)
        _colors[i] = (uint32_t) [a[i] longLongValue];
}

- (NSArray *)values
{
    NSMutableArray *a = [NSMutableArray new];
    for (int i = 0; i < settingsCount; i++)
        [a addObject:@(_values[i])];
    return a;
}

- (NSArray *)colors
{
    NSMutableArray *a = [NSMutableArray new];
    for (int i = 0; i < colorsCount; i++)
        [a addObject:@((long long) _colors[i])];
    return a;
}

// ---------------------------------------------------------------------------

static void on_audio(void *context, AudioQueueRef queue, AudioQueueBufferRef b, const AudioTimeStamp *at, UInt32 packets, const AudioStreamPacketDescription *d)
{
    Mic *self = (__bridge Mic *) context; // stop espera a este hilo antes de soltar nada
    sph_local_feed((const int16_t *) b->mAudioData, (int) (b->mAudioDataByteSize / 2), self->_scale);
    AudioQueueEnqueueBuffer(queue, b, 0, NULL);
}

- (BOOL)start
{
    if (_running)
        return YES;
    // Measurement: sin control automático de volumen ni filtros, que falsearían el espectro.
    AVAudioSession *s = [AVAudioSession sharedInstance];
    [s setCategory:AVAudioSessionCategoryRecord error:NULL];
    [s setMode:AVAudioSessionModeMeasurement error:NULL];
    [s setPreferredSampleRate:44100 error:NULL];
    [s setPreferredIOBufferDuration:512 / 44100. error:NULL];
    if (![s setActive:YES error:NULL])
        return NO;

    _rate = 44100;
    AudioStreamBasicDescription f = {
        .mSampleRate = _rate, .mFormatID = kAudioFormatLinearPCM,
        .mFormatFlags = kLinearPCMFormatFlagIsSignedInteger | kLinearPCMFormatFlagIsPacked,
        .mBytesPerPacket = 2, .mFramesPerPacket = 1, .mBytesPerFrame = 2, .mChannelsPerFrame = 1, .mBitsPerChannel = 16};
    [self configure];
    BOOL ok = AudioQueueNewInput(&f, on_audio, (__bridge void *) self, NULL, NULL, 0, &_queue) == noErr;
    for (int i = 0; ok && i < Buffers; i++) {
        AudioQueueBufferRef b;
        ok = AudioQueueAllocateBuffer(_queue, 512 * 2, &b) == noErr && AudioQueueEnqueueBuffer(_queue, b, 0, NULL) == noErr;
    }
    _running = YES;
    if (!ok || AudioQueueStart(_queue, NULL) != noErr) {
        [self stop];
        return NO;
    }
    [self publish];
    return YES;
}

- (void)stop
{
    if (!_running)
        return;
    _running = NO;
    if (_queue) {
        AudioQueueStop(_queue, true);
        AudioQueueDispose(_queue, true);
        _queue = NULL;
    }
    [[AVAudioSession sharedInstance] setActive:NO withOptions:AVAudioSessionSetActiveOptionNotifyOthersOnDeactivation error:NULL];
}

- (void)configure
{
    _choice = _values[bandsPerOctave];
    sph_local_configure(_rate, _choice, &_range);
}

- (void)tick:(SphFrame *)frame { sph_local_tick(_values, frame); }

- (void)publish
{
    if (!_running)
        return;
    NSMutableSet *names = [NSMutableSet setWithArray:[_tables[@"factorySchemes"] allKeys]];
    [names addObjectsFromArray:[_saved[@"schemes"] allKeys] ?: @[]];
    [_remote useTables:_tables state:@{
        @"values": [self values], @"colors": [self colors],
        @"schemes": [names.allObjects sortedArrayUsingSelector:@selector(localizedStandardCompare:)],
        @"keepColors": _saved[@"keepColors"] ?: @YES,
        @"bands": @(_range.bands), @"freqMin": @(_range.freqMin), @"freqMax": @(_range.freqMax)}];
}

// Las mismas órdenes que Processor::execute en el plugin.
- (void)execute:(NSDictionary *)c
{
    NSString *op = c[@"op"];
    const int i = c[@"i"] ? [c[@"i"] intValue] : -1;
    if ([op isEqualToString:@"reset"]) {
        sph_local_reset();
        return;
    }
    if ([op isEqualToString:@"set"] && i >= 0 && i < settingsCount) {
        NSDictionary *p = _tables[@"params"][(NSUInteger) i];
        _values[i] = MAX([p[@"min"] intValue], MIN([p[@"max"] intValue], [c[@"v"] intValue]));
    } else if ([op isEqualToString:@"color"] && i >= 0 && i < colorsCount) {
        _colors[i] = (uint32_t) [c[@"v"] longLongValue] | (i >= bkgTopColor ? 0xff000000 : 0);
    } else if ([op isEqualToString:@"preset"]) { // 0 = Predeterminado
        NSArray *presets = _tables[@"presetValues"];
        if (i > 0 && i <= (int) presets.count)
            [self setValues:presets[(NSUInteger) i - 1]];
        else if (i == 0)
            [self setValues:_saved[@"defaults"] ?: _tables[@"defaults"]];
        if (![(_saved[@"keepColors"] ?: @YES) boolValue])
            [self setColors:_tables[@"colorDefaults"]];
    } else if ([op isEqualToString:@"saveDefault"]) {
        _saved[@"defaults"] = [self values];
    } else if ([op isEqualToString:@"keepColors"]) {
        _saved[@"keepColors"] = c[@"v"];
    } else if ([op isEqualToString:@"scheme"]) {
        NSString *name = c[@"name"], *action = c[@"action"];
        NSMutableDictionary *own = [_saved[@"schemes"] mutableCopy] ?: [NSMutableDictionary new];
        if ([action isEqualToString:@"save"])
            own[name] = [self colors];
        else if ([action isEqualToString:@"delete"])
            [own removeObjectForKey:name];
        else
            [self setColors:own[name] ?: _tables[@"factorySchemes"][name]];
        _saved[@"schemes"] = own;
    }
    if (_running && _choice != _values[bandsPerOctave])
        [self configure];
    _saved[@"values"] = [self values];
    _saved[@"colors"] = [self colors];
    [[NSUserDefaults standardUserDefaults] setObject:_saved forKey:Store];
    [self publish];
}
@end
