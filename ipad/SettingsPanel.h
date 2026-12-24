#import <UIKit/UIKit.h>
#import "Remote.h"

// Preferencias de este iPad (NSUserDefaults), no del plugin.
extern NSString *const SphKeepAwake, *const SphShowBattery;

@interface SettingsPanel : UIView <UITextFieldDelegate>
- (instancetype)initWithRemote:(Remote *)remote;
@property (nonatomic, copy) void (^onDevicePrefs)(void);
- (void)rebuild;  // al llegar tablas nuevas
- (void)refresh;  // al cambiar valores
@end

// Traduce si hay traducción; la clave es el texto en inglés.
#define L(text) [[NSBundle mainBundle] localizedStringForKey:(text) value:nil table:nil]

UIColor *SphColor(uint32_t argb);
