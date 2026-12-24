#import <Foundation/Foundation.h>
#import "scene.h"

// Puente entre el hilo de red y la interfaz. Todo salvo -takeFrame: va en el hilo principal.
@interface Remote : NSObject
@property (nonatomic, readonly) NSDictionary *tables;   // 'H': params, colors, presets
@property (nonatomic, readonly) NSArray<NSString *> *schemes;
@property (nonatomic, readonly) BOOL keepColors, hasState;
@property (nonatomic, readonly) NSString *peer;          // IP del PC, nil si no hay
@property (nonatomic, copy) void (^onState)(void);
@property (nonatomic, copy) void (^onConnection)(void);

- (BOOL)start;
- (void)stop;
- (SphState)state;
- (BOOL)takeFrame:(SphFrame *)frame;                     // NO si no hay uno nuevo
- (void)send:(NSDictionary *)command;

// Cambian ya en pantalla y se mandan al plugin.
- (void)setValue:(int)value at:(int)index;
- (void)setColor:(uint32_t)color at:(int)index save:(BOOL)save;
@end
