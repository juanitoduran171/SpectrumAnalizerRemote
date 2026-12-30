#import <UIKit/UIKit.h>
#import "Remote.h"

// Preferencias de este iPad (NSUserDefaults), no del plugin.
extern NSString *const SphKeepAwake, *const SphShowBattery, *const SphAutoMic, *const SphMicGain, *const SphWake;
enum { SphAwakeAlways, SphAwakeConnected, SphAwakeNever };

@interface SettingsPanel : UIView <UITextFieldDelegate>
- (instancetype)initWithRemote:(Remote *)remote;
@property (nonatomic, copy) void (^onDevicePrefs)(void);
@property (nonatomic, copy) void (^onAutoMic)(BOOL on);   // tocó el interruptor
@property (nonatomic, copy) void (^onMicButton)(void);
- (void)rebuild;  // al llegar tablas nuevas
- (void)refresh;  // al cambiar valores
- (void)refreshMic;
@end

// Traduce si hay traducción; la clave es el texto en inglés.
#define L(text) [[NSBundle mainBundle] localizedStringForKey:(text) value:nil table:nil]

UIColor *SphColor(uint32_t argb);
