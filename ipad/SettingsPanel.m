#import "SettingsPanel.h"

UIColor *SphColor(uint32_t c)
{
    return [UIColor colorWithRed:(c >> 16 & 255) / 255. green:(c >> 8 & 255) / 255. blue:(c & 255) / 255. alpha:(c >> 24) / 255.];
}

NSString *const SphKeepAwake = @"keepAwakeMode", *const SphShowBattery = @"showBattery", *const SphAutoMic = @"autoMic", *const SphMicGain = @"micGain", *const SphWake = @"wakeOnConnect";

static const CGFloat Margin = 16;

// ---------------------------------------------------------------------------
// Una fila por parámetro; el tipo de control sale de su unidad.

@interface ParamRow : UIView
@property (nonatomic) int index, min, max, step, value;
@property (nonatomic, copy) NSString *unit;
@property (nonatomic, copy) void (^changed)(int value);
@end

@implementation ParamRow {
    UILabel *_name, *_text;
    UISwitch *_toggle;
    UISegmentedControl *_choice;
    UISlider *_slider;
    UIStepper *_stepper;
}

- (instancetype)initWithTable:(NSDictionary *)t index:(int)index width:(CGFloat)width
{
    if (!(self = [super init]))
        return nil;
    _index = index;
    _unit = t[@"unit"];
    _min = [t[@"min"] intValue];
    _max = [t[@"max"] intValue];
    _step = MAX(1, [t[@"step"] intValue]);
    const CGFloat w = width - 2 * Margin;

    _name = [[UILabel alloc] initWithFrame:CGRectMake(Margin, 6, w * .6, 24)];
    _name.textColor = [UIColor whiteColor];
    _name.font = [UIFont systemFontOfSize:15];
    _name.text = L(t[@"label"]);
    _name.adjustsFontSizeToFitWidth = YES;
    [self addSubview:_name];
    CGFloat height = 72;

    if ([_unit isEqualToString:@"bool"]) {
        _toggle = [UISwitch new];
        _toggle.center = CGPointMake(width - Margin - _toggle.bounds.size.width / 2, 21);
        [_toggle addTarget:self action:@selector(toggled) forControlEvents:UIControlEventValueChanged];
        [self addSubview:_toggle];
        _name.center = CGPointMake(_name.center.x, 21);
        height = 42;
    } else if ([_unit rangeOfString:@", "].length) {
        NSMutableArray *names = [NSMutableArray new];
        for (NSString *n in [_unit componentsSeparatedByString:@", "])
            [names addObject:L(n)];
        _choice = [[UISegmentedControl alloc] initWithItems:names];
        _choice.frame = CGRectMake(Margin, 34, w, 30);
        [_choice addTarget:self action:@selector(chosen) forControlEvents:UIControlEventValueChanged];
        [self addSubview:_choice];
    } else {
        _text = [[UILabel alloc] initWithFrame:CGRectMake(width / 2, 6, width / 2 - Margin, 24)];
        _text.textAlignment = NSTextAlignmentRight;
        _text.textColor = [UIColor colorWithWhite:.75 alpha:1];
        _text.font = [UIFont systemFontOfSize:15];
        [self addSubview:_text];

        _stepper = [UIStepper new];
        _stepper.minimumValue = _min;
        _stepper.maximumValue = _max;
        _stepper.stepValue = _step;
        const CGFloat sw = _stepper.bounds.size.width;
        _stepper.frame = CGRectMake(width - Margin - sw, 35, sw, 29);
        [_stepper addTarget:self action:@selector(stepped) forControlEvents:UIControlEventValueChanged];
        [self addSubview:_stepper];

        _slider = [[UISlider alloc] initWithFrame:CGRectMake(Margin, 34, w - sw - 12, 31)];
        _slider.minimumValue = _min;
        _slider.maximumValue = _max;
        [_slider addTarget:self action:@selector(slid) forControlEvents:UIControlEventValueChanged];
        [self addSubview:_slider];
    }
    self.frame = CGRectMake(0, 0, width, height);
    return self;
}

- (NSString *)describe
{
    if (_index == avrgSlope)
        return [NSString stringWithFormat:@"%.1f %@", .5 * _value, _unit];
    if ([_unit isEqualToString:@"s"])
        return [NSString stringWithFormat:@"%.1f s", .001 * _value];
    return [NSString stringWithFormat:@"%d %@", _value, _unit];
}

- (void)setValue:(int)v
{
    _value = v;
    if (_toggle.on != (v != 0))
        [_toggle setOn:v != 0 animated:YES];
    _choice.selectedSegmentIndex = v;
    _stepper.value = v;
    if (!_slider.tracking)
        _slider.value = v;
    _text.text = [self describe];
}

- (void)setActive:(BOOL)on
{
    for (UIControl *c in @[_toggle ?: (id) NSNull.null, _choice ?: (id) NSNull.null, _slider ?: (id) NSNull.null, _stepper ?: (id) NSNull.null])
        if ([c isKindOfClass:[UIControl class]])
            c.enabled = on;
    _name.alpha = _text.alpha = on ? 1 : .4;
}

- (void)emit:(int)v
{
    if (v == _value)
        return;
    self.value = v;
    self.changed(v);
}

- (void)toggled { [self emit:_toggle.on]; }
- (void)chosen { [self emit:(int) _choice.selectedSegmentIndex]; }
- (void)stepped { [self emit:(int) lround(_stepper.value)]; }
- (void)slid { [self emit:_min + _step * (int) lround((_slider.value - _min) / _step)]; }
@end

// ---------------------------------------------------------------------------

@interface SettingsPanel ()
@property (nonatomic, readonly) ParamRow *awakeRow;
@end

@implementation SettingsPanel {
    Remote *_remote;
    UISegmentedControl *_tabs;
    UIScrollView *_page[3];
    NSMutableArray<ParamRow *> *_rows;
    NSMutableArray<UIButton *> *_wells;
    UISlider *_mix[4];
    UILabel *_mixText[4];
    UISwitch *_keep;
    ParamRow *_autoMic;
    UIButton *_micButton;
    UIView *_schemeList;
    UITextField *_schemeName;
    NSArray *_shownSchemes;
    int _well;
    CGFloat _schemeTop;
}

- (instancetype)initWithRemote:(Remote *)remote
{
    if ((self = [super initWithFrame:CGRectMake(0, 0, 340, 768)])) {
        _remote = remote;
        self.backgroundColor = [UIColor colorWithWhite:.09 alpha:.96];
        self.tintColor = [UIColor colorWithRed:.25 green:.6 blue:1 alpha:1];
        _tabs = [[UISegmentedControl alloc] initWithItems:@[L(@"Presets"), L(@"Settings"), L(@"Colors")]];
        _tabs.frame = CGRectMake(Margin, 14, 340 - 2 * Margin, 32);
        _tabs.selectedSegmentIndex = 1;
        [_tabs addTarget:self action:@selector(tabChanged) forControlEvents:UIControlEventValueChanged];
        [self addSubview:_tabs];
        [[NSNotificationCenter defaultCenter] addObserver:self selector:@selector(keyboard:)
                                                     name:UIKeyboardWillChangeFrameNotification object:nil];
    }
    return self;
}

- (void)layoutSubviews
{
    [super layoutSubviews];
    for (int i = 0; i < 3; i++)
        _page[i].frame = CGRectMake(0, 58, self.bounds.size.width, self.bounds.size.height - 58);
}

- (void)keyboard:(NSNotification *)n
{
    const CGRect k = [self convertRect:[n.userInfo[UIKeyboardFrameEndUserInfoKey] CGRectValue] fromView:nil];
    const CGFloat cover = MAX(0, CGRectGetMaxY(self.bounds) - CGRectGetMinY(k));
    _page[2].contentInset = UIEdgeInsetsMake(0, 0, cover, 0);
    if (cover > 0 && _schemeName.isFirstResponder)
        [_page[2] scrollRectToVisible:CGRectInset(_schemeName.frame, 0, -20) animated:YES];
}

- (void)tabChanged
{
    [self endEditing:YES];
    for (int i = 0; i < 3; i++)
        _page[i].hidden = i != _tabs.selectedSegmentIndex;
}

- (UILabel *)header:(NSString *)text at:(CGFloat)y
{
    UILabel *l = [[UILabel alloc] initWithFrame:CGRectMake(Margin, y + 10, 300, 20)];
    l.font = [UIFont boldSystemFontOfSize:13];
    l.textColor = [UIColor colorWithWhite:.55 alpha:1];
    l.text = L(text).uppercaseString;
    return l;
}

- (UIButton *)button:(NSString *)title frame:(CGRect)frame action:(SEL)action
{
    UIButton *b = [UIButton buttonWithType:UIButtonTypeSystem];
    b.frame = frame;
    b.titleLabel.font = [UIFont systemFontOfSize:16];
    b.titleLabel.adjustsFontSizeToFitWidth = YES;
    b.backgroundColor = [UIColor colorWithWhite:.18 alpha:1];
    b.layer.cornerRadius = 6;
    [b setTitle:title forState:UIControlStateNormal];
    [b addTarget:self action:action forControlEvents:UIControlEventTouchUpInside];
    return b;
}

- (void)rebuild
{
    [self endEditing:YES];
    _rows = nil;
    for (int i = 0; i < 3; i++) {
        [_page[i] removeFromSuperview];
        _page[i] = [UIScrollView new];
        _page[i].indicatorStyle = UIScrollViewIndicatorStyleWhite;
        _page[i].delaysContentTouches = YES;
        [self addSubview:_page[i]];
    }
    const CGFloat width = self.bounds.size.width, w = width - 2 * Margin;

    // Presets
    CGFloat y = 4;
    NSArray *presets = [@[L(@"Default")] arrayByAddingObjectsFromArray:_remote.tables[@"presets"] ?: @[]];
    for (NSUInteger i = 0; i < presets.count; i++, y += 50) {
        UIButton *b = [self button:presets[i] frame:CGRectMake(Margin, y, w, 42) action:@selector(preset:)];
        b.tag = (NSInteger) i;
        [_page[0] addSubview:b];
    }
    UILabel *keep = [[UILabel alloc] initWithFrame:CGRectMake(Margin, y + 10, w - 64, 44)];
    keep.numberOfLines = 2;
    keep.font = [UIFont systemFontOfSize:15];
    keep.textColor = [UIColor whiteColor];
    keep.text = L(@"Keep current colors when loading presets");
    _keep = [UISwitch new];
    _keep.center = CGPointMake(width - Margin - _keep.bounds.size.width / 2, y + 32);
    [_keep addTarget:self action:@selector(keepChanged) forControlEvents:UIControlEventValueChanged];
    [_page[0] addSubview:keep];
    [_page[0] addSubview:_keep];
    _page[0].contentSize = CGSizeMake(width, y + 70);

    // Settings, agrupados como el diálogo original
    y = 0;
    [_page[1] addSubview:[self header:@"This device" at:y]];
    y += 34;
    const BOOL mic = _remote.mic != nil;
    NSUserDefaults *d = [NSUserDefaults standardUserDefaults];
    __weak SettingsPanel *me = self;
    NSMutableArray *prefs = [@[
        @[SphAutoMic, @{@"label": @"Microphone when not connected", @"unit": @"bool", @"max": @1}],
        @[SphKeepAwake, @{@"label": @"Keep screen on", @"unit": @"Always, With connection, No"}],
        @[SphWake, @{@"label": @"Wake screen when the PC connects", @"unit": @"bool", @"max": @1}],
        @[SphShowBattery, @{@"label": @"Show battery", @"unit": @"bool", @"max": @1}]] mutableCopy];
    if (mic)
        [prefs insertObject:@[SphMicGain, @{@"label": @"Microphone gain", @"unit": @"dB", @"max": @60}] atIndex:1];
    for (NSArray *p in prefs) {
        NSString *key = p[0];
        ParamRow *row = [[ParamRow alloc] initWithTable:p[1] index:-1 width:width];
        row.frame = CGRectOffset(row.bounds, 0, y);
        row.value = (int) [d integerForKey:key];
        row.changed = ^(int v) {
            if (key == SphAutoMic) { // antes de guardarlo hay que pedir permiso
                if (me.onAutoMic)
                    me.onAutoMic(v != 0);
                return;
            }
            NSUserDefaults *defaults = [NSUserDefaults standardUserDefaults];
            [defaults setInteger:v forKey:key];
            if (key == SphWake && v && [defaults integerForKey:SphKeepAwake] == SphAwakeAlways) { // siempre encendida no habría qué despertar
                [defaults setInteger:SphAwakeConnected forKey:SphKeepAwake];
                me.awakeRow.value = SphAwakeConnected;
            }
            if (me.onDevicePrefs)
                me.onDevicePrefs();
        };
        y += row.bounds.size.height;
        [_page[1] addSubview:row];
        if (key == SphKeepAwake)
            _awakeRow = row;
        if (key == SphAutoMic) {
            _autoMic = row;
            _micButton = [self button:@"" frame:CGRectMake(Margin, y + 4, w, 42) action:@selector(micButton)];
            [_page[1] addSubview:_micButton];
            y += 54;
        }
    }
    [self refreshMic];
    if (!_remote.tables) { // todavía no ha habido con quién hablar
        _page[1].contentSize = CGSizeMake(width, y + 16);
        for (UIView *v in [_page[0].subviews copy])
            [v removeFromSuperview];
        [self setNeedsLayout];
        [self tabChanged];
        return;
    }
    _rows = [NSMutableArray new];
    NSArray *params = _remote.tables[@"params"];
    __weak SettingsPanel *weak = self;
    for (NSString *group in @[@"Input", @"Level", @"Peak", @"Peak Hold", @"Average"]) {
        [_page[1] addSubview:[self header:group at:y]];
        y += 34;
        for (int i = 0; i < (int) params.count && i < settingsCount; i++) {
            if (![params[i][@"group"] isEqual:group] || (mic && i == inputChannel)) // el micrófono es mono
                continue;
            ParamRow *row = [[ParamRow alloc] initWithTable:params[i] index:i width:width];
            row.frame = CGRectOffset(row.bounds, 0, y);
            row.changed = ^(int v) { [weak changed:i to:v]; };
            y += row.bounds.size.height;
            [_page[1] addSubview:row];
            [_rows addObject:row];
        }
    }
    [_page[1] addSubview:[self button:L(@"Save as Default") frame:CGRectMake(Margin, y + 14, w, 42) action:@selector(saveDefault)]];
    _page[1].contentSize = CGSizeMake(width, y + 76);

    // Colors
    y = 4;
    _wells = [NSMutableArray new];
    NSArray *names = _remote.tables[@"colors"];
    for (int i = 0; i < colorsCount && i < (int) names.count; i++) {
        const CGFloat bw = (w - 10) / 2;
        UIButton *b = [self button:L(names[i]) frame:CGRectMake(Margin + (i & 1) * (bw + 10), y, bw, 40) action:@selector(pickWell:)];
        b.titleLabel.font = [UIFont systemFontOfSize:14];
        b.tag = i;
        [_page[2] addSubview:b];
        [_wells addObject:b];
        if (i & 1)
            y += 48;
    }
    NSArray *mix = @[@"R", @"G", @"B", L(@"Opacity")];
    for (int i = 0; i < 4; i++, y += 40) {
        UILabel *l = [[UILabel alloc] initWithFrame:CGRectMake(Margin, y, 60, 36)];
        l.text = mix[i];
        l.textColor = [UIColor whiteColor];
        l.font = [UIFont systemFontOfSize:14];
        _mixText[i] = [[UILabel alloc] initWithFrame:CGRectMake(width - Margin - 44, y, 44, 36)];
        _mixText[i].textColor = [UIColor colorWithWhite:.75 alpha:1];
        _mixText[i].font = [UIFont systemFontOfSize:14];
        _mixText[i].textAlignment = NSTextAlignmentRight;
        _mix[i] = [[UISlider alloc] initWithFrame:CGRectMake(Margin + 60, y, w - 112, 36)];
        _mix[i].maximumValue = i == 3 ? 100 : 255;
        [_mix[i] addTarget:self action:@selector(mixed) forControlEvents:UIControlEventValueChanged];
        [_mix[i] addTarget:self action:@selector(mixDone) forControlEvents:UIControlEventTouchUpInside | UIControlEventTouchUpOutside | UIControlEventTouchCancel];
        [_page[2] addSubview:l];
        [_page[2] addSubview:_mixText[i]];
        [_page[2] addSubview:_mix[i]];
    }
    [_page[2] addSubview:[self header:@"Color Scheme" at:y]];
    y += 38;
    _schemeName = [[UITextField alloc] initWithFrame:CGRectMake(Margin, y, w - 148, 40)];
    _schemeName.borderStyle = UITextBorderStyleRoundedRect;
    _schemeName.keyboardAppearance = UIKeyboardAppearanceDark;
    _schemeName.returnKeyType = UIReturnKeyDone;
    _schemeName.delegate = self;
    [_page[2] addSubview:_schemeName];
    [_page[2] addSubview:[self button:L(@"Save") frame:CGRectMake(width - Margin - 140, y, 66, 40) action:@selector(saveScheme)]];
    [_page[2] addSubview:[self button:L(@"Delete") frame:CGRectMake(width - Margin - 66, y, 66, 40) action:@selector(deleteScheme)]];
    _schemeTop = y + 50;
    _schemeList = nil;
    _shownSchemes = nil;

    [self setNeedsLayout];
    [self tabChanged];
    [self refresh];
}

// El micrófono sólo se usa sin conexión.
- (void)refreshMic
{
    _autoMic.value = [[NSUserDefaults standardUserDefaults] boolForKey:SphAutoMic];
    [_micButton setTitle:_remote.mic ? L(@"Turn off the microphone") : L(@"Use the microphone") forState:UIControlStateNormal];
    _micButton.enabled = !_remote.peer;
}

- (void)micButton
{
    if (self.onMicButton)
        self.onMicButton();
}

- (void)refresh
{
    [self refreshMic];
    if (!_remote.hasState || !_rows)
        return;
    const SphState s = _remote.state;
    const int *v = s.values;
    for (ParamRow *r in _rows) {
        r.value = v[r.index];
        BOOL on = YES;
        switch (r.index) { // sa::settings::depended
            case peakDecay: on = v[peakEnable]; break;
            case avrgTime: case avrgBarType: case avrgBarSize: case avrgSlope: on = v[avrgEnable]; break;
            case holdInfinite: case holdBarType: case holdBarSize: on = v[holdEnable]; break;
            case holdTime: case holdDecay: on = v[holdEnable] && !v[holdInfinite]; break;
        }
        [r setActive:on];
    }
    _keep.on = _remote.keepColors;
    [self refreshColors];

    if (![_shownSchemes isEqual:_remote.schemes]) {
        _shownSchemes = _remote.schemes;
        [_schemeList removeFromSuperview];
        const CGFloat width = self.bounds.size.width;
        _schemeList = [[UIView alloc] initWithFrame:CGRectMake(0, _schemeTop, width, 46 * _shownSchemes.count)];
        for (NSUInteger i = 0; i < _shownSchemes.count; i++) {
            UIButton *b = [self button:_shownSchemes[i] frame:CGRectMake(Margin, 46 * i, width - 2 * Margin, 40) action:@selector(loadScheme:)];
            b.tag = (NSInteger) i;
            [_schemeList addSubview:b];
        }
        [_page[2] addSubview:_schemeList];
        _page[2].contentSize = CGSizeMake(width, CGRectGetMaxY(_schemeList.frame) + 16);
    }
}

- (void)refreshColors
{
    const SphState s = _remote.state;
    for (UIButton *b in _wells) {
        const uint32_t c = s.colors[b.tag];
        b.backgroundColor = SphColor(c | 0xff000000);
        const double luma = (c >> 16 & 255) * .3 + (c >> 8 & 255) * .59 + (c & 255) * .11;
        [b setTitleColor:luma > 140 ? [UIColor blackColor] : [UIColor whiteColor] forState:UIControlStateNormal];
        b.layer.borderWidth = b.tag == _well ? 3 : 0;
        b.layer.borderColor = self.tintColor.CGColor;
    }
    const uint32_t c = s.colors[_well];
    const int part[] = {c >> 16 & 255, c >> 8 & 255, c & 255, (int) lround((c >> 24) / 2.55)};
    _mix[3].enabled = _well < bkgTopColor;
    for (int i = 0; i < 4; i++) {
        if (!_mix[i].tracking)
            _mix[i].value = part[i];
        _mixText[i].text = [NSString stringWithFormat:i == 3 ? @"%d%%" : @"%d", part[i]];
    }
}

// ---------------------------------------------------------------------------

- (void)changed:(int)index to:(int)value { [_remote setValue:value at:index]; }
- (void)preset:(UIButton *)b { [_remote send:@{@"op": @"preset", @"i": @(b.tag)}]; }
- (void)keepChanged { [_remote send:@{@"op": @"keepColors", @"v": @(_keep.on)}]; }
- (void)saveDefault { [_remote send:@{@"op": @"saveDefault"}]; }
- (void)pickWell:(UIButton *)b { _well = (int) b.tag; [self refreshColors]; }

- (void)mix:(BOOL)save
{
    const uint32_t a = (uint32_t) lround(_mix[3].value * 2.55);
    const uint32_t c = a << 24 | (uint32_t) lround(_mix[0].value) << 16 | (uint32_t) lround(_mix[1].value) << 8 | (uint32_t) lround(_mix[2].value);
    [_remote setColor:_well >= bkgTopColor ? c | 0xff000000 : c at:_well save:save];
}

- (void)mixed { [self mix:NO]; }
- (void)mixDone { [self mix:YES]; }

- (void)loadScheme:(UIButton *)b
{
    _schemeName.text = _shownSchemes[(NSUInteger) b.tag];
    [_remote send:@{@"op": @"scheme", @"action": @"load", @"name": _schemeName.text}];
}

- (void)saveScheme { [self scheme:@"save" exists:L(@"It already exists. Replace it?")]; }
- (void)deleteScheme { [self scheme:@"delete" exists:L(@"Delete it? Factory schemes go back to their original version.")]; }

- (void)scheme:(NSString *)action exists:(NSString *)question
{
    NSString *name = [_schemeName.text stringByTrimmingCharactersInSet:[NSCharacterSet whitespaceCharacterSet]];
    [self endEditing:YES];
    if (!name.length)
        return;
    void (^go)(void) = ^{ [self->_remote send:@{@"op": @"scheme", @"action": action, @"name": name}]; };
    if (![_shownSchemes containsObject:name]) {
        if ([action isEqualToString:@"save"])
            go();
        return;
    }
    UIAlertController *a = [UIAlertController alertControllerWithTitle:name message:question preferredStyle:UIAlertControllerStyleAlert];
    [a addAction:[UIAlertAction actionWithTitle:L(@"No") style:UIAlertActionStyleCancel handler:nil]];
    [a addAction:[UIAlertAction actionWithTitle:L(@"Yes") style:UIAlertActionStyleDefault handler:^(UIAlertAction *x) { go(); }]];
    [self.window.rootViewController presentViewController:a animated:YES completion:nil];
}

- (BOOL)textFieldShouldReturn:(UITextField *)f { [f resignFirstResponder]; return YES; }
@end
