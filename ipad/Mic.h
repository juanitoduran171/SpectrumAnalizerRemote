#import <Foundation/Foundation.h>
#import "scene.h"
@class Remote;

// Hace de plugin dentro del iPad: oye el micrófono, guarda los ajustes y atiende
// las mismas órdenes. Todo en el hilo principal.
@interface Mic : NSObject
- (instancetype)initWithRemote:(Remote *)remote;
@property (nonatomic, readonly) BOOL running;
@property (nonatomic) int gain;                 // dB
- (BOOL)start;                                  // NO si no se pudo abrir
- (void)stop;
- (void)execute:(NSDictionary *)command;
- (void)tick:(SphFrame *)frame;                 // una vez por cuadro de pantalla
@end
