#import "Remote.h"
#import "Mic.h"
#import "server.h"
#import <QuartzCore/QuartzCore.h>
#import <pthread.h>

@implementation Remote {
    SphState _state;
    SphFrame _frame;
    BOOL _fresh;
    pthread_mutex_t _lock;
    CFTimeInterval _edited[settingsCount + colorsCount];
    NSDictionary *_pending;
}

static void on_message(void *context, char type, const uint8_t *data, size_t size)
{
    Remote *self = (__bridge Remote *) context;
    if (type == 'F') {
        SphFrame f;
        if (sph_parse_frame(&f, data, size))
            return;
        pthread_mutex_lock(&self->_lock);
        self->_frame = f;
        self->_fresh = YES;
        pthread_mutex_unlock(&self->_lock);
        return;
    }
    if (type == 'N') {
        NSString *text = [[NSString alloc] initWithBytes:data length:size encoding:NSUTF8StringEncoding];
        dispatch_async(dispatch_get_main_queue(), ^{ [self takeNotes:text]; });
        return;
    }
    @autoreleasepool {
        id json = [NSJSONSerialization JSONObjectWithData:[NSData dataWithBytes:data length:size] options:0 error:NULL];
        if (![json isKindOfClass:[NSDictionary class]])
            return;
        dispatch_async(dispatch_get_main_queue(), ^{
            if (type == 'H')
                self->_tables = json;
            else if (type == 'S')
                [self apply:json];
        });
    }
}

static void on_connection(void *context, const char *ip)
{
    Remote *self = (__bridge Remote *) context;
    NSString *peer = ip ? @(ip) : nil;
    dispatch_async(dispatch_get_main_queue(), ^{
        self->_peer = peer;
        if (peer)
            [self takeNotes:nil]; // las de otra pista; las de ésta llegan enseguida
        if (self.onConnection)
            self.onConnection();
    });
}

- (instancetype)init
{
    if ((self = [super init]))
        pthread_mutex_init(&_lock, NULL);
    return self;
}

- (void)takeNotes:(NSString *)text
{
    text = [text stringByTrimmingCharactersInSet:[NSCharacterSet whitespaceAndNewlineCharacterSet]].length ? text : nil;
    if (text == _notes || [text isEqualToString:_notes])
        return;
    _notes = text;
    if (self.onNotes)
        self.onNotes();
}

- (void)useTables:(NSDictionary *)tables state:(NSDictionary *)state
{
    _tables = tables;
    [self apply:state];
}

- (BOOL)start
{
    // El objeto vive lo mismo que la app, así que basta una referencia sin retener.
    SphCallbacks c = {(__bridge void *) self, on_message, on_connection};
    return sph_start(c) == 0;
}

- (void)stop { sph_stop(); }
- (SphState)state { return _state; }

- (BOOL)takeFrame:(SphFrame *)frame
{
    pthread_mutex_lock(&_lock);
    const BOOL fresh = _fresh;
    if (fresh)
        *frame = _frame;
    _fresh = NO;
    pthread_mutex_unlock(&_lock);
    return fresh;
}

- (void)apply:(NSDictionary *)s
{
    NSArray *values = s[@"values"], *colors = s[@"colors"];
    if (![values isKindOfClass:[NSArray class]] || values.count != settingsCount
        || ![colors isKindOfClass:[NSArray class]] || colors.count != colorsCount)
        return;

    // Lo que se está tocando manda sobre los ecos atrasados del plugin; lo que
    // se ignore ahora se vuelve a aplicar cuando se suelte el control.
    const CFTimeInterval now = CACurrentMediaTime();
    BOOL skipped = NO;
    for (int i = 0; i < settingsCount + colorsCount; i++) {
        if (now - _edited[i] < .4) {
            skipped = YES;
            continue;
        }
        if (i < settingsCount)
            _state.values[i] = [values[i] intValue];
        else
            _state.colors[i - settingsCount] = (uint32_t) [colors[i - settingsCount] longLongValue];
    }
    if (_state.values[levelRange] < 1)
        _state.values[levelRange] = 1;
    if (_state.values[levelGrid] < 1)
        _state.values[levelGrid] = 1;
    _state.bands = MAX(0, MIN(SPH_BANDS, [s[@"bands"] intValue]));
    _state.freqMin = [s[@"freqMin"] doubleValue];
    _state.freqMax = [s[@"freqMax"] doubleValue];
    _schemes = s[@"schemes"];
    _keepColors = [s[@"keepColors"] boolValue];
    _hasState = _state.bands > 1 && _state.freqMin > 0 && _state.freqMax > _state.freqMin;

    _pending = skipped ? s : nil;
    if (skipped)
        dispatch_after(dispatch_time(DISPATCH_TIME_NOW, (int64_t) (.45 * NSEC_PER_SEC)), dispatch_get_main_queue(), ^{
            if (self->_pending == s)
                [self apply:s];
        });
    if (self.onState)
        self.onState();
}

- (void)send:(NSDictionary *)command
{
    if (_mic) {
        [_mic execute:command];
        return;
    }
    NSData *d = [NSJSONSerialization dataWithJSONObject:command options:0 error:NULL];
    if (d)
        sph_send_command(d.bytes, d.length);
}

- (void)setValue:(int)value at:(int)index
{
    _edited[index] = CACurrentMediaTime();
    if (index != bandsPerOctave) // ese cambia el número de bandas: espera al plugin
        _state.values[index] = value;
    [self send:@{@"op": @"set", @"i": @(index), @"v": @(value)}];
    if (self.onState)
        self.onState();
}

- (void)setColor:(uint32_t)color at:(int)index save:(BOOL)save
{
    _edited[settingsCount + index] = CACurrentMediaTime();
    _state.colors[index] = color;
    [self send:@{@"op": @"color", @"i": @(index), @"v": @((long long) color), @"save": @(save)}];
    if (self.onState)
        self.onState();
}
@end
