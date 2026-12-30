#import <Foundation/Foundation.h>
#import "scene.h"

// Puente entre el hilo de red y la interfaz. Todo salvo -takeFrame: va en el hilo principal.
@class Mic;
@interface Remote : NSObject
@property (nonatomic, readonly) NSDictionary *tables;   // 'H': params, colors, presets
@property (nonatomic, readonly) NSArray<NSString *> *schemes;
@property (nonatomic, readonly) BOOL keepColors, hasState;
@property (nonatomic, readonly) NSString *peer;          // IP del PC, nil si no hay
@property (nonatomic, readonly) NSString *notes;         // apuntes del plugin; nil si no hay
@property (nonatomic, weak) Mic *mic;                    // si no es nil, las órdenes van a él y no al PC
@property (nonatomic, copy) void (^onState)(void);
@property (nonatomic, copy) void (^onNotes)(void);
@property (nonatomic, copy) void (^onConnection)(void);

- (BOOL)start;
- (void)stop;
- (SphState)state;
- (BOOL)takeFrame:(SphFrame *)frame;                     // NO si no hay uno nuevo
- (void)send:(NSDictionary *)command;
- (void)useTables:(NSDictionary *)tables state:(NSDictionary *)state; // del micrófono

// Cambian ya en pantalla y se mandan al plugin.
- (void)setValue:(int)value at:(int)index;
- (void)setColor:(uint32_t)color at:(int)index save:(BOOL)save;
@end
