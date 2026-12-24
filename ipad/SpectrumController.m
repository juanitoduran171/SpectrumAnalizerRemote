#import "SpectrumController.h"
#import "Remote.h"
#import "SettingsPanel.h"
#import <GLKit/GLKit.h>
#import <OpenGLES/ES2/glext.h>
#import <arpa/inet.h>
#import <ifaddrs.h>
#import <net/if.h>

@interface SpectrumController () <GLKViewDelegate, UIGestureRecognizerDelegate>
@end

@implementation SpectrumController {
    Remote *_remote;
    GLKView *_gl;
    CADisplayLink *_link;
    GLuint _texture;
    BOOL _dirty, _backgroundDirty, _frozen, _ready;
    SphFrame _frame;
    SphState _state;
    SphLayout _layout;
    SettingsPanel *_panel;
    UIView *_bar, *_notice;
    int _drawn, _fps;
    CFTimeInterval _fpsFrom;
    UIButton *_freeze;
    UILabel *_status, *_readout, *_waiting, *_battery;
}

- (void)viewDidLoad
{
    [super viewDidLoad];
    self.view.backgroundColor = [UIColor blackColor];

    EAGLContext *context = [[EAGLContext alloc] initWithAPI:kEAGLRenderingAPIOpenGLES2];
    _gl = [[GLKView alloc] initWithFrame:self.view.bounds context:context];
    _gl.autoresizingMask = UIViewAutoresizingFlexibleWidth | UIViewAutoresizingFlexibleHeight;
    _gl.drawableMultisample = GLKViewDrawableMultisample4X; // suaviza las curvas
    _gl.enableSetNeedsDisplay = NO;
    _gl.delegate = self;
    [self.view addSubview:_gl];
    [EAGLContext setCurrentContext:context];
    _ready = sph_gl_init() == 0;

    _notice = [UIView new];
    _notice.backgroundColor = [UIColor colorWithWhite:.09 alpha:.92];
    _notice.layer.cornerRadius = 14;
    _notice.userInteractionEnabled = NO; // los toques siguen llegando al espectro
    _waiting = [UILabel new];
    _waiting.numberOfLines = 0;
    [_notice addSubview:_waiting];
    [self.view addSubview:_notice];

    _readout = [UILabel new];
    _readout.font = [UIFont boldSystemFontOfSize:18];
    _readout.textAlignment = NSTextAlignmentCenter;
    _readout.hidden = YES;
    [self.view addSubview:_readout];

    [[NSUserDefaults standardUserDefaults] registerDefaults:@{SphKeepAwake: @YES, SphShowBattery: @YES}];
    _battery = [UILabel new];
    _battery.font = [UIFont boldSystemFontOfSize:12];
    [self.view addSubview:_battery];

    [self buildBar];

    _remote = [Remote new];
    _panel = [[SettingsPanel alloc] initWithRemote:_remote];
    _panel.hidden = YES;
    [self.view addSubview:_panel];

    __weak SpectrumController *weak = self;
    __block NSDictionary *tables = nil;
    _remote.onState = ^{
        SpectrumController *me = weak;
        if (!me)
            return;
        if (tables != me->_remote.tables) {
            tables = me->_remote.tables;
            [me->_panel rebuild];
        }
        [me->_panel refresh];
        me->_backgroundDirty = me->_dirty = YES;
        [me updateStatus];
    };
    _panel.onDevicePrefs = ^{ [weak applyDevicePrefs]; };
    _remote.onConnection = ^{ [weak updateStatus]; };

    UITapGestureRecognizer *twice = [[UITapGestureRecognizer alloc] initWithTarget:self action:@selector(reset)];
    twice.numberOfTapsRequired = 2;
    UITapGestureRecognizer *once = [[UITapGestureRecognizer alloc] initWithTarget:self action:@selector(toggleBar)];
    [once requireGestureRecognizerToFail:twice];
    UILongPressGestureRecognizer *measure = [[UILongPressGestureRecognizer alloc] initWithTarget:self action:@selector(measure:)];
    measure.minimumPressDuration = .15;
    measure.allowableMovement = 2000;
    for (UIGestureRecognizer *g in @[twice, once, measure])
        [_gl addGestureRecognizer:g];

    NSNotificationCenter *c = [NSNotificationCenter defaultCenter];
    [c addObserver:self selector:@selector(pause) name:UIApplicationDidEnterBackgroundNotification object:nil];
    for (NSString *n in @[UIDeviceBatteryLevelDidChangeNotification, UIDeviceBatteryStateDidChangeNotification])
        [c addObserver:self selector:@selector(updateBattery) name:n object:nil];
    [c addObserver:self selector:@selector(resume) name:UIApplicationWillEnterForegroundNotification object:nil];

    _link = [CADisplayLink displayLinkWithTarget:self selector:@selector(step)];
    // Sin conexión, la IP puede cambiar o llegar tarde.
    [NSTimer scheduledTimerWithTimeInterval:3 target:self selector:@selector(refreshNotice) userInfo:nil repeats:YES];
    [_link addToRunLoop:[NSRunLoop mainRunLoop] forMode:NSRunLoopCommonModes];
    [self resume];
}

- (void)buildBar
{
    _bar = [[UIView alloc] initWithFrame:CGRectMake(0, 0, 640, 50)];
    _bar.backgroundColor = [UIColor colorWithWhite:.09 alpha:.92];
    _bar.layer.cornerRadius = 10;
    NSArray *titles = @[L(@"Settings"), L(@"Freeze"), L(@"Reset")];
    SEL actions[] = {@selector(togglePanel), @selector(toggleFreeze), @selector(reset)};
    for (int i = 0; i < 3; i++) {
        UIButton *b = [UIButton buttonWithType:UIButtonTypeSystem];
        b.frame = CGRectMake(8 + i * 112, 5, 108, 40);
        b.titleLabel.font = [UIFont systemFontOfSize:18];
        [b setTitle:titles[(NSUInteger) i] forState:UIControlStateNormal];
        [b addTarget:self action:actions[i] forControlEvents:UIControlEventTouchUpInside];
        [_bar addSubview:b];
        if (i == 1)
            _freeze = b;
    }
    _status = [[UILabel alloc] initWithFrame:CGRectMake(350, 5, 278, 40)];
    _status.textAlignment = NSTextAlignmentRight;
    _status.textColor = [UIColor colorWithWhite:.75 alpha:1];
    _status.font = [UIFont systemFontOfSize:15];
    _status.adjustsFontSizeToFitWidth = YES;
    [_bar addSubview:_status];
    _bar.hidden = YES;
    [self.view addSubview:_bar];
}

- (void)viewDidLayoutSubviews
{
    [super viewDidLayoutSubviews];
    const CGSize s = self.view.bounds.size;
    _panel.frame = CGRectMake(s.width - 340, 0, 340, s.height);
    const CGFloat room = _panel.hidden ? s.width : s.width - 340;
    _bar.center = CGPointMake(room / 2, s.height - 58);
    _notice.center = CGPointMake(room / 2, s.height / 2 - 40);
    _backgroundDirty = _dirty = YES;
}

- (BOOL)prefersStatusBarHidden { return YES; }
- (UIInterfaceOrientationMask)supportedInterfaceOrientations { return UIInterfaceOrientationMaskLandscape; }

- (void)dealloc
{
    [_link invalidate];
    [[NSNotificationCenter defaultCenter] removeObserver:self];
}

// ---------------------------------------------------------------------------

- (void)pause // iOS recupera los sockets en segundo plano: se cierran antes
{
    _link.paused = YES;
    [_remote stop];
    [EAGLContext setCurrentContext:_gl.context];
    glFinish();
}

- (void)resume
{
    [self applyDevicePrefs];
    if (![_remote start])
        dispatch_after(dispatch_time(DISPATCH_TIME_NOW, NSEC_PER_SEC), dispatch_get_main_queue(), ^{
            if ([UIApplication sharedApplication].applicationState != UIApplicationStateBackground)
                [self->_remote start];
        });
    _link.paused = NO;
    [self updateStatus];
}

- (void)applyDevicePrefs
{
    NSUserDefaults *d = [NSUserDefaults standardUserDefaults];
    [UIApplication sharedApplication].idleTimerDisabled = [d boolForKey:SphKeepAwake];
    [UIDevice currentDevice].batteryMonitoringEnabled = [d boolForKey:SphShowBattery];
    [self updateBattery];
}

// nil si está apagado o no se sabe.
- (NSString *)batteryText:(UIColor **)color
{
    UIDevice *d = [UIDevice currentDevice];
    const float level = d.batteryLevel;
    if (!d.batteryMonitoringEnabled || level < 0)
        return nil;
    const BOOL plugged = d.batteryState == UIDeviceBatteryStateCharging || d.batteryState == UIDeviceBatteryStateFull;
    *color = level <= .2f && !plugged ? [UIColor redColor]
        : _remote.hasState ? SphColor(_state.colors[gridLabelColor] | 0xff000000) : [UIColor lightGrayColor];
    return [NSString stringWithFormat:@"%@%d%%", plugged ? @"\u26A1\uFE0E" : @"", (int) lroundf(level * 100)];
}

// Con espectro en pantalla va dentro del fondo (drawBackground): cualquier vista
// visible encima del GLKView obliga al iPad 2 a recomponer la pantalla en cada cuadro.
- (void)updateBattery
{
    UIColor *color = nil;
    NSString *text = [self batteryText:&color];
    _battery.hidden = !text || _remote.hasState;
    _battery.text = text;
    _battery.textColor = color;
    [_battery sizeToFit];
    _battery.frame = CGRectMake(34, 0, _battery.bounds.size.width, 16);
    if (_remote.hasState)
        _backgroundDirty = _dirty = YES;
}

static NSString *own_ip(void)
{
    NSString *ip = nil;
    struct ifaddrs *all = NULL;
    if (getifaddrs(&all))
        return nil;
    for (struct ifaddrs *a = all; a; a = a->ifa_next)
        if (a->ifa_addr && a->ifa_addr->sa_family == AF_INET && !strcmp(a->ifa_name, "en0")) {
            char text[INET_ADDRSTRLEN];
            if (inet_ntop(AF_INET, &((struct sockaddr_in *) a->ifa_addr)->sin_addr, text, sizeof text))
                ip = @(text);
        }
    freeifaddrs(all);
    return ip;
}

// Sin conexión: qué hacer y la IP en grande, encima del último espectro.
- (void)showNotice:(NSString *)ip
{
    _notice.hidden = _remote.peer != nil;
    if (_notice.hidden)
        return;
    NSMutableAttributedString *text = [NSMutableAttributedString new];
    void (^add)(NSString *, UIFont *, UIColor *) = ^(NSString *s, UIFont *font, UIColor *color) {
        [text appendAttributedString:[[NSAttributedString alloc] initWithString:s attributes:@{NSFontAttributeName: font, NSForegroundColorAttributeName: color}]];
    };
    add(_remote.hasState ? L(@"Not connected") : L(@"Waiting for the DAW…"), [UIFont boldSystemFontOfSize:24], [UIColor whiteColor]);
    add(@"\n\n", [UIFont systemFontOfSize:10], [UIColor whiteColor]);
    add(ip ? L(@"Load “Remote Analyzer” on a track and it connects by itself.\nIf it doesn’t, type this IP in the plugin window:")
           : L(@"Connect to the same Wi-Fi as the PC."), [UIFont systemFontOfSize:17], [UIColor colorWithWhite:.8 alpha:1]);
    if (ip) {
        add(@"\n\n", [UIFont systemFontOfSize:8], [UIColor whiteColor]);
        add(ip, [UIFont boldSystemFontOfSize:40], [UIColor whiteColor]);
    }
    _waiting.attributedText = text;
    _waiting.textAlignment = NSTextAlignmentCenter;
    const CGSize s = [_waiting sizeThatFits:CGSizeMake(520, 1000)];
    _waiting.frame = CGRectMake(28, 24, ceil(s.width), ceil(s.height));
    _notice.bounds = CGRectMake(0, 0, _waiting.frame.size.width + 56, _waiting.frame.size.height + 48);
    [self.view setNeedsLayout];
}

- (void)updateStatus
{
    NSString *ip = own_ip();
    _status.text = _remote.peer ? [NSString stringWithFormat:L(@"Connected to %@"), _remote.peer] : L(@"Not connected");
    [self showNotice:ip];
    _gl.alpha = _remote.peer || !_remote.hasState ? 1 : .45; // datos viejos
}

- (void)refreshNotice
{
    if (!_remote.peer && !_link.paused)
        [self updateStatus];
}

- (void)toggleBar
{
    _bar.hidden = !_bar.hidden;
    if (!_bar.hidden) { // fps de antes de abrirla: la barra misma frena el dibujo
        [self updateStatus];
        if (_remote.peer)
            _status.text = [_status.text stringByAppendingFormat:@" · %d fps", _fps];
    }
    if (_bar.hidden && !_panel.hidden)
        [self togglePanel];
}

- (void)togglePanel
{
    [_panel endEditing:YES];
    _panel.hidden = !_panel.hidden;
    [self.view setNeedsLayout];
}

- (void)toggleFreeze
{
    _frozen = !_frozen;
    [_freeze setTitle:_frozen ? L(@"Resume") : L(@"Freeze") forState:UIControlStateNormal];
}

- (void)reset { [_remote send:@{@"op": @"reset"}]; }

- (void)measure:(UILongPressGestureRecognizer *)g
{
    const CGPoint p = [g locationInView:_gl];
    const CGRect grid = CGRectMake(_layout.x, _layout.y, _layout.w, _layout.h);
    const BOOL on = g.state == UIGestureRecognizerStateBegan || g.state == UIGestureRecognizerStateChanged;
    _readout.hidden = !on || !_remote.hasState || !CGRectContainsPoint(grid, p);
    if (_readout.hidden)
        return;
    _readout.text = [NSString stringWithFormat:@"%.0f Hz, %.1f dB", sph_x_freq(&_state, &_layout, p.x), sph_y_level(&_state, &_layout, p.y)];
    _readout.backgroundColor = SphColor(_state.colors[gridLabelColor]);
    _readout.textColor = SphColor(_state.colors[bkgBottomColor] | 0xff000000);
    // Encima del dedo, sin salirse
    const CGFloat x = MAX(90, MIN(self.view.bounds.size.width - 90, p.x)), y = p.y < 110 ? p.y + 70 : p.y - 70;
    _readout.frame = CGRectMake(x - 85, y - 16, 170, 32);
}

// ---------------------------------------------------------------------------

- (void)step
{
    if (_link.timestamp - _fpsFrom >= 1) {
        _fps = (int) lround(_drawn / (_link.timestamp - _fpsFrom));
        _fpsFrom = _link.timestamp;
        _drawn = 0;
    }
    if (!_ready || !_remote.hasState)
        return;
    SphFrame f;
    if ([_remote takeFrame:&f] && !_frozen) {
        _frame = f;
        _dirty = YES;
    }
    if (!_dirty)
        return;
    _dirty = NO;
    if (_backgroundDirty) {
        _backgroundDirty = NO;
        [self drawBackground];
        _battery.hidden = YES;
    }
    [_gl display];
    _drawn++;
}

- (void)glkView:(GLKView *)view drawInRect:(CGRect)rect
{
    if (_remote.hasState && _texture) {
        sph_gl_draw(&_state, &_layout, &_frame, _texture, (int) view.contentScaleFactor);
    } else {
        glClearColor(0, 0, 0, 1);
        glClear(GL_COLOR_BUFFER_BIT);
    }
}

static void draw_text(NSString *text, CGFloat x, CGFloat y, int align, NSDictionary *style)
{
    const CGSize s = [text sizeWithAttributes:style];
    [text drawAtPoint:CGPointMake(round(x - (align == 0 ? s.width / 2 : align > 0 ? s.width : 0)), round(y - s.height / 2)) withAttributes:style];
}

// Rejilla y textos: sólo se repintan al cambiar un ajuste (Display::drawBackground).
- (void)drawBackground
{
    _state = _remote.state;
    const CGSize size = _gl.bounds.size;
    const CGFloat scale = _gl.contentScaleFactor;
    _layout = sph_layout(&_state, (int) size.width, (int) size.height);
    const SphLayout l = _layout;

    const size_t w = (size_t) (size.width * scale), h = (size_t) (size.height * scale);
    CGColorSpaceRef space = CGColorSpaceCreateDeviceRGB();
    CGContextRef g = CGBitmapContextCreate(NULL, w, h, 8, w * 4, space, (CGBitmapInfo) kCGImageAlphaPremultipliedLast);
    if (!g) {
        CGColorSpaceRelease(space);
        return;
    }
    CGContextTranslateCTM(g, 0, h);
    CGContextScaleCTM(g, scale, -scale);
    UIGraphicsPushContext(g);

    NSArray *colors = @[(id) SphColor(_state.colors[bkgTopColor] | 0xff000000).CGColor, (id) SphColor(_state.colors[bkgBottomColor] | 0xff000000).CGColor];
    CGGradientRef gradient = CGGradientCreateWithColors(space, (__bridge CFArrayRef) colors, NULL);
    CGContextDrawLinearGradient(g, gradient, CGPointZero, CGPointMake(size.width, size.height), 3);
    CGGradientRelease(gradient);
    CGColorSpaceRelease(space);

    CGContextSetLineWidth(g, 1);
    [SphColor(_state.colors[gridBorderColor]) setStroke];
    CGContextStrokeRect(g, CGRectMake(l.x + .5, l.y + .5, l.w - 1, l.h - 1));

    [SphColor(_state.colors[gridLineColor]) setStroke];
    NSDictionary *style = @{NSFontAttributeName: [UIFont systemFontOfSize:13],
                            NSForegroundColorAttributeName: SphColor(_state.colors[gridLabelColor])};

    static const int decade[][2] = {
        {25, 1}, {40, 0}, {50, 1}, {60, 0}, {70, 0}, {80, 0}, {90, 0}, {100, 1}, {200, 1}, {300, 0}, {400, 0},
        {500, 1}, {600, 0}, {700, 0}, {800, 0}, {900, 0}, {1000, 1}, {2000, 1}, {3000, 0}, {4000, 0}, {5000, 1},
        {6000, 0}, {7000, 0}, {8000, 0}, {9000, 0}, {10000, 1}, {20000, 1}};
    static const double octave[] = {31.25, 62.5, 125, 250, 500, 1000, 2000, 4000, 8000, 16000};
    const BOOL octaves = _state.values[freqGridType] == 1;
    const int count = octaves ? 10 : 27;
    for (int i = 0; i < count; i++) {
        const double f = octaves ? octave[i] : decade[i][0];
        const CGFloat x = sph_freq_x(&_state, &l, f);
        if (x <= l.x || x >= l.x + l.w)
            continue;
        CGContextMoveToPoint(g, x + .5, l.y + 1);
        CGContextAddLineToPoint(g, x + .5, l.y + l.h - 1);
        if (octaves || decade[i][1])
            draw_text(f < 1000 ? [NSString stringWithFormat:@"%.0f", f] : [NSString stringWithFormat:@"%.0fk", f / 1000],
                      x, l.y + l.h + 11, 0, style);
    }

    const int top = _state.values[levelCeil], grid = _state.values[levelGrid];
    int level = top - top % grid;
    if (level > top)
        level -= grid;
    for (; level > top - _state.values[levelRange]; level -= grid) {
        const CGFloat y = sph_level_y(&_state, &l, level);
        if (level < top) {
            CGContextMoveToPoint(g, l.x + 1, y + .5);
            CGContextAddLineToPoint(g, l.x + l.w - 1, y + .5);
        }
        NSString *text = [NSString stringWithFormat:@"%d", level];
        draw_text(text, l.x - 6, y, 1, style);
        draw_text(text, l.x + l.w + 6, y, -1, style);
    }
    CGContextStrokePath(g);

    UIColor *batteryColor = nil;
    NSString *battery = [self batteryText:&batteryColor];
    if (battery)
        draw_text(battery, l.x, 8, -1, @{NSFontAttributeName: [UIFont boldSystemFontOfSize:12], NSForegroundColorAttributeName: batteryColor});
    UIGraphicsPopContext();

    [EAGLContext setCurrentContext:_gl.context];
    if (!_texture)
        glGenTextures(1, &_texture);
    glBindTexture(GL_TEXTURE_2D, _texture);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_NEAREST);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_NEAREST);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE); // necesario: 1024x768 no es potencia de 2
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
    glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA, (GLsizei) w, (GLsizei) h, 0, GL_RGBA, GL_UNSIGNED_BYTE, CGBitmapContextGetData(g));
    CGContextRelease(g);
}
@end
