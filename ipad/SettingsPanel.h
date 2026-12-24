#import <UIKit/UIKit.h>
#import "Remote.h"

@interface SettingsPanel : UIView <UITextFieldDelegate>
- (instancetype)initWithRemote:(Remote *)remote;
- (void)rebuild;  // al llegar tablas nuevas
- (void)refresh;  // al cambiar valores
@end

UIColor *SphColor(uint32_t argb);
